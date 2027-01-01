#include "wind_rose.h"
#include <cassert>
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <cstring>

extern "C" uint32_t millis(void) { return 100; }
using namespace WindRose;
LV_FONT_DECLARE(montserrat_36);
static lv_color_t frame[480*480];
static lv_color_t pixels[480*40];
static void flush(lv_disp_drv_t* d,const lv_area_t* a,lv_color_t* color) {
    for(int y=a->y1;y<=a->y2;++y)
        for(int x=a->x1;x<=a->x2;++x,++color)
            if(x>=0&&x<480&&y>=0&&y<480) frame[y*480+x]=*color;
    lv_disp_flush_ready(d);
}
static void checkCenter(lv_obj_t* obj,int radius) {
    lv_area_t a; lv_obj_get_coords(obj,&a);
    assert(a.x1+radius==CenterX && a.y1+radius==CenterY);
    assert(lv_area_get_width(&a)==2*radius && lv_area_get_height(&a)==2*radius);
}
int main() {
    lv_init();
    static lv_disp_draw_buf_t draw;
    lv_disp_draw_buf_init(&draw,pixels,nullptr,480*40);
    static lv_disp_drv_t drv;
    lv_disp_drv_init(&drv);
    drv.hor_res=480; drv.ver_res=480; drv.draw_buf=&draw; drv.flush_cb=flush;
    auto* disp=lv_disp_drv_register(&drv);
    auto* scr=lv_scr_act();
    lv_obj_set_style_pad_all(scr,0,0);
    lv_obj_set_style_border_width(scr,0,0);
    auto scale=buildScale(scr);
    lv_obj_update_layout(scr);
    checkCenter(scale.background,OuterRadius);
    checkCenter(scale.inner,InnerRadius);
    checkCenter(scale.innerBorder,InnerRadius);
    checkCenter(scale.port,ColorRadius);
    checkCenter(scale.starboard,ColorRadius);
    assert(CenterX==240 && CenterY==265 && OuterRadius==225); // original scale, as requested
    assert(CenterY-OuterRadius>=0);
    assert(CenterX-OuterRadius>=0 && CenterX+OuterRadius<=480);
    // Verify actual label coordinates and actual glyph pixels before showing the needle.
    lv_obj_invalidate(scr); lv_refr_now(disp);
    const int degrees[LabelCount]={0,30,60,90,120,150,210,240,270,300,330};
    float minGap=100,maxGap=0, minPixelGap=100,maxPixelGap=0;
    for(int i=0;i<LabelCount;i++) {
        auto* lbl=scale.labels[i];
        const char* text=lv_label_get_text(lbl);
        auto p=labelPosition(degrees[i],&montserrat_36,text);
        lv_area_t a;lv_obj_get_coords(lbl,&a);
        assert(a.x1==p.topLeft.x && a.y1==p.topLeft.y);
        assert(p.ink.x1>=0&&p.ink.x2<480&&p.ink.y1>=0&&p.ink.y2<480);
        auto tick=onCircle(degrees[i],TickMajorInner);
        auto gap=distanceToInk(tick,p.ink);
        minGap=std::min(minGap,gap);maxGap=std::max(maxGap,gap);
        const float shapeGap=distanceToGlyphPixels(tick,&montserrat_36,text,p.topLeft);
        assert(std::fabs(shapeGap-LabelGap)<1.25f);
        // The actual digits, rather than empty bounding-box corners, must
        // remain outside the inner circle.
        const float innerGap=distanceToGlyphPixels({CenterX,CenterY},&montserrat_36,text,p.topLeft);
        assert(innerGap>=InnerRadius);
        // Pixel check: use opaque scale-text colour, excluding antialiased edge.
        float pixelGap=100;
        int n=0;
        for(int y=a.y1;y<=a.y2;++y) for(int x=a.x1;x<=a.x2;++x)
            if(x>=0&&x<480&&y>=0&&y<480&&frame[y*480+x].full==lv_color_hex(0x111111).full) {
                pixelGap=std::min(pixelGap,std::hypot(float(x-tick.x),float(y-tick.y)));
                ++n;
            }
        assert(n>0 && pixelGap>=5 && pixelGap<=9);
        minPixelGap=std::min(minPixelGap,pixelGap);maxPixelGap=std::max(maxPixelGap,pixelGap);
        if(i>0) {
            const int j=LabelCount-i;
            const auto other=labelPosition(degrees[j],&montserrat_36,lv_label_get_text(scale.labels[j]));
            const float dx=(p.ink.x1+p.ink.x2+other.ink.x1+other.ink.x2)/2-2*CenterX;
            const float dy=(p.ink.y1+p.ink.y2-other.ink.y1-other.ink.y2)/2;
            assert(std::fabs(dx)<=4.1f && std::fabs(dy)<=4.1f);
        }
        printf("%3d deg: bounds gap %.2f px; alpha>=50%% gap %.2f px; rendered pixel gap %.2f px; min centre radius %.2f px\n",degrees[i],gap,shapeGap,pixelGap,innerGap);
    }
    printf("Text bounds gap: %.2f .. %.2f px, actual dark pixels: %.2f .. %.2f px\n",
           minGap,maxGap,minPixelGap,maxPixelGap);
    // Verify pixel-level needle motion through all 360 angles, not only
    // positions at a few cardinals. The displayed arrow remains in the
    // ring and below the same top/bottom limits. No large dynamic canvas.
    static uint8_t canvasBuf[LV_CANVAS_BUF_SIZE_TRUE_COLOR_ALPHA(NeedleSize,NeedleSize)];
    auto* canvas=lv_canvas_create(scr);
    lv_canvas_set_buffer(canvas,canvasBuf,NeedleSize,NeedleSize,LV_IMG_CF_TRUE_COLOR_ALPHA);
    buildNeedle(canvas);
    float minTip=1000,maxTip=0;
    for(int d=0;d<360;++d) {
        placeNeedle(canvas,static_cast<float>(d));
        lv_obj_update_layout(canvas);
        lv_area_t a;lv_obj_get_coords(canvas,&a);
        assert(std::fabs(std::hypot(float(a.x1+NeedlePivot-CenterX),
                                   float(a.y1+NeedlePivot-CenterY))-NeedleRadius)<=0.72f);
        assert(lv_img_get_angle(canvas)==d*10);
        lv_refr_now(disp);
        const auto color=lv_color_hex(0xFF3300).full;
        float maxR=0;
        int tipX=0,tipY=0,n=0;
        for(int y=0;y<480;++y) for(int x=0;x<480;++x)
            if(frame[y*480+x].full==color) {
                float r=std::hypot(float(x-CenterX),float(y-CenterY));
                if(r>maxR){maxR=r;tipX=x;tipY=y;}
                assert(y<480);
                ++n;
            }
        assert(n>1000);
        const auto u=unitVector(d);
        const float angleError=std::atan2(float(tipX-CenterX)*(-u.y)+float(tipY-CenterY)*u.x,
                                         float(tipX-CenterX)*u.x+float(tipY-CenterY)*u.y)*180.f/3.14159265f;
        assert(std::fabs(angleError)<2.0f);
        assert(std::fabs(maxR-NeedleTipRadius)<4.0f);
        minTip=std::min(minTip,maxR);maxTip=std::max(maxTip,maxR);
    }
    printf("Rendered needle tip radius: %.2f .. %.2f px at 360 angles\n",minTip,maxTip);
    placeNeedle(canvas,-90);assert(lv_img_get_angle(canvas)==2700);
    placeNeedle(canvas,360);assert(lv_img_get_angle(canvas)==0);
    puts("PASS: common LVGL centre, symmetric labels, equal tick gap, full 360-degree needle sweep with real pixels");
}
