#include "track_display.h"
#include <cstdio>
#include <cstring>
LV_FONT_DECLARE(montserrat_48);
LV_FONT_DECLARE(montserrat_36);
LV_FONT_DECLARE(montserrat_18);

// Both fonts support ASCII; fit by actual glyph widths, not byte count.
// Only shorten as a last resort. No marquee/animation/wrapping or text rewrite
// for unchanged strings, so Track does not undo the RGB stability changes.
void set_track_label(lv_obj_t* parent, lv_obj_t* label, const char* text,
                            const lv_font_t* large, const lv_font_t* small) {
    char fitted[64];
    snprintf(fitted,sizeof(fitted),"%s",text);
    const lv_coord_t content=lv_obj_get_content_width(parent);
    const lv_coord_t width=content>0 && content<410 ? content : 410;
    if (lv_obj_get_style_width(label,0)!=width) lv_obj_set_width(label,width);
    auto fits=[&](const char* str,const lv_font_t* font) {
        return lv_txt_get_width(str,strlen(str),font,0,LV_TEXT_FLAG_NONE)<=width;
    };
    const lv_font_t* font=fits(fitted,large) ? large : small;
    if (!fits(fitted,font)) {
        size_t n=strlen(fitted);
        if (n>sizeof(fitted)-4) n=sizeof(fitted)-4;
        do {
            memcpy(fitted+n,"...",4);
            if (fits(fitted,font)) break;
        } while (n--);
    }
    if (lv_obj_get_style_text_font(label,0)!=font)
        lv_obj_set_style_text_font(label,font,0);
    if (strcmp(lv_label_get_text(label),fitted)!=0) lv_label_set_text(label,fitted);
}

void update_track_labels(lv_obj_t* parent, lv_obj_t* status, lv_obj_t* name,
                         lv_obj_t* info, const TrackView& track) {
    // All three labels fit the status box. Use its content area rather than
    // assuming the theme has zero padding. Existing non-Track layout remains.
    if (lv_obj_get_style_y(status,0)!=0) lv_obj_align(status,LV_ALIGN_TOP_MID,0,0);
    if (lv_obj_get_style_y(name,0)!=78) lv_obj_align(name,LV_ALIGN_TOP_MID,0,78);
    if (lv_obj_get_style_y(info,0)!=130) lv_obj_align(info,LV_ALIGN_TOP_MID,0,130);
    const char* title=track.name;
    char details[48];
    if (track.state==TrackState::SourceConflict) {
        title="NAV CONFLICT";
        snprintf(details,sizeof(details),"Multiple sources");
    } else if (track.state==TrackState::NoTarget) {
        title="NO TARGET";
        snprintf(details,sizeof(details),"Waiting for NAV");
    } else if (track.state==TrackState::NameConflict) {
        snprintf(details,sizeof(details),"Name conflict");
    } else if (track.dtw>=0 && track.ttg>=0) {
        int h=(int)(track.ttg/60);
        int m=(int)track.ttg%60;
        if (h>0) snprintf(details,sizeof(details),"%.1f NM  %dh%02dm",track.dtw,h,m);
        else     snprintf(details,sizeof(details),"%.2f NM  %d min",track.dtw,m);
    } else if (track.dtw>=0) {
        snprintf(details,sizeof(details),"%.2f NM",track.dtw);
    } else {
        snprintf(details,sizeof(details),"%s",track.state==TrackState::IdOnly ? "Name missing" : "---");
    }
    set_track_label(parent,name,title,&montserrat_48,&montserrat_36);
    // Very large theme padding: preserve the entire information line.
    const lv_coord_t h=lv_obj_get_content_height(parent);
    const lv_font_t* infoFont=h>0 && 130+montserrat_36.line_height>h ?
        &montserrat_18 : &montserrat_36;
    set_track_label(parent,info,details,infoFont,&montserrat_18);
}
