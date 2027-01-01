#include "combined_wind.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
LV_FONT_DECLARE(montserrat_18);
LV_FONT_DECLARE(montserrat_36);
LV_FONT_DECLARE(montserrat_48);
LV_FONT_DECLARE(montserrat_72);
LV_FONT_DECLARE(montserrat_120);
namespace {
using H=HeadingDisplay::Reference;
constexpr int Cx=CombinedWind::CenterX,Cy=CombinedWind::CenterY;
constexpr int R=CombinedWind::OuterRadius;
// Enlarge the arrow for distance reading (63 x 64 px, previously 42 x 42 px).
// Preserve the 63 px radial height / 64 px width. The base chord is
// placed just inside the inner circle; the exact existing circular disk
// and its 3 px border are painted over the chord. This cuts the base to
// the same concentric arc without an extra mask, canvas or concave polygon.
constexpr int NeedleTip=CombinedWind::InnerRadius+63,NeedleBase=124,NeedleHalfWidth=33;
constexpr int ColourRadius=CombinedWind::ColourRadius, ColourWidth=CombinedWind::ColourWidth;
constexpr float TickLabelGap=4.f;
constexpr const char* names[]={"N","30","60","E","120","150","S","210","240","W","300","330"};
lv_color_t col(uint32_t c){return lv_color_hex(c);}
int roundDiv(int v){return (v+(v>=0?LV_TRIGO_SIN_MAX/2:-LV_TRIGO_SIN_MAX/2))/LV_TRIGO_SIN_MAX;}
lv_point_t polar(int deg,int radius) {
    return {lv_coord_t(Cx+roundDiv(radius*int(lv_trigo_sin(deg)))),
            lv_coord_t(Cy-roundDiv(radius*int(lv_trigo_cos(deg))))};
}
lv_obj_t* blank(lv_obj_t* parent,int x,int y,int w,int h) {
    lv_obj_t* o=lv_obj_create(parent);lv_obj_remove_style_all(o);
    lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,h);
    lv_obj_clear_flag(o,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);return o;
}
lv_obj_t* rect(lv_obj_t* parent,int x,int y,int w,int h,int radius,uint32_t rgb,uint32_t border=0,int bw=0){
    auto* o=blank(parent,x,y,w,h);lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);
    lv_obj_set_style_bg_color(o,col(rgb),0);lv_obj_set_style_radius(o,radius,0);
    lv_obj_set_style_border_width(o,bw,0);lv_obj_set_style_border_color(o,col(border),0);return o;
}
lv_obj_t* label(lv_obj_t* parent,const char* text,const lv_font_t* font,uint32_t rgb,int cx,int cy,int width=0){
    auto* o=lv_label_create(parent);lv_obj_remove_style_all(o);
    lv_obj_set_style_text_font(o,font,0);lv_obj_set_style_text_color(o,col(rgb),0);
    lv_obj_set_style_text_align(o,LV_TEXT_ALIGN_CENTER,0);
    lv_obj_set_style_text_letter_space(o,0,0);lv_obj_set_style_text_line_space(o,0,0);
    if(width){lv_obj_set_width(o,width);lv_label_set_long_mode(o,LV_LABEL_LONG_CLIP);}
    lv_label_set_text(o,text);lv_obj_set_pos(o,cx-(width?width:lv_obj_get_width(o))/2,cy-font->line_height/2);
    lv_obj_clear_flag(o,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);return o;
}
void text(lv_obj_t* o,const char* s){if(std::strcmp(lv_label_get_text(o),s)!=0)lv_label_set_text(o,s);}
void color(lv_obj_t* o,lv_color_t c){if(lv_obj_get_style_text_color(o,0).full!=c.full)lv_obj_set_style_text_color(o,c,0);}
void font(lv_obj_t* o,const lv_font_t* f){if(lv_obj_get_style_text_font(o,0)!=f)lv_obj_set_style_text_font(o,f,0);}
int width(const lv_font_t* f,const char* s){lv_point_t p;lv_txt_get_size(&p,s,f,0,0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);return p.x;}
void arc(lv_obj_t* parent,uint32_t rgb,int start,int end){
    auto* a=lv_arc_create(parent);lv_obj_remove_style_all(a);
    lv_obj_set_size(a,2*ColourRadius,2*ColourRadius);
    lv_obj_set_pos(a,Cx-ColourRadius,Cy-ColourRadius);
    lv_obj_set_style_pad_all(a,0,0);
    lv_obj_set_style_arc_color(a,col(rgb),LV_PART_MAIN);lv_obj_set_style_arc_opa(a,LV_OPA_COVER,LV_PART_MAIN);
    lv_obj_set_style_arc_width(a,ColourWidth,LV_PART_MAIN);lv_obj_set_style_arc_rounded(a,false,LV_PART_MAIN);
    lv_obj_set_style_arc_opa(a,LV_OPA_TRANSP,LV_PART_INDICATOR);lv_obj_set_style_bg_opa(a,LV_OPA_TRANSP,LV_PART_KNOB);
    lv_arc_set_bg_angles(a,start,end);lv_obj_clear_flag(a,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
}
void polygon(lv_draw_ctx_t* ctx,const lv_point_t* p,unsigned n,uint32_t rgb){lv_draw_rect_dsc_t d;lv_draw_rect_dsc_init(&d);d.bg_color=col(rgb);d.bg_opa=LV_OPA_COVER;lv_draw_polygon(ctx,&d,p,n);}
void line(lv_draw_ctx_t* ctx,lv_point_t a,lv_point_t b,int w,uint32_t rgb){lv_draw_line_dsc_t d;lv_draw_line_dsc_init(&d);d.color=col(rgb);d.width=w;lv_draw_line(ctx,&d,&a,&b);}
bool overlaps(const lv_area_t& a,const lv_area_t& b){return a.x1<=b.x2&&a.x2>=b.x1&&a.y1<=b.y2&&a.y2>=b.y1;}
}
lv_obj_t* CombinedWind::build(lv_event_cb_t cb, TapGuard guard){
    screen=lv_obj_create(nullptr);lv_obj_remove_style_all(screen);lv_obj_set_style_bg_color(screen,col(0x101219),0);lv_obj_set_style_bg_opa(screen,LV_OPA_COVER,0);
    lv_obj_clear_flag(screen,LV_OBJ_FLAG_SCROLLABLE);
    // Keep the 180x100 fields behind the unchanged 450 px dial.
    aux.buildTiles(screen,guard,AuxTiles::Theme::Wind);
    // High-contrast scale: solid black outer rim, saturated stationary red /
    // green bands inside it and a clear, light field for rotating numbers.
    rect(screen,Cx-R,Cy-R,2*R,2*R,R,0xF0F1F2,0x090A0B,6);
    // Boat-relative colours, not rotating heading sectors. Red/green only
    // forward of the beam (0..90° each); neutral grey on both aft quarters.
    // LVGL arc convention: 0=right, 90=down, 180=left, 270=bow.
    arc(screen,0xA2A5A8,0,180);
    arc(screen,0xE12D32,180,270);
    arc(screen,0x22AC48,270,0);
    // Draw the arrow underneath the circular disk. The disk masks the base
    // and its outline exactly along the same antialiased circle boundary,
    // at every bearing. All other widget ordering stays unchanged.
    needle=blank(screen,0,0,480,480);lv_obj_add_event_cb(needle,drawNeedle,LV_EVENT_DRAW_MAIN,this);
    rect(screen,Cx-InnerRadius,Cy-InnerRadius,2*InnerRadius,2*InnerRadius,InnerRadius,0xFFFFFF,0x202327,3);
    // Bearings still take precedence over the arrow; centre and lower panel
    // remain in the foreground.
    ring=blank(screen,0,0,480,480);lv_obj_add_event_cb(ring,drawRing,LV_EVENT_DRAW_MAIN,this);
    for(int i=0;i<LabelCount;++i){auto& m=marks[i];m.text=names[i];m.font=i%3==0?&montserrat_48:&montserrat_36;m.ink=WindRose::glyphBounds(m.font,m.text);m.width=width(m.font,m.text);}
    auto* index=blank(screen,224,0,32,55);lv_obj_add_event_cb(index,drawIndex,LV_EVENT_DRAW_MAIN,this);
    // Fixed centre content. Split speed font to retain large readable digits.
    speedTitle=label(screen,"AWS",&lv_font_montserrat_24,0x626A70,240,201,100);
    speedInt=label(screen,"--",&montserrat_120,0x111515,210,265,154);
    speedDec=label(screen,".-",&montserrat_72,0x111515,320,280,84);
    label(screen,"Kts",&lv_font_montserrat_24,0x626A70,240,322,90);
    mode=lv_btn_create(screen);lv_obj_remove_style_all(mode);lv_obj_set_size(mode,108,43);lv_obj_set_pos(mode,186,335);
    lv_obj_set_style_bg_color(mode,col(0x840E16),0);lv_obj_set_style_bg_opa(mode,LV_OPA_COVER,0);lv_obj_set_style_radius(mode,7,0);
    lv_obj_clear_flag(mode,LV_OBJ_FLAG_SCROLLABLE);if(cb)lv_obj_add_event_cb(mode,cb,LV_EVENT_CLICKED,nullptr);
    modeText=lv_label_create(mode);lv_obj_remove_style_all(modeText);lv_obj_set_style_text_font(modeText,&montserrat_36,0);lv_obj_set_style_text_color(modeText,col(0xFFFFFF),0);lv_label_set_text(modeText,"App");lv_obj_center(modeText);

    auto* panel=blank(screen,66,396,348,84);lv_obj_add_event_cb(panel,drawPanel,LV_EVENT_DRAW_MAIN,this);
    angleTitle=label(screen,"AWA",&montserrat_18,0xBAC9D6,160,414,140);
    headingTitle=label(screen,"HDG -",&montserrat_18,0xBAC9D6,320,414,140);
    angleText=label(screen,"---",&montserrat_36,0xFFFFFF,160,451,150);
    headingText=label(screen,"---",&montserrat_48,0xFFFFFF,320,450,148);
    aux.buildOverlay();
    setSpeed(-1,col(0x555555));setHeading(-1,H::Unknown);
    return screen;
}
void CombinedWind::setMode(bool isTrue){
    if(trueMode==isTrue)return;trueMode=isTrue;
    text(modeText,isTrue?"True":"App");text(speedTitle,isTrue?"TWS":"AWS");text(angleTitle,isTrue?"TWA":"AWA");
    lv_obj_set_style_bg_color(mode,col(isTrue?0x125B99:0x840E16),0);
    if(drawnWind>=0)lv_obj_invalidate_area(needle,&needleBounds);
}
void CombinedWind::setSpeed(float knots,lv_color_t c){
    const int k=std::isfinite(knots)&&knots>=0&&knots<1000?int(std::lround(knots*10)):-1;
    color(speedInt,c);color(speedDec,c);
    if(k==speedTenths)return;speedTenths=k;
    char a[12],b[8];if(k>=0){std::snprintf(a,sizeof(a),"%d",k/10);std::snprintf(b,sizeof(b),".%d",k%10);}else{std::strcpy(a,"--");std::strcpy(b,".-");}
    const lv_font_t* fa=&montserrat_120,*fb=&montserrat_72;int wa=width(fa,a),wb=width(fb,b);
    if(wa+wb+2>222){fa=&montserrat_72;fb=&montserrat_48;wa=width(fa,a);wb=width(fb,b);}
    // Align the actual font baselines, not top edges of differing line heights.
    int x=Cx-(wa+wb+2)/2;int baseline=297;
    font(speedInt,fa);font(speedDec,fb);text(speedInt,a);text(speedDec,b);
    lv_obj_set_width(speedInt,wa);lv_obj_set_pos(speedInt,x,baseline+fa->base_line-fa->line_height);
    lv_obj_set_width(speedDec,wb);lv_obj_set_pos(speedDec,x+wa+2,baseline+fb->base_line-fb->line_height);
}
void CombinedWind::setWindAngle(float deg,bool valid,lv_color_t c){
    int a=valid&&std::isfinite(deg)?HeadingDisplay::rounded(deg):-1;
    uint32_t rgb=trueMode?0x168BFF:0xFF331C;
    if(c.full==col(0xBB8800).full)rgb=0xBB8800;
    lv_color_t newColor=col(rgb);
    if(a!=drawnWind||newColor.full!=needleColor.full){
        const bool oldValid=drawnWind>=0;
        const lv_area_t oldArea=needleBounds;
        drawnWind=a;needleColor=newColor;
        // A fixed transparent draw layer avoids LVGL invalidating intermediate
        // positions/sizes while the enlarged triangle is moved. Only the old
        // and new triangle bounds are dirtied; merge adjacent bounds so their
        // antialiased foreground is composited once per refresh.
        if(a>=0){
            const auto tip=polar(a,NeedleTip),base=polar(a,NeedleBase);
            const int dx=roundDiv(NeedleHalfWidth*lv_trigo_cos(a)),dy=roundDiv(NeedleHalfWidth*lv_trigo_sin(a));
            needlePoints[0]=tip;needlePoints[1]={lv_coord_t(base.x+dx),lv_coord_t(base.y+dy)};needlePoints[2]={lv_coord_t(base.x-dx),lv_coord_t(base.y-dy)};
            needleBounds={lv_coord_t(std::min({needlePoints[0].x,needlePoints[1].x,needlePoints[2].x})-3),
              lv_coord_t(std::min({needlePoints[0].y,needlePoints[1].y,needlePoints[2].y})-3),
              lv_coord_t(std::max({needlePoints[0].x,needlePoints[1].x,needlePoints[2].x})+3),
              lv_coord_t(std::max({needlePoints[0].y,needlePoints[1].y,needlePoints[2].y})+3)};
        }
        // Render the complete mode button when the dirty rectangle reaches it.
        const lv_area_t modeArea={182,331,297,381};
        auto includeMode=[&](lv_area_t area){
            if(overlaps(area,modeArea))_lv_area_join(&area,&area,&modeArea);
            return area;
        };
        if(oldValid&&a>=0&&overlaps(oldArea,needleBounds)){
            lv_area_t area;_lv_area_join(&area,&oldArea,&needleBounds);
            area=includeMode(area);lv_obj_invalidate_area(needle,&area);
        }else{
            if(oldValid){auto area=includeMode(oldArea);lv_obj_invalidate_area(needle,&area);}
            if(a>=0){auto area=includeMode(needleBounds);lv_obj_invalidate_area(needle,&area);}
        }
    }
    char b[16];if(a<0)std::strcpy(b,"---");else if(a==0||a==180)std::snprintf(b,sizeof(b),"%03d\xc2\xb0",a);else std::snprintf(b,sizeof(b),"%03d\xc2\xb0 %c",a>180?360-a:a,a>180?'P':'S');
    text(angleText,b);color(angleText,c);
}
void CombinedWind::updateGeometry(int hdg){
    for(int i=0;i<TickCount;++i){const int a=i*5-hdg;auto& t=ticks[i];t.outer=polar(a,TickOuter);t.inner=polar(a,i%6==0?TickMajorInner:i%2==0?213:217);t.bounds={lv_coord_t(std::min(t.outer.x,t.inner.x)-3),lv_coord_t(std::min(t.outer.y,t.inner.y)-3),lv_coord_t(std::max(t.outer.x,t.inner.x)+3),lv_coord_t(std::max(t.outer.y,t.inner.y)+3)};}
    for(int i=0;i<LabelCount;++i){auto& m=marks[i];const int a=i*30-hdg;float ux=float(lv_trigo_sin(a))/LV_TRIGO_SIN_MAX,uy=-float(lv_trigo_cos(a))/LV_TRIGO_SIN_MAX;
        // Fit actual bold glyph bounds to the shorter major tick. The larger
        // labels stay in the original radial direction without reducing the
        // 450 px outside diameter.
        float lo=0,hi=70,hw=(m.ink.x2-m.ink.x1)/2,hh=(m.ink.y2-m.ink.y1)/2;
        for(int j=0;j<10;++j){float d=(lo+hi)*.5f;float x=std::max(0.f,std::fabs(ux)*d-hw),y=std::max(0.f,std::fabs(uy)*d-hh);if(x*x+y*y<TickLabelGap*TickLabelGap)lo=d;else hi=d;}
        float radius=TickMajorInner-(lo+hi)*.5f;
        // A wide horizontal three-digit glyph can have a corner protruding
        // into the coloured band, even when its nearest gap is correct.
        // Bound its farthest corner radially, with rounding clearance.
        // This preserves the larger font and leaves the colour bands clean.
        constexpr float maxInkRadius=ColourRadius-ColourWidth-1.25f;
        const float support=std::fabs(ux)*hw+std::fabs(uy)*hh;
        const float limit=-support+std::sqrt(support*support+maxInkRadius*maxInkRadius-hw*hw-hh*hh);
        radius=std::min(radius,limit);
        int x=std::lround(Cx+radius*ux-(m.ink.x1+m.ink.x2)*.5f),y=std::lround(Cy+radius*uy-(m.ink.y1+m.ink.y2)*.5f);
        m.area={lv_coord_t(x),lv_coord_t(y),lv_coord_t(x+m.width-1),lv_coord_t(y+m.font->line_height-1)};
    }
}
void CombinedWind::invalidateRing(){
    // Keep an inscribed 184x184 square of stationary central content out of the
    // requested dirty regions. LVGL may still merge regions; measure real flush.
    constexpr lv_area_t bands[]={{14,39,465,172},{14,173,147,357},{332,173,465,357},{14,358,465,479}};
    for(const auto& a:bands)lv_obj_invalidate_area(ring,&a);
}
bool CombinedWind::setHeading(int degree,H ref){
    if(degree>=0)degree%=360;else degree=-1;
    char b[18];HeadingDisplay::number(b,sizeof(b),degree,true);text(headingText,b);
    std::snprintf(b,sizeof(b),"HDG %c",degree<0?'-':HeadingDisplay::suffix(ref));text(headingTitle,b);
    color(headingText,col(degree<0?0x888C91:0xFFFFFF));
    bool changed=degree!=drawnHeading;
    if(changed){drawnHeading=degree;if(degree>=0)updateGeometry(degree);invalidateRing();}
    drawnRef=ref;return changed;
}
lv_point_t CombinedWind::tickPoint(int i,bool outer)const{return outer?ticks[i].outer:ticks[i].inner;}
lv_area_t CombinedWind::numberArea(int i)const{return marks[i].area;}
void CombinedWind::drawRing(lv_event_t* e){auto* self=static_cast<CombinedWind*>(lv_event_get_user_data(e));auto* ctx=lv_event_get_draw_ctx(e);if(self->drawnHeading>=0)for(int i=0;i<TickCount;++i){const auto& t=self->ticks[i];if(overlaps(t.bounds,*ctx->clip_area))line(ctx,t.outer,t.inner,i%6==0?5:i%2==0?3:2,0x151719);}
    drawSectorMarks(e);
    if(self->drawnHeading<0)return;
    for(int i=0;i<LabelCount;++i){const auto& m=self->marks[i];if(!overlaps(m.area,*ctx->clip_area))continue;lv_draw_label_dsc_t d;lv_draw_label_dsc_init(&d);d.font=m.font;d.color=col(i==0?0x166DB6:0x181C22);lv_draw_label(ctx,&d,&m.area,m.text,nullptr);}
}
void CombinedWind::drawNeedle(lv_event_t* e){
    auto* self=static_cast<CombinedWind*>(lv_event_get_user_data(e));
    if(self->drawnWind<0||!overlaps(self->needleBounds,*lv_event_get_draw_ctx(e)->clip_area))return;
    lv_draw_rect_dsc_t d;lv_draw_rect_dsc_init(&d);d.bg_color=self->needleColor;d.bg_opa=LV_OPA_COVER;
    auto* ctx=lv_event_get_draw_ctx(e);
    lv_draw_polygon(ctx,&d,self->needlePoints,3);
    for(int i=0;i<3;++i)line(ctx,self->needlePoints[i],self->needlePoints[(i+1)%3],2,0x17191B);
}
void CombinedWind::drawPanel(lv_event_t* e){auto* ctx=lv_event_get_draw_ctx(e);const lv_point_t p[]={{112,397},{368,397},{412,479},{68,479}};polygon(ctx,p,4,0x172430);for(int i=0;i<4;++i)line(ctx,p[i],p[(i+1)%4],2,0x73818E);line(ctx,{240,407},{240,469},1,0x687987);}
void CombinedWind::drawIndex(lv_event_t* e){const lv_point_t p[]={{228,0},{252,0},{240,51}};polygon(lv_event_get_draw_ctx(e),p,3,0x1183CA);}

void CombinedWind::drawSectorMarks(lv_event_t* e){
    auto* ctx=lv_event_get_draw_ctx(e);
    // Wide, boat-fixed two-tone marks: white across the coloured outer
    // stripe, dark blue-grey in the pale number band. Moving letters are
    // drawn last so a relative angle mark cannot obscure bearing text.
    for(int a=45;a<360;a+=45){
        const auto p=polar(a,196),q=polar(a,217);
        lv_area_t bounds={lv_coord_t(std::min(p.x,q.x)-4),lv_coord_t(std::min(p.y,q.y)-4),
                          lv_coord_t(std::max(p.x,q.x)+4),lv_coord_t(std::max(p.y,q.y)+4)};
        if(overlaps(bounds,*ctx->clip_area)){
            line(ctx,p,q,6,0x305C78);
            line(ctx,polar(a,208),q,6,0xFFFFFF);
        }
    }
}
