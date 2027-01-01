#include "track_waypoint.h"
#include <N2kMessages.h>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

uint32_t fake_ms=0;
static tN2kMsg nav(uint32_t id, double lat=54.1, double lon=13.2, uint8_t src=15,
                  double distance=1852, double closing=2.0) {
    tN2kMsg m;
    SetN2kPGN129284(m,1,distance,N2khr_true,false,false,N2kdct_GreatCircle,
        36000,20000,0,0,1,id,lat,lon,closing);
    m.Source=src;
    return m;
}
static tN2kMsg route(uint8_t src=15, uint16_t db=1) {
    tN2kMsg m;
    // Nonzero route ID at byte 6, unrelated route name, previous/active/next.
    SetN2kPGN129285(m,0,db,0x4443,N2kdir_forward,"ROUTE NOT A WAYPOINT");
    assert(AppendN2kPGN129285(m,1,"ORIGIN",54.0,13.1));
    assert(AppendN2kPGN129285(m,2,"TARIFA",54.1,13.2));
    assert(AppendN2kPGN129285(m,3,"NEXT",54.2,13.3));
    m.Source=src;
    return m;
}
static tN2kMsg list(uint16_t id,const char* name,double lat=54.1,double lon=13.2,
                  uint8_t src=15,uint16_t db=1) {
    tN2kMsg m;
    SetN2kPGN130074(m,0,1,db);
    // Library uses non-const char* but does not mutate string.
    char buf[64]; snprintf(buf,sizeof(buf),"%s",name);
    assert(AppendN2kPGN130074(m,id,buf,lat,lon));
    m.Source=src; return m;
}
static void named(TrackWaypointTracker& t,uint32_t now,const char* expected) {
    auto v=t.view(now);
    assert(v.state==TrackState::Named);
    assert(strcmp(v.name,expected)==0);
}
static void only(TrackWaypointTracker& t,uint32_t now,const char* expected) {
    auto v=t.view(now);
    assert(v.state==TrackState::IdOnly);
    assert(strcmp(v.name,expected)==0);
}
int main() {
    TrackWaypointTracker t;
    t.observe(route(),100); // route before navigation, even before Track is selected
    assert(t.view(100).state==TrackState::NoTarget);
    t.observe(nav(2),200); named(t,200,"TARIFA");
    auto v=t.view(200);
    assert(std::abs(v.dtw-1)<0.001 && std::abs(v.ttg-15.433333)<0.001);
    t.observe(nav(3,54.2,13.3),300); named(t,300,"NEXT");
    t.observe(nav(4,54.3,13.4),400); only(t,400,"WP 4"); // no old name
    t.observe(list(4,"DESTINATION WITH A LONG NAME",54.3,13.4),450);
    named(t,450,"DESTINATION WITH A LONG NAME");
    t.observe(nav(4,54.3,13.4,15,N2kDoubleNA,N2kDoubleNA),500);
    v=t.view(500); assert(v.dtw<0 && v.ttg<0); // clear invalid distance and ETA
    assert(t.view(5500).state==TrackState::NoTarget);

    t.reset(); t.observe(nav(2),100); only(t,100,"WP 2");
    t.observe(route(17),120); only(t,120,"WP 2"); // never cross-match CAN sources
    t.observe(route(),140); named(t,140,"TARIFA");
    t.observe(nav(2,54.1,13.2,17),160);
    assert(t.view(160).state==TrackState::SourceConflict);
    t.observe(nav(2),5200); named(t,5200,"TARIFA");
    TrackWaypointTracker pinned(15);
    pinned.observe(nav(2,54.1,13.2,17),1);
    pinned.observe(route(17),1);
    pinned.observe(nav(2),2);
    only(pinned,2,"WP 2");
    pinned.observe(route(),3); named(pinned,3,"TARIFA");

    t.reset(); t.observe(nav(2,54.4,13.2),100);
    t.observe(route(),101); only(t,101,"WP 2"); // reused ID, wrong position
    t.observe(list(2,"CORRECT",54.4,13.2),102); named(t,102,"CORRECT");
    t.observe(list(2,"OTHER",54.4,13.2,15,2),103);
    assert(t.view(103).state==TrackState::NameConflict);
    t.reset(); t.observe(nav(0x12340002),100);
    t.observe(route(),110); named(t,110,"TARIFA"); // 32-bit ID, unique exact coordinate
    t.observe(list(8,"OTHER"),120);
    assert(t.view(120).state==TrackState::NameConflict);

    t.reset(); t.observe(nav(2),100);
    auto malformed=route(); malformed.DataLen-=3;
    t.observe(malformed,110); only(t,110,"WP 2");
    assert(t.stats().malformed==1);
    malformed=route(); malformed.Data[9]=200; // impossible route string length
    t.observe(malformed,120); only(t,120,"WP 2");
    malformed=nav(2); malformed.DataLen=20;
    t.observe(malformed,130); assert(t.stats().malformed==3);
    t.observe(route(),140); named(t,140,"TARIFA");
    t.observe(list(2,"N/A"),150); only(t,150,"WP 2"); // explicit placeholder, not a name
    t.observe(nav(TRACK_NO_ID,N2kDoubleNA,N2kDoubleNA),160);
    assert(t.view(160).state==TrackState::NoTarget);

    // Library builder emits Unicode STRING_LAU for a UTF-8 accented name.
    t.reset(); auto unicode=route();
    SetN2kPGN129285(unicode,0,1,7,N2kdir_reverse,"R\xc3\xbct");
    assert(AppendN2kPGN129285(unicode,2,"P\xc3\xb6\xc3\xb6l",54.1,13.2));
    unicode.Source=15;
    t.observe(unicode,100); t.observe(nav(2),110); named(t,110,"Pool");
    // Millis rollover must not make a fresh name stale.
    t.reset(); t.observe(route(),0xffffff00u); t.observe(nav(2),0xffffff10u);
    named(t,0x00000010u,"TARIFA");
    assert(t.view(0x00002000u).state==TrackState::NoTarget);
    t.reset(); assert(t.view(0x00002000u).state==TrackState::NoTarget);
    t.observe(nav(2),0x00002001u); only(t,0x00002001u,"WP 2");

    t.reset(); t.observe(route(),10); t.observe(nav(2),11);
    named(t,11,"TARIFA");
    // Name is refreshed only while actively matched, not discarded after six hours.
    for (uint32_t now=1000; now<7u*3600*1000; now+=1000) {
        t.observe(nav(2),now); named(t,now,"TARIFA");
    }
    puts("PASS: waypoint identity, arbitrary list order, name encodings, target change, source/DB isolation, stale/malformed data, rollover, TTG, long leg");
}
