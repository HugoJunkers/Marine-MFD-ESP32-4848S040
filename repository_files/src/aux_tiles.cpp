#include "aux_tiles.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
LV_FONT_DECLARE(montserrat_18);
LV_FONT_DECLARE(montserrat_36);
LV_FONT_DECLARE(montserrat_48);
LV_FONT_DECLARE(montserrat_72);
LV_FONT_DECLARE(aux_numeric_72_condensed);
namespace {
using Field=AuxTiles::Field;
constexpr const char* fieldTitles[]={"SOG kn","STW kn","Depth m","HDG","AWS kn","AWA","TWS kn","TWA","Temp \xc2\xb0""C"};
constexpr const char* fieldChoices[]={"SOG   kn","STW   kn","Depth   m","HDG   \xc2\xb0 M/T","AWS   kn","AWA   \xc2\xb0 P/S","TWS   kn","TWA   \xc2\xb0 P/S","Temp   \xc2\xb0""C"};
static_assert(sizeof(fieldTitles)/sizeof(*fieldTitles)==AuxTiles::Count);
static_assert(sizeof(fieldChoices)/sizeof(*fieldChoices)==AuxTiles::Count);
lv_color_t col(uint32_t c){return lv_color_hex(c);}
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

}
void AuxTiles::buildTiles(lv_obj_t* parent,TapGuard guard,Theme theme){
    screen=parent;tapGuard=guard;palette=theme;
    const bool heading=theme==Theme::Heading;
    for(unsigned side=0;side<2;++side){
        rect(screen,side?300:0,0,180,100,12,heading?0x1A2A3A:0xFFFFFF,
             heading?0x0080FF:0xCCCCCC,2);
        // Same physical windows, more visual height. Position the baseline
        // at y65 and the title below, rather than centring the font line box.
        const int center=side?392:88;
        const auto align=side?LV_TEXT_ALIGN_RIGHT:LV_TEXT_ALIGN_LEFT;
        auxValues[side]=label(screen,"",&montserrat_48,heading?0x00FFCC:0x151515,center,37,156);
        lv_obj_set_y(auxValues[side],65+montserrat_48.base_line-montserrat_48.line_height);
        auxTitles[side]=label(screen,fieldTitles[static_cast<unsigned>(selected[side])],
                             &montserrat_18,heading?0x8888AA:0x151515,center,82,156);
        lv_obj_set_style_text_align(auxValues[side],align,0);
        lv_obj_set_style_text_align(auxTitles[side],align,0);
    }
    refresh();
}
namespace {
int fitBaseline(const lv_font_t* f,const char* s,unsigned side,AuxTiles::Theme theme){
    // Try the preferred baseline, then shift upward a few pixels if an
    // otherwise tall number would touch the sloping compass edge.
    // This especially helps right-aligned 3-digit degree readouts.
    const int w=width(f,s);
    if(w>156)return -1;
    for(int baseline=65;baseline>=57;--baseline){
        bool fit=true;
        int x=side?470-w:10; uint32_t i=0;
        while(s[i]){
            const uint32_t c=_lv_txt_encoded_next(s,&i);
            uint32_t j=i;const uint32_t next=_lv_txt_encoded_next(s,&j);
            lv_font_glyph_dsc_t g{};
            if(!lv_font_get_glyph_dsc(f,&g,c,next)){fit=false;break;}
            if(g.box_w&&g.box_h){
                const int x1=x+g.ofs_x,x2=x1+g.box_w-1;
                const int y2=baseline-g.ofs_y-1,y1=y2-g.box_h+1;
                if(x1<(side?304:4)||x2>(side?475:175)||y1<5||y2>69){fit=false;break;}
                // Keep the down-chevron unobstructed at the inner upper corner.
                if(y1<=14&&y2>=7&&x1<=(side?320:170)&&x2>=(side?309:159)){fit=false;break;}
                // At the inner bottom corner, the overlaid circle is closest.
                // Test the actual ink rectangle of each glyph at that corner.
                if(theme==AuxTiles::Theme::Wind){
                    const int dx=side?x1-240:240-x2,dy=265-y2;
                    if(dx*dx+dy*dy<227*227){fit=false;break;}
                }
            }
            x+=lv_font_get_glyph_width(f,c,next);
        }
        if(fit)return baseline;
    }
    return -1;
}
}
bool AuxTiles::fits(const lv_font_t* f,const char* s,unsigned side,Theme theme){
    return fitBaseline(f,s,side,theme)>=0;
}
void AuxTiles::buildOverlay(){
    // Targets above the dial; still allow a swipe when no menu is open.
    for(unsigned side=0;side<2;++side){
        tiles[side]=blank(screen,side?300:0,0,180,100);
        lv_obj_add_flag(tiles[side],LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(tiles[side],auxClick,LV_EVENT_CLICKED,this);
        auto* chevron=blank(screen,side?309:159,7,12,8);
        lv_obj_add_event_cb(chevron,drawChevron,LV_EVENT_DRAW_MAIN,this);
    }
    lv_obj_add_event_cb(screen,auxClick,LV_EVENT_SCREEN_UNLOADED,this);
    // Transparent modal backdrop prevents click-through to App/True or the
    // other field. Only a tap selects; a drag isn't interpreted as a choice.
    menuOverlay=blank(screen,0,0,480,480);
    lv_obj_add_flag(menuOverlay,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(menuOverlay,auxClick,LV_EVENT_CLICKED,this);
    menuPanel=rect(menuOverlay,0,100,206,40*Count,0,0x172430,0x172430,0);
    lv_obj_add_flag(menuPanel,LV_OBJ_FLAG_CLICKABLE);
    for(unsigned i=0;i<Count;++i){
        auto* row=rect(menuPanel,2,40*i+1,202,38,3,0x263645);
        menuRows[i]=row;
        lv_obj_add_flag(row,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(row,auxClick,LV_EVENT_CLICKED,this);
        label(row,fieldChoices[i],&lv_font_montserrat_24,0xFFFFFF,101,19,198);
    }
    lv_obj_add_flag(menuOverlay,LV_OBJ_FLAG_HIDDEN);
}
void AuxTiles::openMenu(unsigned side){
    menuSide=side;
    lv_obj_set_x(menuPanel,side?274:0);
    for(unsigned i=0;i<Count;++i){
        lv_obj_set_style_bg_color(menuRows[i],col(i==static_cast<unsigned>(selected[side])?0x125B99:0x263645),0);
    }
    lv_obj_clear_flag(menuOverlay,LV_OBJ_FLAG_HIDDEN);
}
void AuxTiles::closeMenu(){
    if(menuSide<0)return;
    menuSide=-1;
    lv_obj_add_flag(menuOverlay,LV_OBJ_FLAG_HIDDEN);
}
void AuxTiles::auxClick(lv_event_t* e){
    auto* self=static_cast<AuxTiles*>(lv_event_get_user_data(e));
    if(lv_event_get_code(e)==LV_EVENT_SCREEN_UNLOADED){self->closeMenu();return;}
    if(self->tapGuard&&!self->tapGuard())return;
    if(lv_scr_act()!=self->screen)return;
    auto* target=lv_event_get_target(e);
    if(self->menuSide>=0){
        if(target==self->menuOverlay){self->closeMenu();return;}
        for(unsigned i=0;i<Count;++i)if(target==self->menuRows[i]){
            self->selected[self->menuSide]=static_cast<Field>(i);
            self->closeMenu();self->refresh();return;
        }
    }else{
        for(unsigned side=0;side<2;++side)if(target==self->tiles[side]){self->openMenu(side);return;}
    }
}
void AuxTiles::setData(const Data& data){
    auxData=data;refresh();
}
void AuxTiles::refresh(){
    for(unsigned side=0;side<2;++side){
        const auto field=selected[side];const auto i=static_cast<unsigned>(field);
        float v=auxData.values[i];
        char b[20]="---",title[24];
        std::snprintf(title,sizeof(title),"%s",fieldTitles[i]);
        bool valid=std::isfinite(v);
        if(field==Field::HDG){
            valid=valid&&v>=0&&v<=360;
            HeadingDisplay::number(b,sizeof(b),valid?HeadingDisplay::rounded(v):-1,true);
            std::snprintf(title,sizeof(title),"HDG %c",valid?HeadingDisplay::suffix(auxData.headingRef):'-');
        }else if(field==Field::AWA||field==Field::TWA){
            valid=valid&&v>=(field==Field::TWA?-180.f:0.f)&&v<=360.f;
            if(valid){
                int a=HeadingDisplay::rounded(v);
                HeadingDisplay::number(b,sizeof(b),a>180?360-a:a,true);
                // Keep the 0..180 degrees large; put P/S next to the field name.
                if(a!=0&&a!=180)std::snprintf(title,sizeof(title),"%s %c",fieldTitles[i],a>180?'P':'S');
            }
        }else{
            valid=valid&&v>=(field==Field::Temp?-100.f:0.f)&&v<1000.f;
            if(valid)std::snprintf(b,sizeof(b),"%.1f",v);
        }
        // Try the existing 72px bold face first, then the static narrower
        // face at identical height. Use smaller faces only for extreme values.
        // Real glyph boxes, not the advance width alone, determine a safe fit.
        if(std::strcmp(lv_label_get_text(auxValues[side]),b)!=0){
            const lv_font_t* f=&montserrat_36;
            int baseline=65;
            for(auto* candidate:{&montserrat_72,&aux_numeric_72_condensed,&montserrat_48,&montserrat_36}){
                const int y=fitBaseline(candidate,b,side,palette);
                if(y>=0){f=candidate;baseline=y;break;}
            }
            font(auxValues[side],f);
            const int y=baseline+f->base_line-f->line_height;
            lv_obj_set_y(auxValues[side],y);
            text(auxValues[side],b);
        }
        text(auxTitles[side],title);
        color(auxValues[side],col(!valid?0x888C91:(auxData.warningMask&(1u<<i))?0x946800:
              (palette==Theme::Heading?0x00FFCC:0x151515)));
    }
}

void AuxTiles::drawChevron(lv_event_t* e){
    auto* self=static_cast<AuxTiles*>(lv_event_get_user_data(e));
    lv_area_t a;lv_obj_get_coords(lv_event_get_target(e),&a);
    const lv_point_t p[]={{a.x1,a.y1},{a.x2,a.y1},{lv_coord_t((a.x1+a.x2)/2),a.y2}};
    lv_draw_rect_dsc_t d;lv_draw_rect_dsc_init(&d);d.bg_color=col(self->palette==Theme::Heading?0x8888AA:0x626A70);d.bg_opa=LV_OPA_COVER;
    lv_draw_polygon(lv_event_get_draw_ctx(e),&d,p,3);
}
