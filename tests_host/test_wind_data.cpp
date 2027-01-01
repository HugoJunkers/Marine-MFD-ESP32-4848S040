#include "wind_data.h"
#include <cassert>
#include <cstdio>
#include <cmath>
#include <limits>
using namespace WindData;
static double ms(double knots){return knots*1852.0/3600.0;}
static double rad(double deg){return deg*3.14159265358979323846/180.0;}
static void close(float got,float expect,float eps=0.005f){assert(std::abs(got-expect)<eps);}
static Reading calc(float aws,float awa,float stw){
    return calculate({aws,awa,100,10,255,Origin::Apparent},{stw,100,11},100);
}
int main(){
    auto w=calc(14,0,5);close(w.speed,9);close(w.angle,0);
    w=calc(10,180,5);close(w.speed,15);close(w.angle,180);
    w=calc(10,90,5);close(w.speed,std::sqrt(125.f));close(w.angle,116.56505f);
    w=calc(10,270,5);close(w.speed,std::sqrt(125.f));close(signedAngle(w.angle),-116.56505f);
    w=calc(12.3,32,5.2);close(w.speed,8.35f,.04f);close(w.angle,51.25f,.2f);
    printf("AWS 12.3kn AWA 32° S STW 5.2kn => TWS %.3fkn TWA %.3f° S\n",w.speed,w.angle);
    w=calc(12.3,328,5.2);close(w.speed,8.35f,.04f);close(signedAngle(w.angle),-51.25f,.2f);
    w=calc(10,359,0);close(w.speed,10);close(w.angle,359);
    w=calc(5,0,5);close(w.speed,0);assert(w.angle==InvalidAngle);
    w=calc(5,0,6);close(w.speed,1);close(w.angle,180);
    w=calc(0,InvalidAngle,5);close(w.speed,5);close(w.angle,180);
    w=calc(0,InvalidAngle,0);close(w.speed,0);assert(w.angle==InvalidAngle);
    w=calc(10,InvalidAngle,5);assert(!w.any());
    // Invert the calculated FROM vector independently at all bearings and
    // multiple speeds, including near-cancellation and port/starboard wrap.
    unsigned checked=0;
    for(int a=0;a<360;++a)for(float aws:{.1f,4.f,10.f,25.f})for(float stw:{0.f,3.f,10.f,18.f}){
        auto t=calc(aws,float(a),stw);
        if(t.speed<CalmKnots){assert(t.angle==InvalidAngle);continue;}
        double tx=t.speed*std::cos(rad(t.angle))+stw,ty=t.speed*std::sin(rad(t.angle));
        assert(std::abs(tx-aws*std::cos(rad(a)))<.00005);
        assert(std::abs(ty-aws*std::sin(rad(a)))<.00005);
        ++checked;
    }
    printf("PASS: %u vector round trips, wind-from signs, calm, 0 STW, port/starboard\n",checked);
    Tracker t;const double na=-1e9;
    t.receiveWind(2,ms(12.3),rad(32),10,100);
    auto v=t.view(100);assert(v.apparent.complete()&&!v.trueWater.any());
    for(unsigned r:{0u,1u,3u,5u,6u,7u})t.receiveWind(r,ms(50),rad(50),11,101);
    assert(!t.view(101).trueWater.any());close(t.view(101).apparent.speed,12.3);
    t.receiveStw(ms(0),11,110);v=t.view(110);close(v.stw.speed,0);close(v.trueWater.speed,12.3);
    assert(v.trueWater.origin==Origin::Calculated&&v.trueWater.stamp==100);
    t.receiveStw(ms(5.2),11,120);v=t.view(120);close(v.trueWater.speed,8.35f,.04f);
    assert(v.trueWater.stamp==100); // no new apparent wind timestamp
    t.receiveWind(4,ms(16),rad(300),20,130);v=t.view(130);
    assert(v.trueWater.origin==Origin::BusWater&&v.trueWater.stamp==130);
    close(v.trueWater.speed,16);close(signedAngle(v.trueWater.angle),-60);
    assert(v.apparent.stamp==100);
    t.receiveWind(2,ms(20),rad(55),10,140);
    assert(t.view(140).trueWater.origin==Origin::BusWater);
    t.receiveWind(4,na,na,21,150);
    assert(t.view(150).trueWater.source==20);
    t.receiveWind(4,na,na,20,160);
    assert(t.view(160).trueWater.origin==Origin::Calculated);
    t.receiveWind(4,ms(17),na,20,170);
    assert(t.view(170).trueWater.origin==Origin::Calculated); // full local > partial
    t.receiveWind(2,ms(3),rad(33),99,180);assert(t.view(180).apparent.source==10);
    t.receiveWind(2,ms(7),na,10,190);v=t.view(190);
    close(v.apparent.speed,7);assert(v.apparent.angle==InvalidAngle);
    assert(v.trueWater.origin==Origin::BusWater&&v.trueWater.angle==InvalidAngle);
    t.receiveWind(2,ms(3),rad(33),99,200);assert(t.view(200).apparent.source==99);
    t.receiveStw(na,22,201);assert(validSpeed(t.view(201).stw.speed));
    t.receiveStw(na,11,202);assert(!validSpeed(t.view(202).stw.speed));
    assert(t.view(202).trueWater.origin==Origin::BusWater);
    t.receiveWind(4,na,na,20,203);assert(!t.view(203).trueWater.any());
    t.receiveWind(2,ms(9),rad(40),99,3000);t.receiveStw(ms(5),11,3000);
    assert(t.view(3000).trueWater.origin==Origin::Calculated);
    assert(!fresh(8000,t.view(8000).trueWater.stamp)&&t.view(8000).trueWater.any());
    t.receiveStw(ms(8),11,10000);
    assert(!t.view(10000).trueWater.any()); // old wind vs new STW; skew
    t.receiveWind(2,ms(9),rad(40),99,10010);
    assert(t.view(10010).trueWater.stamp==10000);
    assert(!t.view(25010).trueWater.any()&&!t.view(25010).apparent.any());
    // 0/360, reserved codes, partial and calm packet behaviour.
    assert(validAngle(angleFromWire(6.2832)));close(angleFromWire(6.2832),0.f,.002f);
    assert(angleFromWire(6.5534)==InvalidAngle&&angleFromWire(na)==InvalidAngle);
    assert(speedFromWire(655.34)<0&&speedFromWire(na)<0&&speedFromWire(NAN)<0);
    t.reset();t.receiveWind(2,0,na,10,UINT32_MAX-10);t.receiveStw(ms(4),11,5);
    v=t.view(6);assert(v.apparent.complete()&&v.apparent.angle==InvalidAngle);
    close(v.trueWater.speed,4);close(v.trueWater.angle,180);
    assert(v.trueWater.stamp==UINT32_MAX-10);
    t.reset();assert(!t.view(6).apparent.any()&&!t.view(6).trueWater.any());
    t.receiveWind(4,ms(10),rad(280),10,0);assert(t.view(0).trueWater.complete());
    t.reset();t.receiveWind(4,ms(10),rad(280),10,10);
    t.receiveWind(2,ms(12),rad(40),20,6000);t.receiveStw(ms(4),30,6000);
    assert(t.view(6000).trueWater.origin==Origin::Calculated);
    puts("PASS: independent references and timestamps, direct water preference/fallback, sender/NA isolation, STW zero vs absent, input skew, expiry and rollover");
}
