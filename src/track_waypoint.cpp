#include "track_waypoint.h"
#include <N2kMessages.h>
#include <cmath>
#include <cstring>
#include <cstdio>

namespace {
bool validId(uint32_t id) { return id < 0xfffffffdu; }
bool coordsValid(double lat, double lon) {
    return std::isfinite(lat) && std::isfinite(lon) &&
           std::abs(lat) <= 90 && std::abs(lon) <= 180;
}
// Coordinates in both PGNs have 1e-7 degree resolution. Tolerate rounding of
// two raw units, not nearby waypoints. Handle the +/-180 degree meridian.
bool samePosition(double lat, double lon, double lat2, double lon2) {
    const double dlon = std::abs(lon-lon2);
    return std::abs(lat-lat2) <= 2.01e-7 &&
           (dlon <= 2.01e-7 || std::abs(dlon-360) <= 2.01e-7);
}
struct Reader {
    const tN2kMsg& msg;
    size_t i = 0;
    bool has(size_t n) const { return i <= size_t(msg.DataLen) && n <= size_t(msg.DataLen)-i; }
    uint8_t u8() { return msg.Data[i++]; }
    uint16_t u16() { uint16_t lo=u8(); return lo | (uint16_t(u8())<<8); }
    double position() {
        uint32_t lo=u16(), hi=u16();
        uint32_t raw=lo | (hi<<16);
        // Explicit sign extension, including on desktop test compilers.
        int64_t s=raw;
        if (raw & 0x80000000u) s-=0x100000000LL;
        return s*1e-7;
    }
};

// The supplied Montserrat fonts cover printable ASCII, not general Unicode.
// Preserve ASCII; transliterate common Latin diacritics; replace unsupported
// characters with '?' rather than emit broken multibyte sequences or controls.
char glyph(uint16_t c) {
    if (c >= 32 && c <= 126) return char(c);
    if (c == 0x00a0 || c == 9 || c == 10 || c == 13) return ' ';
    if ((c>=0xc0 && c<=0xc5) || c==0x100 || c==0x102 || c==0x104) return 'A';
    if ((c>=0xe0 && c<=0xe5) || c==0x101 || c==0x103 || c==0x105) return 'a';
    if (c==0xc7 || c==0x106 || c==0x10c) return 'C';
    if (c==0xe7 || c==0x107 || c==0x10d) return 'c';
    if (c>=0xc8 && c<=0xcb) return 'E';
    if (c>=0xe8 && c<=0xeb) return 'e';
    if (c>=0xcc && c<=0xcf) return 'I';
    if (c>=0xec && c<=0xef) return 'i';
    if (c==0xd1 || c==0x143) return 'N';
    if (c==0xf1 || c==0x144) return 'n';
    if ((c>=0xd2 && c<=0xd6) || c==0xd8) return 'O';
    if ((c>=0xf2 && c<=0xf6) || c==0xf8) return 'o';
    if (c>=0xd9 && c<=0xdc) return 'U';
    if (c>=0xf9 && c<=0xfc) return 'u';
    if (c==0xdd || c==0x178) return 'Y';
    if (c==0xfd || c==0xff) return 'y';
    if (c==0xdf) return 's';
    if (c==0x141) return 'L';
    if (c==0x142) return 'l';
    return '?';
}

// STRING_LAU: length INCLUDING length+encoding bytes; 1=ASCII, 0=UTF-16LE.
// Always consume the complete field, even when shortening to the cache size.
bool lau(Reader& r, char* out, size_t cap) {
    if (!r.has(2)) return false;
    uint8_t len=r.u8(), enc=r.u8();
    if (len<2 || len==255 || enc>1 || !r.has(len-2) || (enc==0 && ((len-2)&1))) return false;
    size_t end=r.i+len-2, n=0;
    bool terminated=false, meaningful=false;
    while (r.i<end) {
        uint16_t c=enc==1 ? r.u8() : r.u16();
        if (c==0 || (enc==1 && c==0xff) || c==0xffff) { terminated=true; continue; }
        if (terminated) continue;
        if (!out || cap<2) continue;
        char g=glyph(c);
        if (g!=' ' && g!='?') meaningful=true;
        if (n<cap-1 && (n || g!=' ')) out[n++]=g;
    }
    if (out && cap) {
        while (n && out[n-1]==' ') --n;
        out[n]=0;
        if (!meaningful || !strcmp(out,"N/A") || !strcmp(out,"n/a") ||
            !strcmp(out,"---")) out[0]=0;
    }
    return true;
}
}

void TrackWaypointTracker::reset() {
    for (auto& n:navs) n=Nav{};
    for (auto& e:entries) e=Entry{};
    sourceOverflow=false;
    counters=TrackStats{};
}

void TrackWaypointTracker::cache(const Entry& e, uint32_t now) {
    Entry* slot=nullptr;
    uint32_t oldest=0;
    for (auto& cur:entries) {
        if (cur.used && cur.source==e.source && cur.db==e.db && cur.id==e.id) {
            cur=e; return; // new data, including an explicit empty name
        }
        uint32_t age=cur.used ? uint32_t(now-cur.seen) : 0xffffffffu;
        if (!slot || age>oldest) { slot=&cur; oldest=age; }
    }
    *slot=e;
}

bool TrackWaypointTracker::decodeList(const tN2kMsg& msg, uint32_t now, bool apply) {
    Reader r{msg};
    if (!r.has(10)) return false;
    r.u16(); // first list index, not the current destination
    const uint16_t count=r.u16();
    uint16_t db;
    if (msg.PGN==129285L) {
        db=r.u16(); r.u16(); r.u8(); // database, route ID, direction/status
        if (!lau(r,nullptr,0) || !r.has(1)) return false; // route NAME != waypoint name
        r.u8(); // reserved
    } else {
        r.u16(); db=r.u16(); r.u16(); // total WPs, database, reserved
    }
    for (uint16_t item=0; item<count; ++item) {
        if (!r.has(2)) return false;
        Entry e{};
        e.source=msg.Source; e.db=db; e.id=r.u16(); e.seen=now; e.used=true;
        if (!lau(r,e.name,sizeof(e.name)) || !r.has(8)) return false;
        e.lat=r.position(); e.lon=r.position();
        if (apply && e.id<0xfffdu) cache(e,now); // skip NA/error/placeholder IDs
    }
    return true; // ignore optional trailing padding
}

void TrackWaypointTracker::observe(const tN2kMsg& msg, uint32_t now) {
    if (msg.Source>251 || msg.DataLen<0 || msg.DataLen>msg.MaxDataLen) return;
    if (msg.PGN==129285L || msg.PGN==130074L) {
        if (msg.PGN==129285L) ++counters.routes; else ++counters.lists;
        counters.lastListSource=msg.Source;
        if (selectedSource>=0 && msg.Source!=selectedSource) return;
        // First validate *all* entries, then mutate cache. A truncated fast
        // packet must never partially replace names.
        if (!decodeList(msg,now,false)) { ++counters.malformed; return; }
        decodeList(msg,now,true);
        return;
    }
    if (msg.PGN!=129284L) return;
    ++counters.nav; counters.lastNavSource=msg.Source;
    if (selectedSource>=0 && msg.Source!=selectedSource) return;
    if (msg.DataLen<34) { ++counters.malformed; return; }

    unsigned char sid;
    tN2kHeadingReference ref;
    tN2kDistanceCalculationType calc;
    bool crossed, arrived;
    double distance, etaTime, b1, b2, closing;
    int16_t etaDate;
    uint32_t origin, destination;
    Nav n{};
    n.source=msg.Source; n.updated=now;
    if (!ParseN2kNavigationInfo(msg,sid,distance,ref,crossed,arrived,calc,
            etaTime,etaDate,b1,b2,origin,destination,n.lat,n.lon,closing)) {
        ++counters.malformed; return;
    }
    n.id=validId(destination) ? destination : TRACK_NO_ID;
    n.used=n.id!=TRACK_NO_ID || coordsValid(n.lat,n.lon);
    if (std::isfinite(distance) && distance>=0 && distance<=42949672.90) {
        n.dtw=float(distance/1852.0);
        // ETATime is UTC time of day, NOT time remaining. Use closing speed.
        if (std::isfinite(closing) && closing>0 && closing<=327.65) {
            double minutes=distance/closing/60.0;
            if (minutes<=999*60+59) n.ttg=float(minutes);
        }
    }
    for (auto& cur:navs)
        if (cur.used && cur.source==n.source) { cur=n; return; }
    if (!n.used) return;
    for (auto& cur:navs)
        if (!cur.used || uint32_t(now-cur.updated)>=TRACK_NAV_MAX_AGE_MS) { cur=n; return; }
    // Never silently choose an arbitrary source if the fixed table fills up.
    sourceOverflow=true; overflowAt=now;
}

TrackView TrackWaypointTracker::view(uint32_t now) {
    TrackView v{};
    const Nav* nav=nullptr;
    if (sourceOverflow && uint32_t(now-overflowAt)<TRACK_NAV_MAX_AGE_MS) {
        v.state=TrackState::SourceConflict; return v;
    }
    sourceOverflow=false;
    for (const auto& n:navs) {
        if (!n.used || uint32_t(now-n.updated)>=TRACK_NAV_MAX_AGE_MS) continue;
        if (nav) {
            v.state=TrackState::SourceConflict; v.source=nav->source; v.otherSource=n.source;
            return v;
        }
        nav=&n;
    }
    if (!nav) return v;
    v.source=nav->source; v.id=nav->id; v.updated=nav->updated;
    v.dtw=nav->dtw; v.ttg=nav->ttg; v.state=TrackState::IdOnly;
    if (v.id!=TRACK_NO_ID) snprintf(v.name,sizeof(v.name),"WP %lu",(unsigned long)v.id);
    // Exact waypoint ID within the same sender; if coordinates are supplied,
    // a mismatch vetoes the name. A full 32-bit ID cannot be safely truncated
    // to the 16-bit list ID. For such IDs or NA only, permit an unambiguous
    // coordinate match from the same sender.
    Entry* match=nullptr;
    const bool targetCoords=coordsValid(nav->lat,nav->lon);
    const bool idFits=nav->id<0xfffdu;
    for (auto& e:entries) {
        if (!e.used || e.source!=nav->source || uint32_t(now-e.seen)>=NAME_MAX_AGE_MS) continue;
        const bool entryCoords=coordsValid(e.lat,e.lon);
        const bool positionMatch=targetCoords && entryCoords && samePosition(nav->lat,nav->lon,e.lat,e.lon);
        if (idFits ? (e.id!=nav->id || (targetCoords && entryCoords && !positionMatch)) : !positionMatch) continue;
        if (!match) { match=&e; continue; }
        // Different DBs may legitimately repeat a name; do not use conflicting
        // entries (including empty placeholders) as an authoritative name.
        if (strcmp(match->name,e.name)!=0 || (!idFits && match->id!=e.id)) {
            v.state=TrackState::NameConflict; return v;
        }
    }
    if (match && match->name[0]) {
        v.state=TrackState::Named;
        memcpy(v.name,match->name,sizeof(v.name));
        match->seen=now; // active name remains valid on very long legs
    }
    return v;
}

const char* trackStateName(TrackState state) {
    switch (state) {
        case TrackState::NoTarget: return "no-target";
        case TrackState::IdOnly: return "name-missing";
        case TrackState::Named: return "named";
        case TrackState::SourceConflict: return "source-conflict";
        case TrackState::NameConflict: return "name-conflict";
    }
    return "unknown";
}
