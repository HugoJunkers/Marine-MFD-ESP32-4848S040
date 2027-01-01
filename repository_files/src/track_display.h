#pragma once
#include <lvgl.h>
#include "track_waypoint.h"

// Track-only rendering: use actual font metrics and the status box's content
// width. No animation or automatic wrap. All calls are on the GUI task.
void set_track_label(lv_obj_t* parent, lv_obj_t* label, const char* text,
                     const lv_font_t* large, const lv_font_t* small);
void update_track_labels(lv_obj_t* parent, lv_obj_t* status, lv_obj_t* name,
                         lv_obj_t* info, const TrackView& track);
