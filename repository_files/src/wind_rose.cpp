#include "wind_rose.h"
#include <cmath>
#include <algorithm>
LV_FONT_DECLARE(montserrat_36);

namespace WindRose {
namespace {
constexpr float Pi = 3.14159265358979323846f;
struct LabelSpec { int angle; const char* text; };
constexpr LabelSpec labels[LabelCount] = {
    {0,"0"}, {30,"30"}, {60,"60"}, {90,"90"}, {120,"120"}, {150,"150"},
    {210,"150"}, {240,"120"}, {270,"90"}, {300,"60"}, {330,"30"}
};

// Distance from the inner end of the tick to the closest point of a
// horizontal glyph bounding rectangle, when the label's centre is d
// pixels inward on that radial direction.
float gapAt(float d, Vec u, float halfW, float halfH) {
    const float x = std::max(0.0f, std::fabs(u.x)*d-halfW);
    const float y = std::max(0.0f, std::fabs(u.y)*d-halfH);
    return std::hypot(x,y);
}

lv_obj_t* disk(lv_obj_t* parent,int radius,lv_color_t color) {
    lv_obj_t* obj = lv_obj_create(parent);
    lv_obj_set_size(obj,2*radius,2*radius);
    lv_obj_set_pos(obj,CenterX-radius,CenterY-radius);
    lv_obj_set_style_pad_all(obj,0,0);
    lv_obj_set_style_bg_color(obj,color,0);
    lv_obj_set_style_bg_opa(obj,LV_OPA_COVER,0);
    lv_obj_set_style_border_width(obj,0,0);
    lv_obj_set_style_radius(obj,radius,0);
    lv_obj_clear_flag(obj,LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    return obj;
}

lv_obj_t* coloredArc(lv_obj_t* parent,lv_color_t color,uint16_t start,uint16_t end) {
    lv_obj_t* arc=lv_arc_create(parent);
    lv_obj_set_size(arc,2*ColorRadius,2*ColorRadius);
    lv_obj_set_pos(arc,CenterX-ColorRadius,CenterY-ColorRadius);
    lv_obj_set_style_pad_all(arc,0,LV_PART_MAIN); // LVGL arc center includes its padding
    lv_obj_remove_style(arc,nullptr,LV_PART_INDICATOR);
    lv_obj_remove_style(arc,nullptr,LV_PART_KNOB);
    lv_obj_set_style_arc_opa(arc,LV_OPA_TRANSP,LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(arc,LV_OPA_TRANSP,LV_PART_KNOB);
    lv_arc_set_bg_angles(arc,start,end);
    lv_obj_set_style_arc_color(arc,color,LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc,14,LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(arc,false,LV_PART_MAIN);
    lv_obj_clear_flag(arc,LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    return arc;
}
}

Vec unitVector(float degrees) {
    const float rad=degrees*Pi/180.f;
    return {std::sin(rad),-std::cos(rad)};
}

lv_point_t onCircle(float degrees, float radius) {
    const Vec u=unitVector(degrees);
    // Round both signs symmetrically; truncation shifts opposing ticks.
    return {lv_coord_t(CenterX+std::lround(radius*u.x)),
            lv_coord_t(CenterY+std::lround(radius*u.y))};
}

InkBounds glyphBounds(const lv_font_t* font,const char* text) {
    // Match LVGL 8.4's lv_draw_sw_letter and lv_draw_label: offset from
    // baseline and kerning-aware advances, not the label's nominal width.
    InkBounds b{1e6f,1e6f,-1e6f,-1e6f};
    float cursor=0;
    for (const char* p=text;*p;++p) {
        lv_font_glyph_dsc_t g{};
        const uint32_t c=static_cast<unsigned char>(*p);
        const uint32_t next=static_cast<unsigned char>(p[1]);
        if (lv_font_get_glyph_dsc(font,&g,c,next) && g.box_w && g.box_h) {
            const float x=cursor+g.ofs_x;
            const float y=font->line_height-font->base_line-g.box_h-g.ofs_y;
            b.x1=std::min(b.x1,x);
            b.y1=std::min(b.y1,y);
            b.x2=std::max(b.x2,x+g.box_w-1);
            b.y2=std::max(b.y2,y+g.box_h-1);
        }
        cursor+=lv_font_get_glyph_width(font,c,next);
    }
    if (b.x1>b.x2) return {0,0,0,0};
    return b;
}

float distanceToInk(lv_point_t point,const InkBounds& b) {
    const float dx=std::max(0.f,std::max(b.x1-point.x,point.x-b.x2));
    const float dy=std::max(0.f,std::max(b.y1-point.y,point.y-b.y2));
    return std::hypot(dx,dy);
}

float distanceToGlyphPixels(lv_point_t point,const lv_font_t* font,const char* text,lv_point_t topLeft) {
    // The existing Montserrat font is an ordinary packed 4-bit glyph map.
    // Use real ink at >=50% opacity (curved digits do not fill their boxes).
    // Only at screen construction, no allocation and no live draw overhead.
    float best=1e12f;
    int cursor=0;
    for(const char* p=text;*p;++p) {
        lv_font_glyph_dsc_t g{};
        const uint32_t c=static_cast<unsigned char>(*p), next=static_cast<unsigned char>(p[1]);
        if(lv_font_get_glyph_dsc(font,&g,c,next) && g.box_w && g.box_h &&
           (g.bpp==1 || g.bpp==2 || g.bpp==4 || g.bpp==8)) {
            const uint8_t* bitmap=lv_font_get_glyph_bitmap(g.resolved_font?g.resolved_font:font,c);
            const int x0=topLeft.x+cursor+g.ofs_x;
            const int y0=topLeft.y+font->line_height-font->base_line-g.box_h-g.ofs_y;
            const unsigned mask=(1u<<g.bpp)-1u;
            if(bitmap) for(unsigned y=0;y<g.box_h;++y) for(unsigned x=0;x<g.box_w;++x) {
                unsigned bit=(y*g.box_w+x)*g.bpp;
                unsigned alpha=(bitmap[bit>>3]>>(8-g.bpp-(bit&7)))&mask;
                if(alpha<(mask+1)/2) continue;
                float dx=float(x0+int(x)-point.x),dy=float(y0+int(y)-point.y);
                best=std::min(best,dx*dx+dy*dy);
            }
        }
        cursor+=lv_font_get_glyph_width(font,c,next);
    }
    if(best<1e12f) return std::sqrt(best);
    auto b=glyphBounds(font,text);
    b.x1+=topLeft.x; b.x2+=topLeft.x;
    b.y1+=topLeft.y; b.y2+=topLeft.y;
    return distanceToInk(point,b);
}

LabelPosition labelPosition(float degrees,const lv_font_t* font,const char* text) {
    const InkBounds b=glyphBounds(font,text);
    const Vec u=unitVector(degrees);
    const float halfW=(b.x2-b.x1)/2;
    const float halfH=(b.y2-b.y1)/2;
    // First solve the nearest rectangle-to-tick gap.
    float lo=0, hi=100;
    for(int i=0;i<16;++i) {
        const float mid=(lo+hi)*0.5f;
        if(gapAt(mid,u,halfW,halfH)<LabelGap) lo=mid; else hi=mid;
    }
    const float initial=TickMajorInner-(lo+hi)*0.5f;
    const auto tick=onCircle(degrees,TickMajorInner);
    LabelPosition best{};
    float bestScore=1e6f;
    // Then refine radially against the actual rasterized ink, accounting
    // for the different digit silhouettes. Same target gap on both sides.
    for(int step=-4;step<=20;++step) {
        const float r=initial+step*.5f;
        const int x=std::lround(CenterX+r*u.x-(b.x1+b.x2)*.5f);
        const int y=std::lround(CenterY+r*u.y-(b.y1+b.y2)*.5f);
        const lv_point_t pos{lv_coord_t(x),lv_coord_t(y)};
        const float gap=distanceToGlyphPixels(tick,font,text,pos);
        const float score=std::fabs(gap-LabelGap)+(gap<LabelGap?0.10f:0.f);
        if(score<bestScore) {
            bestScore=score;
            best={pos,{x+b.x1,y+b.y1,x+b.x2,y+b.y2}};
        }
    }
    return best;
}

ScaleObjects buildScale(lv_obj_t* parent) {
    ScaleObjects obj{};
    obj.background=disk(parent,OuterRadius,lv_color_hex(0xE0E0E0));
    obj.inner=disk(parent,InnerRadius,lv_color_hex(0xFFFFFF));
    obj.innerBorder=disk(parent,InnerRadius,lv_color_hex(0xFFFFFF));
    lv_obj_set_style_bg_opa(obj.innerBorder,LV_OPA_TRANSP,0);
    lv_obj_set_style_border_color(obj.innerBorder,lv_color_hex(0x606068),0);
    lv_obj_set_style_border_width(obj.innerBorder,5,0);
    obj.port=coloredArc(parent,lv_color_hex(0xDD3333),90,270);
    obj.starboard=coloredArc(parent,lv_color_hex(0x33AA33),270,90);
    // lv_line keeps the point array, so it must live as long as the screen.
    // The wind screen is constructed once during setup.
    static lv_point_t points[36][2];
    for (int i=0;i<36;++i) {
        const int angle=i*10;
        const bool major=angle%30==0;
        points[i][0]=onCircle(angle,TickOuter);
        points[i][1]=onCircle(angle,major?TickMajorInner:TickMinorInner);
        auto* line=lv_line_create(parent);
        obj.ticks[i]=line;
        lv_obj_set_pos(line,0,0);
        lv_line_set_points(line,points[i],2);
        lv_obj_set_style_line_color(line,lv_color_hex(major?0x222222:0x555555),0);
        lv_obj_set_style_line_width(line,major?4:2,0);
        lv_obj_clear_flag(line,LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    }
    for (int i=0;i<LabelCount;++i) {
        auto* lbl=lv_label_create(parent);
        obj.labels[i]=lbl;
        const lv_font_t* font=&montserrat_36;
        lv_label_set_text(lbl,labels[i].text);
        lv_obj_set_style_text_font(lbl,font,0);
        lv_obj_set_style_text_color(lbl,lv_color_hex(0x111111),0);
        lv_obj_set_style_text_letter_space(lbl,0,0);
        lv_obj_set_style_text_line_space(lbl,0,0);
        lv_obj_set_style_text_align(lbl,LV_TEXT_ALIGN_LEFT,0);
        lv_obj_set_style_pad_all(lbl,0,0);
        lv_obj_set_style_border_width(lbl,0,0);
        const auto p=labelPosition(labels[i].angle,font,labels[i].text);
        lv_obj_set_pos(lbl,p.topLeft.x,p.topLeft.y);
        lv_obj_clear_flag(lbl,LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    }
    return obj;
}

void buildNeedle(lv_obj_t* canvas) {
    if (!canvas) return;
    lv_canvas_fill_bg(canvas,lv_color_hex(0x000000),LV_OPA_TRANSP);
    const lv_point_t points[3]={
        {NeedlePivot,NeedleTipY},
        {8,NeedleSize-5},
        {NeedleSize-8,NeedleSize-5}
    };
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color=lv_color_hex(0xFF3300);
    d.bg_opa=LV_OPA_COVER;
    lv_canvas_draw_polygon(canvas,points,3,&d);
    lv_obj_set_style_pad_all(canvas,0,0);
    lv_img_set_pivot(canvas,NeedlePivot,NeedlePivot);
    lv_obj_clear_flag(canvas,LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
}

void placeNeedle(lv_obj_t* canvas,float degrees) {
    if (!canvas || !std::isfinite(degrees)) return;
    // Use the exact same quantized angle for position and LVGL rotation.
    // Keep the 80x80 sprite/local pivot rather than rotate a full-screen
    // canvas, so the existing small invalidation/rendering load remains.
    float normalized=std::fmod(degrees,360.f);
    if (normalized<0) normalized+=360.f;
    const int16_t angle=std::lround(normalized*10.f)%3600;
    const lv_point_t p=onCircle(angle/10.f,NeedleRadius);
    lv_obj_set_pos(canvas,p.x-NeedlePivot,p.y-NeedlePivot);
    lv_img_set_angle(canvas,angle);
}
}
