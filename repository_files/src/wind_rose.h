#pragma once
#include <lvgl.h>

// v0.6.3: Single coordinate system for all wind-rose elements.
// Keep the original 450 px diameter and its 25 px downward offset.
// The two 150 degree labels may sit partly behind the bottom angle readout.
namespace WindRose {
constexpr int CenterX = 240;
constexpr int CenterY = 265;
constexpr int OuterRadius = 225;
constexpr int ColorRadius = 220;
constexpr int InnerRadius = 142;
constexpr int TickOuter = 223;
constexpr int TickMajorInner = 205; // slightly shorter major ticks leave room for the original bold font
constexpr int TickMinorInner = 211;
constexpr float LabelGap = 6.0f; // from the major tick endpoint to visible glyph bounds
constexpr int NeedleSize = 80;
constexpr int NeedlePivot = NeedleSize/2;
constexpr int NeedleTipY = 5;
constexpr int NeedleRadius = 173; // original radius; only the centre was incorrect
constexpr int NeedleTipRadius = NeedleRadius + NeedlePivot - NeedleTipY;
constexpr int LabelCount = 11;

struct Vec { float x, y; };
struct InkBounds { float x1,y1,x2,y2; };
struct LabelPosition {
    lv_point_t topLeft;
    InkBounds ink; // absolute (inclusive) ink bounding box, after pixel rounding
};
struct ScaleObjects {
    lv_obj_t* background;
    lv_obj_t* inner;
    lv_obj_t* innerBorder;
    lv_obj_t* port;
    lv_obj_t* starboard;
    lv_obj_t* ticks[36];
    lv_obj_t* labels[LabelCount];
};

// 0° at the top; clockwise positive, as in the actual wind direction.
Vec unitVector(float degrees);
lv_point_t onCircle(float degrees, float radius);
InkBounds glyphBounds(const lv_font_t* font, const char* text);
LabelPosition labelPosition(float degrees, const lv_font_t* font, const char* text);
float distanceToInk(lv_point_t point, const InkBounds& ink);
float distanceToGlyphPixels(lv_point_t point, const lv_font_t* font, const char* text, lv_point_t topLeft);
ScaleObjects buildScale(lv_obj_t* parent);
void buildNeedle(lv_obj_t* canvas);
void placeNeedle(lv_obj_t* canvas, float degrees);
}
