#pragma once
#include <lvgl.h>
#include "heading_display.h"
#include "wind_rose.h"
#include "aux_tiles.h"

// v0.6.7: high-contrast heading-up compass around a fixed relative-wind dial, no large
// rotating image. Coordinates intentionally match v0.6.3 (450 px diameter).
class CombinedWind {
public:
    static constexpr int CenterX=WindRose::CenterX, CenterY=WindRose::CenterY;
    static constexpr int OuterRadius=WindRose::OuterRadius, InnerRadius=129;
    // Six-pixel black rim and fourteen-pixel fixed coloured sectors.
    static constexpr int ColourRadius=219, ColourWidth=14;
    static constexpr int TickCount=72, LabelCount=12;
    static constexpr int TickOuter=220, TickMajorInner=208;
    using AuxField=AuxTiles::Field;
    static constexpr unsigned AuxCount=AuxTiles::Count;
    using AuxData=AuxTiles::Data;
    using TapGuard=AuxTiles::TapGuard;
    lv_obj_t* build(lv_event_cb_t modeCallback, TapGuard guard=nullptr);
    void setMode(bool trueWind);
    void setWindAngle(float degrees, bool valid, lv_color_t colour);
    void setSpeed(float knots, lv_color_t colour);
    void setAux(const AuxData& data) { aux.setData(data); }
    bool auxMenuOpen() const { return aux.menuOpen(); }
    void closeAuxMenu() { aux.closeMenu(); }
    AuxField auxSelection(unsigned side) const { return aux.selection(side); }
    lv_obj_t* auxTile(unsigned side) const { return aux.tile(side); }
    lv_obj_t* auxRow(AuxField f) const { return aux.row(f); }
    lv_obj_t* auxValue(unsigned side) const { return aux.value(side); }
    lv_obj_t* auxTitle(unsigned side) const { return aux.title(side); }
    lv_obj_t* auxMenuOverlay() const { return aux.overlay(); }
    // Returns true only if the moving scale has actually changed.
    bool setHeading(int degree, HeadingDisplay::Reference ref);
    int heading() const { return drawnHeading; }
    int windAngle() const { return drawnWind; }
    lv_point_t tickPoint(int index, bool outer) const;
    lv_area_t numberArea(int index) const;
private:
    struct Tick { lv_point_t outer, inner; lv_area_t bounds; };
    struct Mark { lv_area_t area; const char* text; const lv_font_t* font; WindRose::InkBounds ink; lv_coord_t width; };
    Tick ticks[TickCount]{};
    Mark marks[LabelCount]{};
    int drawnHeading=-2, drawnWind=-2, speedTenths=-2;
    bool trueMode=false;
    HeadingDisplay::Reference drawnRef=HeadingDisplay::Reference::Unknown;
    lv_color_t needleColor{};
    lv_point_t needlePoints[3]{};
    lv_area_t needleBounds{};
    lv_obj_t *screen=nullptr,*ring=nullptr,*needle=nullptr,*mode=nullptr,*modeText=nullptr,
        *speedTitle=nullptr,*speedInt=nullptr,*speedDec=nullptr,
        *angleTitle=nullptr,*angleText=nullptr,*headingTitle=nullptr,*headingText=nullptr;
    AuxTiles aux;
    static void drawSectorMarks(lv_event_t* e);
    void updateGeometry(int degrees);
    void invalidateRing();
    static void drawRing(lv_event_t* e);
    static void drawNeedle(lv_event_t* e);
    static void drawPanel(lv_event_t* e);
    static void drawIndex(lv_event_t* e);
};
