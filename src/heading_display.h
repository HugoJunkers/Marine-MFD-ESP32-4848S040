#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>

// Display-only reference: do not convert received headings or change pilot TX.
namespace HeadingDisplay {
enum class Reference : uint8_t { True = 0, Magnetic = 1, Unknown = 3 };
inline Reference fromN2k(unsigned value) {
    return value == 0 ? Reference::True : value == 1 ? Reference::Magnetic : Reference::Unknown;
}
inline char suffix(Reference r) {
    return r == Reference::True ? 'T' : r == Reference::Magnetic ? 'M' : '?';
}
constexpr uint32_t MaxAgeMs = 3000;
struct Sample {
    float degrees = -1.f;
    uint32_t stamp = 0;
    Reference reference = Reference::Unknown;
    uint8_t source = 255;
    bool online = false;
    bool valid(uint32_t now) const {
        return online && stamp != 0 && uint32_t(now-stamp) < MaxAgeMs &&
               std::isfinite(degrees) && degrees >= 0.f && degrees <= 360.f;
    }
};
inline float normalize(float a) {
    a=std::fmod(a,360.f); return a<0.f ? a+360.f : a;
}
inline float shortest(float target,float current) {
    return normalize(target-current+180.f)-180.f;
}
inline int rounded(float a) { return int(std::lround(normalize(a)))%360; }
inline int shown(const Sample& s,uint32_t now) { return s.valid(now)?rounded(s.degrees):-1; }
inline void number(char* out,size_t size,int d,bool withDegree=false) {
    if(d<0) std::snprintf(out,size,"---");
    else std::snprintf(out,size,withDegree?"%03d\xc2\xb0":"%03d",d);
}
inline void referenceText(char* out,size_t size,const char* prefix,const Sample& s,uint32_t now) {
    std::snprintf(out,size,"%s %c",prefix,s.valid(now)?suffix(s.reference):'-');
}
// Filter only within the same source/reference. Never interpolate between
// magnetic and true headings, or from a fabricated initial north heading.
struct Filter {
    bool initialized=false;
    float value=0;
    Reference ref=Reference::Unknown;
    uint8_t source=255;
    void reset() { initialized=false; }
    int step(const Sample& s,uint32_t now,float gain) {
        if(!s.valid(now)) { reset(); return -1; }
        if(!initialized || ref!=s.reference || source!=s.source) {
            value=normalize(s.degrees); initialized=true; ref=s.reference; source=s.source;
        } else value=normalize(value+shortest(s.degrees,value)*gain);
        return rounded(value);
    }
};
}
