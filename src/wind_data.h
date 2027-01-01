#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>

// Water-referenced sailing wind, relative to the bow (0° = from ahead,
// 90° = starboard). Both PGN 130306 angle and speed are "wind FROM" values.
// No SOG substitution: ground wind is a different physical quantity.
// NMEA task owns all inputs; only a coherent display snapshot leaves it.
namespace WindData {
constexpr float KnotsPerMs = 3600.f / 1852.f;
constexpr float DegPerRad = 180.f / 3.14159265358979323846f;
constexpr float CalmKnots = 0.05f; // below display resolution; direction is undefined
constexpr uint32_t FreshMs = 5000, ExpireMs = 15000, MaxInputSkewMs = 3000;
constexpr float InvalidAngle = -999.f;
enum class Origin : uint8_t { None, Apparent, BusWater, Calculated };
inline const char* originName(Origin o) {
    switch(o){case Origin::Apparent:return "APP";case Origin::BusWater:return "N2K-WATER";
        case Origin::Calculated:return "AWS+STW";default:return "NA";}
}
inline bool validSpeed(float v){return std::isfinite(v)&&v>=0.f&&v<1000.f;}
inline bool validAngle(float v){return std::isfinite(v)&&v>=0.f&&v<360.f;}
inline float normalize(float a) { a=std::fmod(a,360.f);if(a<0.f)a+=360.f;return a>=360.f?0.f:a; }
inline float signedAngle(float a) {return validAngle(a)?(a>180.f?a-360.f:a):InvalidAngle;}
inline uint32_t age(uint32_t now,uint32_t stamp){return stamp?uint32_t(now-stamp):UINT32_MAX;}
inline uint32_t nonzeroStamp(uint32_t now){return now?now:UINT32_MAX;}
inline bool fresh(uint32_t now,uint32_t stamp){return age(now,stamp)<FreshMs;}
inline bool usable(uint32_t now,uint32_t stamp){return age(now,stamp)<ExpireMs;}

// PGN speeds have 0.01 m/s resolution; reject reserved/error codes and
// impossible values, including the parser's negative N2kDoubleNA.
// The generous 1000 kn display bound is far above realistic marine values.
inline float speedFromWire(double v){
    if(!std::isfinite(v)||v<0.0||v>655.320001) return -1.f;
    float k=float(v*3600.0/1852.0);
    return validSpeed(k)?k:-1.f;
}
inline float angleFromWire(double rad){
    // Accept the quantized representation of 360° (6.2832), but never NA,
    // error codes or out-of-range values. Convert 360 to 0.
    if(!std::isfinite(rad)||rad<0.0||rad>6.283185307179586+0.00005) return InvalidAngle;
    return normalize(float(rad*180.0/3.14159265358979323846));
}
struct Reading {
    float speed=-1.f, angle=InvalidAngle; // canonical angle 0..<360
    uint32_t stamp=0;
    uint8_t source=255, stwSource=255;
    Origin origin=Origin::None;
    bool any()const{return validSpeed(speed)||validAngle(angle);}
    bool complete()const{return validSpeed(speed)&&(speed<CalmKnots||validAngle(angle));}
};
struct WaterSpeed {
    float speed=-1.f;
    uint32_t stamp=0;
    uint8_t source=255;
};
struct View { Reading apparent, trueWater; WaterSpeed stw; };

// Subtract the boat velocity from the wind-FROM vector. In the water
// frame and with STW directed along the bow (no leeway correction):
// x = AWS*cos(AWA) - STW, y = AWS*sin(AWA).
// Using hypot avoids cancellation/negative radicands near dead calm.
inline Reading calculate(const Reading& app,const WaterSpeed& stw,uint32_t now) {
    if(!app.complete()||!validSpeed(stw.speed)||
       !usable(now,app.stamp)||!usable(now,stw.stamp))return {};
    const uint32_t aa=age(now,app.stamp),sa=age(now,stw.stamp);
    if((aa>sa?aa-sa:sa-aa)>MaxInputSkewMs)return {};
    const float a=validAngle(app.angle)?signedAngle(app.angle)/DegPerRad:0.f;
    const float aws=app.speed<CalmKnots?0.f:app.speed;
    const float x=aws*std::cos(a)-stw.speed,y=aws*std::sin(a);
    float speed=std::hypot(x,y);
    if(!validSpeed(speed))return {};
    float angle=speed<CalmKnots?InvalidAngle:normalize(std::atan2(y,x)*DegPerRad);
    return {speed,angle,aa>=sa?app.stamp:stw.stamp,app.source,stw.source,Origin::Calculated};
}

// Keep one coherent sender per reference, with failover when its data
// ages or becomes incomplete. An NA from a different sender cannot
// erase a valid selected sample. A sender's explicit NA is respected.
class Tracker {
    Reading app{}, direct{};
    WaterSpeed water{};
    static void receive(Reading& old,Reading next,uint32_t now){
        if(old.source!=next.source && old.any() && fresh(now,old.stamp) &&
           (old.complete() || !next.complete())) return;
        if(!next.any() && old.source!=next.source)return;
        old=next;
    }
public:
    void reset(){app={};direct={};water={};}
    void receiveWind(unsigned ref,double speedMs,double angleRad,uint8_t source,uint32_t now){
        // 2 = apparent; 4 = true, referenced to the WATER and vessel centreline.
        // 0,1,3 reference the ground; never present those as sailing TWA/TWS.
        if(ref!=2&&ref!=4)return;
        Reading r{speedFromWire(speedMs),angleFromWire(angleRad),nonzeroStamp(now),
            source,255,ref==2?Origin::Apparent:Origin::BusWater};
        if(validSpeed(r.speed)&&r.speed<CalmKnots)r.angle=InvalidAngle;
        if(!r.any()){r.stamp=0;r.origin=Origin::None;}
        receive(ref==2?app:direct,r,now);
    }
    void receiveStw(double speedMs,uint8_t source,uint32_t now){
        const float k=speedFromWire(speedMs);
        if(water.source!=source && validSpeed(water.speed) && fresh(now,water.stamp))return;
        if(!validSpeed(k)&&water.source!=source)return;
        water={k,validSpeed(k)?nonzeroStamp(now):0,source};
    }
    View view(uint32_t now)const {
        View v;
        if(app.any()&&usable(now,app.stamp))v.apparent=app;
        if(validSpeed(water.speed)&&usable(now,water.stamp))v.stw=water;
        const Reading d=direct.any()&&usable(now,direct.stamp)?direct:Reading{};
        // Prefer a complete, fresh network true-water observation. A
        // coherent fresh local computation beats stale or incomplete data.
        if(d.complete()&&fresh(now,d.stamp)){v.trueWater=d;return v;}
        const Reading c=calculate(v.apparent,v.stw,now);
        if(c.any()&&fresh(now,c.stamp))v.trueWater=c;
        else if(d.any()&&fresh(now,d.stamp))v.trueWater=d;
        else if(c.any()&&(!d.any()||!d.complete()||age(now,c.stamp)<age(now,d.stamp)))v.trueWater=c;
        else v.trueWater=d;
        return v;
    }
};
}
