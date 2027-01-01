#include "track_display.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>

extern "C" uint32_t millis(void) { return 100; }
LV_FONT_DECLARE(montserrat_72);
LV_FONT_DECLARE(montserrat_48);
LV_FONT_DECLARE(montserrat_36);
LV_FONT_DECLARE(montserrat_18);
static void flush(lv_disp_drv_t* d,const lv_area_t*,lv_color_t*) { lv_disp_flush_ready(d); }
static void check(lv_obj_t* label,const lv_area_t& box) {
    lv_area_t a; lv_obj_get_coords(label,&a);
    const char* text=lv_label_get_text(label);
    const auto* font=lv_obj_get_style_text_font(label,0);
    assert(a.x1>=box.x1 && a.x2<=box.x2 && a.y1>=box.y1 && a.y2<=box.y2);
    assert(lv_txt_get_width(text,strlen(text),font,0,LV_TEXT_FLAG_NONE)<=lv_obj_get_content_width(label));
    assert(lv_obj_get_height(label)>=font->line_height);
    assert(lv_obj_get_height(label)==font->line_height); // no wrapping
}
int main() {
    lv_init();
    static lv_color_t pixels[480*20];
    static lv_disp_draw_buf_t draw;
    lv_disp_draw_buf_init(&draw,pixels,nullptr,480*20);
    static lv_disp_drv_t drv;
    lv_disp_drv_init(&drv);
    drv.hor_res=480; drv.ver_res=480; drv.draw_buf=&draw; drv.flush_cb=flush;
    lv_disp_drv_register(&drv);
    lv_obj_t* parent=lv_obj_create(lv_scr_act());
    lv_obj_set_size(parent,460,215);
    lv_obj_set_pos(parent,10,66);
    lv_obj_set_style_border_width(parent,3,0);
    lv_obj_clear_flag(parent,LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t* status=lv_label_create(parent);
    lv_label_set_text(status,"TRCK");
    lv_obj_set_style_text_font(status,&montserrat_72,0);
    lv_obj_align(status,LV_ALIGN_TOP_MID,0,10);
    lv_obj_t* name=lv_label_create(parent);
    lv_obj_t* info=lv_label_create(parent);
    for (auto* l:{name,info}) {
        lv_obj_set_width(l,410);
        lv_label_set_long_mode(l,LV_LABEL_LONG_CLIP);
        lv_obj_set_style_text_letter_space(l,0,0);
        lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);
    }
    lv_obj_align(name,LV_ALIGN_TOP_MID,0,85);
    lv_obj_align(info,LV_ALIGN_TOP_MID,0,145);
    lv_obj_update_layout(parent);
    lv_area_t box; lv_obj_get_content_coords(parent,&box);
    printf("Status box content: %d x %d\n",lv_obj_get_content_width(parent),lv_obj_get_content_height(parent));
    TrackView t;
    t.state=TrackState::Named; t.dtw=2.35; t.ttg=47;
    const char* names[]={"TARIFA","123456789012345678901234567890","WWWWWWWWWWWWWWWWWWWWWWWWWWWWWW",
        "Muelle de la Marina", "WP_12345678901234567890123456789012345678901234567890"};
    for (const char* n:names) {
        snprintf(t.name,sizeof(t.name),"%s",n);
        update_track_labels(parent,status,name,info,t);
        lv_obj_update_layout(parent);
        check(status,box); check(name,box); check(info,box);
        lv_area_t a,b,c; lv_obj_get_coords(status,&a); lv_obj_get_coords(name,&b); lv_obj_get_coords(info,&c);
        assert(a.y2<b.y1 && b.y2<c.y1);
        printf("Fit: %-55s -> %s (%d px font line)\n",n,lv_label_get_text(name),lv_obj_get_style_text_font(name,0)->line_height);
    }
    for (auto state:{TrackState::NoTarget,TrackState::IdOnly,TrackState::SourceConflict,TrackState::NameConflict}) {
        t.state=state;
        snprintf(t.name,sizeof(t.name),"WP 4294967292");
        t.dtw=23190; t.ttg=999*60+59;
        update_track_labels(parent,status,name,info,t);
        lv_obj_update_layout(parent);
        check(status,box); check(name,box); check(info,box);
    }
    puts("PASS: actual LVGL 8.4 layout and font metrics (480x480), no clipping, wrapping or overlap");
}
