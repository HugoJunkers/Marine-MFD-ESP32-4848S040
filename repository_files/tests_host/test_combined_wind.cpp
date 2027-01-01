#include "combined_wind.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <cmath>
#include <vector>
extern "C" uint32_t millis(){return 100;}
LV_FONT_DECLARE(montserrat_36);LV_FONT_DECLARE(montserrat_48);LV_FONT_DECLARE(montserrat_72);LV_FONT_DECLARE(aux_numeric_72_condensed);
static lv_color_t frame[480*480], pixels[480*40], referenceFrame[480*480];
static unsigned flushed=0,flushes=0;
static bool tapAllowed=true;
static bool tapGuard(){return tapAllowed;}
static void flush(lv_disp_drv_t* d,const lv_area_t* a,lv_color_t* color){
    ++flushes;flushed+=lv_area_get_size(a);
    for(int y=a->y1;y<=a->y2;++y)for(int x=a->x1;x<=a->x2;++x,++color)if(x>=0&&x<480&&y>=0&&y<480)frame[y*480+x]=*color;
    lv_disp_flush_ready(d);
}
static void save(const char* name){FILE* f=fopen(name,"wb");assert(f);fprintf(f,"P6\n480 480\n255\n");for(auto c:frame){auto v=lv_color_to32(c);unsigned char rgb[]={static_cast<unsigned char>(v>>16),static_cast<unsigned char>(v>>8),static_cast<unsigned char>(v)};fwrite(rgb,1,3,f);}fclose(f);}
int main(int argc,char** argv){
    using namespace HeadingDisplay;
    assert(fromN2k(0)==Reference::True&&fromN2k(1)==Reference::Magnetic&&fromN2k(2)==Reference::Unknown&&fromN2k(3)==Reference::Unknown);
    Sample h{359.8f,100,Reference::Magnetic,204,true};char b[16];number(b,sizeof(b),shown(h,101));assert(strcmp(b,"000")==0);
    referenceText(b,sizeof(b),"HDG",h,101);assert(strcmp(b,"HDG M")==0);h.reference=Reference::True;referenceText(b,sizeof(b),"HDG",h,101);assert(strcmp(b,"HDG T")==0);h.reference=Reference::Unknown;referenceText(b,sizeof(b),"HDG",h,101);assert(strcmp(b,"HDG ?")==0);
    assert(shown(h,3100)==-1);h.online=false;assert(shown(h,101)==-1);h.online=true;h.stamp=UINT32_MAX-10;assert(shown(h,10)==0);h.stamp=100;
    Filter f;h.degrees=359;assert(f.step(h,101,.5f)==359);h.degrees=1;assert(f.step(h,101,.5f)==0);h.reference=Reference::True;h.degrees=70;assert(f.step(h,101,.5f)==70);h.source=205;h.degrees=80;assert(f.step(h,101,.5f)==80);assert(f.step(h,3100,.5f)==-1);h.stamp=3200;h.degrees=220;assert(f.step(h,3201,.5f)==220);
    puts("PASS: heading reference T/M/unknown, NA/stale/offline, wrap/rounding, source/reference change snap");
    lv_init();static lv_disp_draw_buf_t draw;lv_disp_draw_buf_init(&draw,pixels,nullptr,480*40);
    static lv_disp_drv_t drv;lv_disp_drv_init(&drv);drv.hor_res=480;drv.ver_res=480;drv.draw_buf=&draw;drv.flush_cb=flush;
    auto* disp=lv_disp_drv_register(&drv);CombinedWind wind;auto* scr=wind.build(nullptr,tapGuard);lv_scr_load(scr);
    CombinedWind::AuxData aux;using Field=CombinedWind::AuxField;
    aux.values[0]=5.6f;aux.values[1]=5.2f;aux.values[2]=12.4f;aux.values[3]=78.f;
    aux.values[4]=12.3f;aux.values[5]=32.f;aux.values[6]=17.6f;aux.values[7]=-62.f;aux.values[8]=-1.5f;
    aux.headingRef=Reference::Magnetic;wind.setAux(aux);wind.setSpeed(12.3,lv_color_hex(0x111515));wind.setWindAngle(32,true,lv_color_hex(0xFFFFFF));
    wind.setHeading(78,Reference::Magnetic);lv_refr_now(disp);if(argc>1)save(argv[1]);
    // Actual rendered 72 px digits on both sides, with the narrow 72 px
    // bitmap only when the outer dial would otherwise clip the number.
    assert(lv_obj_get_style_text_font(wind.auxValue(0),0)->line_height==76);
    assert(lv_obj_get_style_text_font(wind.auxValue(1),0)->line_height==76);
    assert(frame[0*480+240].full==lv_color_hex(0x1183CA).full);
    for(auto theme:{AuxTiles::Theme::Wind,AuxTiles::Theme::Heading}){
        for(unsigned side=0;side<2;++side){
            auto anyFits=[&](const char* value){
                for(auto* candidate:{&montserrat_72,&aux_numeric_72_condensed,&montserrat_48,&montserrat_36})
                    if(AuxTiles::fits(candidate,value,side,theme))return true;
                return false;
            };
            assert(anyFits("---"));
            for(int i=0;i<360;++i){char test[16];snprintf(test,sizeof(test),"%03d\xc2\xb0",i);assert(anyFits(test));}
            for(int i=-1000;i<=10000;++i){char test[16];snprintf(test,sizeof(test),"%.1f",i/10.0);assert(anyFits(test));}
        }
    }
    puts("PASS: real glyph bounds for every 0..359 degree value and -100.0..1000.0 in both upper fields on both pages; 72 px typical values");
    assert(wind.heading()==78&&wind.windAngle()==32);flushed=0;assert(!wind.setHeading(78,Reference::Magnetic));lv_refr_now(disp);assert(flushed==0);
    unsigned maxPixels=0,minPixels=230400;uint64_t total=0;
    const char* names[]={"N","30","60","E","120","150","S","210","240","W","300","330"};
    float minInk=1000,maxInk=0,minGap=1000,maxGap=0;
    assert(CombinedWind::OuterRadius==225 && CombinedWind::CenterX==240 && CombinedWind::CenterY==265);
    for(int a=0;a<360;++a){
        flushed=0;wind.setHeading(a,Reference::Magnetic);lv_refr_now(disp);maxPixels=std::max(maxPixels,flushed);minPixels=std::min(minPixels,flushed);total+=flushed;
        auto pt=wind.tickPoint(0,true);assert(std::abs(std::hypot(float(pt.x-CombinedWind::CenterX),float(pt.y-CombinedWind::CenterY))-CombinedWind::TickOuter)<1.f);
        assert(std::abs(pt.x-(CombinedWind::CenterX-CombinedWind::TickOuter*std::sin(a*3.14159265/180)))<1.f);
        assert(std::abs(pt.y-(CombinedWind::CenterY-CombinedWind::TickOuter*std::cos(a*3.14159265/180)))<1.f);
        WindRose::InkBounds ink[CombinedWind::LabelCount];
        for(int i=0;i<CombinedWind::LabelCount;++i){
            auto area=wind.numberArea(i);assert(area.x1>=0&&area.x2<480&&area.y1>=0&&area.y2<500);
            auto b=WindRose::glyphBounds(i%3==0?&montserrat_48:&montserrat_36,names[i]);
            b.x1+=area.x1;b.x2+=area.x1;b.y1+=area.y1;b.y2+=area.y1;ink[i]=b;
            const float near=WindRose::distanceToInk({240,265},b);
            const float far=std::hypot(std::max(std::fabs(b.x1-240),std::fabs(b.x2-240)),std::max(std::fabs(b.y1-265),std::fabs(b.y2-265)));
            minInk=std::min(minInk,near);maxInk=std::max(maxInk,far);
            // Every bold number stays off the inner divider and the outer
            // coloured band, even at the tightest diagonal/side orientation.
            assert(near>=CombinedWind::InnerRadius+1.f);
            assert(far<=CombinedWind::ColourRadius-CombinedWind::ColourWidth);
            const float gap=WindRose::distanceToInk(wind.tickPoint(i*6,false),b);
            minGap=std::min(minGap,gap);maxGap=std::max(maxGap,gap);
        }
        for(int i=0;i<CombinedWind::LabelCount;++i){
            const auto& a=ink[i];const auto& b=ink[(i+1)%CombinedWind::LabelCount];
            assert(a.x2<b.x1||a.x1>b.x2||a.y2<b.y1||a.y1>b.y2);
        }
        // Repaint everything and compare with incremental dirty regions;
        // detect even a single left-behind tick or glyph pixel.
        std::memcpy(referenceFrame,frame,sizeof(frame));lv_obj_invalidate(scr);lv_refr_now(disp);
        if(memcmp(referenceFrame,frame,sizeof(frame))!=0){int n=0;for(int y=0;y<480;++y)for(int x=0;x<480;++x)if(referenceFrame[y*480+x].full!=frame[y*480+x].full){if(n<5)printf("mismatch at %d,%d hdg=%d\n",x,y,a);++n;}printf("dirty mismatch %d pixels\n",n);return 1;}
    }
    printf("PASS: whole 360-degree compass sweep, partial vs full redraw pixel-identical. Changed-heading flush pixels min=%u max=%u mean=%.1f\n",minPixels,maxPixels,double(total)/360);
    printf("PASS: bold 36/48 scale over 360 headings; no overlap between neighbours; ink radius %.2f..%.2f px, tick gap %.2f..%.2f px\n",minInk,maxInk,minGap,maxGap);
    // Independent vector needle updates must also leave no stale pixels.
    unsigned maxNeedlePixels=0,maxNeedleDiff=0,maxComponentDelta=0,totalDiff=0;
    for(int i=0;i<364;++i){int a=i<360?i:(i-360)*90;
        flushed=0;wind.setWindAngle(a,true,lv_color_hex(0xFFFFFF));lv_refr_now(disp);maxNeedlePixels=std::max(maxNeedlePixels,flushed);
        std::memcpy(referenceFrame,frame,sizeof(frame));lv_obj_invalidate(scr);lv_refr_now(disp);
        unsigned diff=0;
        for(int p=0;p<480*480;++p)if(referenceFrame[p].full!=frame[p].full){
            ++diff;const auto x=referenceFrame[p],y=frame[p];
            unsigned delta=std::max({unsigned(std::abs(int(x.ch.red)-int(y.ch.red))),unsigned(std::abs(int(x.ch.green)-int(y.ch.green))),unsigned(std::abs(int(x.ch.blue)-int(y.ch.blue)))});
            maxComponentDelta=std::max(maxComponentDelta,delta);
            if(delta>0)printf("needle mismatch %d,%d a=%d delta=%u\n",p%480,p/480,a,delta);
        }
        maxNeedleDiff=std::max(maxNeedleDiff,diff);totalDiff+=diff;
    }
    printf("Needle sweep and four quarter-turn jumps: max flushed pixels=%u, max AA pixel differences=%u, total=%u, max RGB565 channel delta=%u\n",maxNeedlePixels,maxNeedleDiff,totalDiff,maxComponentDelta);
    // The enlarged arrow and foreground text must compose identically.
    assert(maxNeedleDiff==0&&maxComponentDelta==0);
    puts("PASS: full 360-degree wind needle sweep and large jumps, pixel-identical dirty vs full repaint");
    // Move both bearings and wind needle in different directions; the arrow
    // is below the numbered scale and may pass behind its letters.
    for(int i=0;i<24;++i){wind.setHeading((i*37)%360,Reference::Magnetic);wind.setWindAngle((i*71)%360,true,lv_color_hex(0xFFFFFF));lv_refr_now(disp);std::memcpy(referenceFrame,frame,sizeof(frame));lv_obj_invalidate(scr);lv_refr_now(disp);assert(memcmp(referenceFrame,frame,sizeof(frame))==0);}
    puts("PASS: combined heading/wind jumps, pixel-identical foreground labels");
    // Actual rendered base must meet the SAME circle at all visible angles,
    // with no red pixels leaking inside the white inner disk. Keep the
    // enlarged width/height, with label and bottom-panel occlusion intentional.
    wind.setHeading(-1,Reference::Unknown);unsigned minRed=10000;
    float minBase=1000.f,minTip=1000.f,maxTip=0.f;
    for(int a:{0,30,60,90,270,300,330}){
        wind.setWindAngle(a,true,lv_color_hex(0xFFFFFF));lv_refr_now(disp);
        unsigned red=0;float rmin=1000.f,rmax=0.f;
        for(int y=0;y<480;++y)for(int x=0;x<480;++x){
            const float r=std::hypot(float(x-240),float(y-265));
            if(r<200&&frame[y*480+x].full==lv_color_hex(0xFF331C).full){
                ++red;rmin=std::min(rmin,r);rmax=std::max(rmax,r);
            }
        }
        minRed=std::min(minRed,red);minBase=std::min(minBase,rmin);
        minTip=std::min(minTip,rmax);maxTip=std::max(maxTip,rmax);
        assert(rmin>=CombinedWind::InnerRadius-1.5f&&rmin<=CombinedWind::InnerRadius+2.f);
        // The narrow apex is covered by the 2 px black side strokes;
        // the solid-colour extent is slightly shorter than the geometry.
        float outlineTip=0.f;
        for(int y=0;y<480;++y)for(int x=0;x<480;++x){
            float r=std::hypot(float(x-240),float(y-265));
            if(r>180&&r<199&&frame[y*480+x].full==lv_color_hex(0x17191B).full)
                outlineTip=std::max(outlineTip,r);
        }
        printf("curved arrow %d deg: solid base %.2f tip %.2f outline %.2f count %u\n",a,rmin,rmax,outlineTip,red);
        assert(rmax>=184.f&&rmax<=194.f);
        assert(outlineTip>=189.f&&outlineTip<=194.f);
    }
    printf("PASS: curved arrow base begins at r>=%.2f px; visible tip radius %.2f..%.2f, min %u solid red pixels\n",minBase,minTip,maxTip,minRed);
    assert(minRed>=1400);
    wind.setHeading(78,Reference::True);wind.setMode(true);wind.setWindAngle(-62,true,lv_color_hex(0x0088FF));wind.setSpeed(17.6,lv_color_hex(0x0066CC));lv_refr_now(disp);if(argc>2)save(argv[2]);
    wind.setHeading(-1,Reference::Unknown);wind.setWindAngle(0,false,lv_color_hex(0x555555));wind.setSpeed(-1,lv_color_hex(0x555555));lv_refr_now(disp);assert(wind.heading()==-1&&wind.windAngle()==-1);if(argc>3)save(argv[3]);
    puts("PASS: independent wind angle/heading and unavailable states");
    // All colours and relative angle marks remain stationary even without HDG.
    auto sample=[&](int degree,int radius){double a=degree*3.141592653589793/180.0;int x=240+lround(radius*sin(a)),y=265-lround(radius*cos(a));assert(x>=0&&x<480&&y>=0&&y<480);return frame[y*480+x].full;};
    assert(sample(30,212)==lv_color_hex(0x22AC48).full);
    assert(sample(330,212)==lv_color_hex(0xE12D32).full);
    for(int a:{110,120,240,250})assert(sample(a,212)==lv_color_hex(0xA2A5A8).full);
    for(int a:{45,90,135,225,270,315}){assert(sample(a,212)==lv_color_hex(0xFFFFFF).full);assert(sample(a,200)==lv_color_hex(0x305C78).full);}
    puts("PASS: fixed forward port/starboard colours, grey aft sectors and two-tone 45-degree marks");
    auto click=[](lv_obj_t* o){lv_event_send(o,LV_EVENT_CLICKED,nullptr);};
    auto check=[&](unsigned side,const char* value,const char* title){assert(strcmp(lv_label_get_text(wind.auxValue(side)),value)==0);assert(strcmp(lv_label_get_text(wind.auxTitle(side)),title)==0);};
    wind.setHeading(78,Reference::Magnetic);wind.setMode(false);wind.setWindAngle(32,true,lv_color_hex(0xFFFFFF));wind.setSpeed(12.3f,lv_color_hex(0x151515));lv_refr_now(disp);
    check(0,"5.6","SOG kn");check(1,"12.4","Depth m");
    tapAllowed=false;click(wind.auxTile(0));assert(!wind.auxMenuOpen());tapAllowed=true;
    click(wind.auxTile(0));assert(wind.auxMenuOpen());lv_refr_now(disp);if(argc>4)save(argv[4]);
    tapAllowed=false;click(wind.auxRow(Field::HDG));assert(wind.auxMenuOpen()&&wind.auxSelection(0)==Field::SOG);tapAllowed=true;
    click(wind.auxRow(Field::HDG));assert(!wind.auxMenuOpen());check(0,"078\xc2\xb0","HDG M");check(1,"12.4","Depth m");
    click(wind.auxTile(1));lv_refr_now(disp);if(argc>5)save(argv[5]);click(wind.auxRow(Field::TWA));check(1,"062\xc2\xb0","TWA P");
    assert(lv_obj_get_style_text_font(wind.auxValue(0),0)->line_height==76);assert(lv_obj_get_style_text_font(wind.auxValue(1),0)->line_height==76);
    lv_refr_now(disp);if(argc>6)save(argv[6]);
    aux.headingRef=Reference::True;wind.setAux(aux);check(0,"078\xc2\xb0","HDG T");
    aux.headingRef=Reference::Unknown;wind.setAux(aux);check(0,"078\xc2\xb0","HDG ?");
    const char* values[]={"5.6","5.2","12.4","078\xc2\xb0","12.3","032\xc2\xb0","17.6","062\xc2\xb0","-1.5"};
    const char* titles[]={"SOG kn","STW kn","Depth m","HDG ?","AWS kn","AWA S","TWS kn","TWA P","Temp \xc2\xb0""C"};
    for(unsigned i=0;i<CombinedWind::AuxCount;++i){
        click(wind.auxTile(0));click(wind.auxRow(static_cast<Field>(i)));check(0,values[i],titles[i]);
    }
    assert(wind.auxSelection(1)==Field::TWA);
    click(wind.auxTile(1));click(wind.auxMenuOverlay());assert(!wind.auxMenuOpen()&&wind.auxSelection(1)==Field::TWA);
    click(wind.auxTile(1));auto* other=lv_obj_create(nullptr);lv_scr_load(other);assert(!wind.auxMenuOpen());lv_scr_load(scr);assert(wind.auxSelection(0)==Field::Temp&&wind.auxSelection(1)==Field::TWA);
    check(0,"-1.5","Temp \xc2\xb0""C");wind.setAux(CombinedWind::AuxData{});check(0,"---","Temp \xc2\xb0""C");check(1,"---","TWA");
    wind.setAux(aux);lv_refr_now(disp);
    // Repeated opening and closing uses the same objects and must restore
    // the exact image; not even one residual menu pixel is acceptable.
    const auto count=lv_obj_get_child_cnt(scr);
    for(int j=0;j<20;++j){click(wind.auxTile(j%2));lv_refr_now(disp);wind.setHeading(j*17,Reference::Magnetic);wind.setWindAngle(j*29,true,lv_color_hex(0xFFFFFF));lv_refr_now(disp);click(wind.auxMenuOverlay());lv_refr_now(disp);
        memcpy(referenceFrame,frame,sizeof(frame));lv_obj_invalidate(scr);lv_refr_now(disp);assert(memcmp(referenceFrame,frame,sizeof(frame))==0);
        assert(lv_obj_get_child_cnt(scr)==count);
    }
    puts("PASS: both independent fields, all 9 choices, T/M/?, stale values, gesture guard, dismiss, page retention and pixel-identical menu redraws");
}
