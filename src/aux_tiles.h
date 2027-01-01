#pragma once
#include <lvgl.h>
#include "heading_display.h"

// v0.6.7: shared, independently configured numeric fields for wind and HDG A.
// All objects are built once. No new framebuffer, timer, task or NVS writes.
class AuxTiles {
public:
    enum class Field : uint8_t { SOG, STW, Depth, HDG, AWS, AWA, TWS, TWA, Temp, Count };
    static constexpr unsigned Count=static_cast<unsigned>(Field::Count);
    struct Data {
        float values[Count]={NAN,NAN,NAN,NAN,NAN,NAN,NAN,NAN,NAN};
        HeadingDisplay::Reference headingRef=HeadingDisplay::Reference::Unknown;
        uint16_t warningMask=0;
    };
    enum class Theme { Wind, Heading };
    using TapGuard=bool (*)();
    // Tiles first, rose after, modal overlay last (so nothing can click through).
    void buildTiles(lv_obj_t* parent,TapGuard guard,Theme theme);
    void buildOverlay();
    void setData(const Data& data);
    bool menuOpen() const {return menuSide>=0;}
    void closeMenu();
    Field selection(unsigned side) const {return selected[side];}
    lv_obj_t* tile(unsigned side) const {return tiles[side];}
    lv_obj_t* row(Field f) const {return menuRows[static_cast<unsigned>(f)];}
    lv_obj_t* value(unsigned side) const {return auxValues[side];}
    lv_obj_t* title(unsigned side) const {return auxTitles[side];}
    lv_obj_t* overlay() const {return menuOverlay;}
    // Geometry-aware font fit: verify each actual glyph stays outside the rose.
    static bool fits(const lv_font_t* font,const char* text,unsigned side,Theme theme);
private:
    Theme palette=Theme::Wind;
    Field selected[2]={Field::SOG,Field::Depth};
    Data auxData{};
    int menuSide=-1;
    TapGuard tapGuard=nullptr;
    lv_obj_t *screen=nullptr,*tiles[2]{},*auxValues[2]{},*auxTitles[2]{},
        *menuOverlay=nullptr,*menuPanel=nullptr;
    lv_obj_t* menuRows[Count]{};
    void openMenu(unsigned side);
    void refresh();
    static void auxClick(lv_event_t* e);
    static void drawChevron(lv_event_t* e);
};
