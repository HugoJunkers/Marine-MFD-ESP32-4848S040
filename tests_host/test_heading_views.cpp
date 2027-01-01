// Integration test: compile the actual main.cpp and use the real bundled
// NMEA parser / LVGL fonts. Host stubs never send a CAN frame or touch hardware.
#include "../src/main.cpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <thread>
#include <chrono>
uint32_t fake_ms=1000;
Arduino_4848_Display* gfx=nullptr;
esp_err_t twai_driver_install(const twai_general_config_t*,const twai_timing_config_t*,const twai_filter_config_t*){return ESP_OK;}
esp_err_t twai_driver_uninstall(){return ESP_OK;}
esp_err_t twai_start(){return ESP_OK;}
esp_err_t twai_stop(){return ESP_OK;}
esp_err_t twai_initiate_recovery(){return ESP_FAIL;}
esp_err_t twai_get_status_info(twai_status_info_t*){return ESP_FAIL;}
esp_err_t twai_read_alerts(uint32_t*,uint32_t){return ESP_FAIL;}
esp_err_t twai_transmit(const twai_message_t*,unsigned){assert(false);return ESP_FAIL;}
esp_err_t twai_receive(twai_message_t*,unsigned){return ESP_FAIL;}
static lv_color_t frame[480*480], pixels[480*40];
static void flush(lv_disp_drv_t* d,const lv_area_t* a,lv_color_t* color){for(int y=a->y1;y<=a->y2;++y)for(int x=a->x1;x<=a->x2;++x,++color)if(x>=0&&x<480&&y>=0&&y<480)frame[y*480+x]=*color;lv_disp_flush_ready(d);}
static void save(const char* root,const char* name){if(!root)return;char p[256];snprintf(p,sizeof(p),"%s/%s.ppm",root,name);FILE* f=fopen(p,"wb");assert(f);fprintf(f,"P6\n480 480\n255\n");for(auto c:frame){auto v=lv_color_to32(c);unsigned char rgb[]={static_cast<unsigned char>(v>>16),static_cast<unsigned char>(v>>8),static_cast<unsigned char>(v)};fwrite(rgb,1,3,f);}fclose(f);}
static void copySample(){publish_snapshot();refresh_gui_snapshot();assert(s_heading==n_heading&&s_heading_ref==n_heading_ref&&s_heading_source==n_heading_source&&s_ts_hdg==n_ts_hdg&&s_can_online);}
static void checkText(lv_obj_t* label,const char* txt){
    assert(label&&strcmp(lv_label_get_text(label),txt)==0);lv_obj_update_layout(label);
    lv_area_t a;lv_obj_get_coords(label,&a);
    assert(a.x1>=0&&a.x2<480&&a.y1>=0&&a.y2<480);
    assert(lv_obj_get_height(label)==lv_obj_get_style_text_font(label,0)->line_height);
}
static void checkRightWindInk(const char* txt){
    // v0.6.7 deliberately aligns actual glyph ink, not the invisible line
    // box: it can start just above y=0. Verify the actual rendered glyph
    // bounds using the production font metrics/selected baseline instead.
    auto* label=wind_view.auxValue(1);assert(strcmp(lv_label_get_text(label),txt)==0);
    lv_obj_update_layout(label);lv_area_t a;lv_obj_get_coords(label,&a);
    const auto* f=lv_obj_get_style_text_font(label,0);lv_point_t size;
    lv_txt_get_size(&size,txt,f,0,0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);
    int x=a.x2-size.x+1,baseline=a.y1+f->line_height-f->base_line;
    uint32_t i=0;
    while(txt[i]){
        const uint32_t c=_lv_txt_encoded_next(txt,&i);uint32_t j=i;
        const uint32_t next=_lv_txt_encoded_next(txt,&j);lv_font_glyph_dsc_t g{};
        assert(lv_font_get_glyph_dsc(f,&g,c,next));
        if(g.box_w&&g.box_h){
            int x1=x+g.ofs_x,x2=x1+g.box_w-1;
            int y2=baseline-g.ofs_y-1,y1=y2-g.box_h+1;
            assert(x1>=304&&x2<=475&&y1>=5&&y2<=69);
            const int dx=x1-240,dy=265-y2;assert(dx*dx+dy*dy>=227*227);
        }
        x+=lv_font_get_glyph_width(f,c,next);
    }
}

int main(int argc,char** argv){
    const char* dir=argc>1?argv[1]:nullptr;
    nmea_snapshot_queue=xQueueCreate(1,sizeof(NmeaSnapshot));
    NMEA2000.SetMode(tNMEA2000::N2km_ListenOnly,22);
    for(int i=0;i<100&&!NMEA2000.online();++i){++fake_ms;NMEA2000.Open();std::this_thread::sleep_for(std::chrono::milliseconds(2));}
    assert(NMEA2000.online());
    lv_init();static lv_disp_draw_buf_t draw;lv_disp_draw_buf_init(&draw,pixels,nullptr,480*40);
    static lv_disp_drv_t drv;lv_disp_drv_init(&drv);drv.hor_res=480;drv.ver_res=480;drv.draw_buf=&draw;drv.flush_cb=flush;
    auto* disp=lv_disp_drv_register(&drv);
    screens[4]=build_wind_screen();screens[5]=build_heading_analog_screen();screens[6]=build_instrument_screen(6,"HEADING","\xc2\xb0 -","---");screens[9]=build_pilot_screen();screens[10]=build_multi_screen();
    tN2kMsg msg;SetN2kMagneticHeading(msg,1,78*DEG_TO_RAD,N2kDoubleNA,4*DEG_TO_RAD);msg.Source=204;OnN2kMessage(msg);
    assert(n_heading_ref==HeadingDisplay::Reference::Magnetic&&n_heading_source==204&&std::abs(n_heading-78)<.01f);copySample();
    // Actual NMEA PGN parsers and coherent wind snapshots. Ground-reference
    // packets and SOG cannot masquerade as water-referenced true wind.
    auto knots=[](double k){return k*1852.0/3600.0;};
    auto windMsg=[&](tN2kWindReference r,double k,double a,uint8_t src){
        SetN2kWindSpeed(msg,1,k==N2kDoubleNA?k:knots(k),a==N2kDoubleNA?a:a*DEG_TO_RAD,r);
        msg.Source=src;OnN2kMessage(msg);copySample();
    };
    auto stwMsg=[&](double k){SetN2kBoatSpeed(msg,1,k==N2kDoubleNA?k:knots(k));msg.Source=42;OnN2kMessage(msg);copySample();};
    SetN2kCOGSOGRapid(msg,1,N2khr_true,95*DEG_TO_RAD,knots(5.6));msg.Source=43;OnN2kMessage(msg);copySample();
    windMsg(N2kWind_Apparent,12.3,32,41);
    assert(s_wind_spd>12.29f&&s_wind_spd<12.32f&&s_tws<0);
    windMsg(N2kWind_True_boat,25,220,43);assert(s_tws<0);
    windMsg(N2kWind_True_North,25,200,43);assert(s_tws<0);
    windMsg(N2kWind_Magnetic,25,200,43);assert(s_tws<0);
    stwMsg(0);assert(std::abs(s_tws-s_wind_spd)<.001f&&std::abs(s_twa-s_wind_ang)<.001f);
    const auto appStamp=s_ts_wind;++fake_ms;stwMsg(5.2);
    assert(s_ts_twind==appStamp&&s_ts_wind==appStamp&&s_tws>8.3f&&s_tws<8.4f&&s_twa>51&&s_twa<52);
    ++fake_ms;windMsg(N2kWind_True_water,17.6,298,44);
    assert(s_true_wind_origin==WindData::Origin::BusWater&&s_ts_twind==fake_ms&&s_ts_wind==appStamp);
    assert(std::abs(s_tws-17.6)<.02f&&std::abs(s_twa+62)<.02f);
    windMsg(N2kWind_True_water,N2kDoubleNA,N2kDoubleNA,44);
    assert(s_true_wind_origin==WindData::Origin::Calculated);
    windMsg(N2kWind_Apparent,12.3,N2kDoubleNA,41);
    assert(s_wind_spd>12.29f&&s_wind_ang<0&&s_tws<0);
    windMsg(N2kWind_Apparent,12.3,32,41);
    n_autopilot_mode=s_autopilot_mode=0x0040;n_pilot_ms=fake_ms;s_sog=5.6;s_ts_sog=fake_ms;s_depth=12.4;s_ts_depth=fake_ms;
    puts("PASS: actual PGN 130306/128259/129026, references, direct true data, zero STW and separate snapshot ages; no silent SOG fallback");
    lv_scr_load(screens[4]);wind_heading_anim_cb(nullptr);wind_needle_anim_cb(nullptr);update_displays();lv_refr_now(disp);assert(wind_view.heading()==78);save(dir,"wind");
    // Actual LVGL pointer input using the unmodified GT911 coordinate
    // transform and the production touch-read callback. Test hit-testing
    // through transparent overlay, drag suppression and modal capture.
    using Field=CombinedWind::AuxField;
    static lv_indev_drv_t pointerDriver;lv_indev_drv_init(&pointerDriver);
    pointerDriver.type=LV_INDEV_TYPE_POINTER;pointerDriver.read_cb=lvgl_touch_read;
    auto* pointer=lv_indev_drv_register(&pointerDriver);
    assert(pointer);
    auto point=[&](int x,int y,bool pressed){
        touch.points[0].x=480-x;touch.points[0].y=480-y;touch.isTouched=pressed;
        fake_ms+=25;lv_indev_read_timer_cb(pointerDriver.read_timer);
    };
    auto tap=[&](int x,int y){point(x,y,true);point(x,y,false);lv_refr_now(disp);};
    swipe_nav_pending=-1;
    // Horizontal swipe starting on closed data tile: still navigates.
    point(30,40,true);point(150,40,true);point(150,40,false);
    assert(swipe_nav_pending==-3&&!wind_view.auxMenuOpen());swipe_nav_pending=-1;
    tap(40,40);assert(wind_view.auxMenuOpen());
    // Start on a row and swipe down: no selection and no pilot navigation.
    point(80,125,true);point(80,255,true);point(80,255,false);
    assert(swipe_nav_pending==-1&&wind_view.auxMenuOpen()&&wind_view.auxSelection(0)==Field::SOG);
    tap(80,240);assert(!wind_view.auxMenuOpen()&&wind_view.auxSelection(0)==Field::HDG);
    update_displays();
    checkText(wind_view.auxValue(0),"078\xc2\xb0");checkText(wind_view.auxTitle(0),"HDG M");
    tap(440,40);assert(wind_view.auxMenuOpen());
    // Tap App/True through the modal backdrop: closes list, no mode switch.
    const auto previousMode=wind_mode;tap(240,354);
    assert(!wind_view.auxMenuOpen()&&wind_mode==previousMode);
    tap(440,40);assert(wind_view.auxMenuOpen());
    tap(400,400);assert(!wind_view.auxMenuOpen()&&wind_view.auxSelection(1)==Field::TWA);
    tap(440,40);assert(wind_view.auxMenuOpen());
    lv_scr_load(screens[5]);assert(!wind_view.auxMenuOpen());heading_anim_cb(nullptr);update_displays();lv_refr_now(disp);checkText(hdg_analog_ref_lbl,"HDG M");checkText(hdg_analog_val_lbl,"078\xc2\xb0");save(dir,"analog");
    // Exact same selector on analog heading, with its own preferences and
    // original palette. Exercise real touch input for both fields.
    checkText(heading_aux.value(0),"5.6");checkText(heading_aux.value(1),"12.4");
    assert(lv_obj_get_style_text_color(heading_aux.value(0),0).full==lv_color_hex(0x00FFCC).full);
    assert(lv_obj_get_style_text_font(heading_aux.value(0),0)->line_height==76);
    assert(lv_obj_get_style_text_font(heading_aux.value(1),0)->line_height==76);
    assert(lv_obj_get_style_text_font(hdg_analog_val_lbl,0)->line_height==127);
    point(30,40,true);point(150,40,true);point(150,40,false);
    assert(swipe_nav_pending==-3&&!heading_aux.menuOpen());swipe_nav_pending=-1;
    tap(40,40);assert(heading_aux.menuOpen());save(dir,"analog-menu");
    point(80,125,true);point(80,255,true);point(80,255,false);
    assert(swipe_nav_pending==-1&&heading_aux.menuOpen()&&heading_aux.selection(0)==Field::SOG);
    tap(80,240);assert(!heading_aux.menuOpen()&&heading_aux.selection(0)==Field::HDG);
    checkText(heading_aux.value(0),"078\xc2\xb0");checkText(heading_aux.title(0),"HDG M");
    s_water_temp=21.5f;s_ts_wtemp=fake_ms;update_displays();
    tap(440,40);assert(heading_aux.menuOpen());tap(400,440);
    assert(!heading_aux.menuOpen()&&heading_aux.selection(1)==Field::Temp);
    checkText(heading_aux.value(1),"21.5");checkText(heading_aux.title(1),"Temp \xc2\xb0""C");
    save(dir,"analog-config");
    tap(440,40);assert(heading_aux.menuOpen());tap(240,150);assert(!heading_aux.menuOpen());
    assert(wind_view.auxSelection(1)==Field::TWA&&heading_aux.selection(1)==Field::Temp);
    tap(440,40);assert(heading_aux.menuOpen());
    lv_scr_load(screens[6]);update_displays();lv_refr_now(disp);checkText(lbl_main[6],"078");checkText(hdg_digital_unit_lbl,"\xc2\xb0 M");assert(!heading_aux.menuOpen());save(dir,"digital");
    lv_scr_load(screens[9]);update_displays();lv_refr_now(disp);checkText(pilot_hdg_lbl,"078");checkText(pilot_hdg_ref_lbl,"HDG M");assert(!lv_obj_has_flag(pilot_hdg_ref_lbl,LV_OBJ_FLAG_HIDDEN));save(dir,"pilot");
    lv_scr_load(screens[10]);update_displays();lv_refr_now(disp);checkText(multi_lbl[1],"078");checkText(multi_hdg_unit_lbl,"\xc2\xb0 M");checkText(multi_awa_unit_lbl,"\xc2\xb0 S");save(dir,"multi");
    // Same numeric value, different true/magnetic reference: every page must update.
    SetN2kTrueHeading(msg,2,78*DEG_TO_RAD);msg.Source=204;OnN2kMessage(msg);copySample();assert(s_heading_ref==HeadingDisplay::Reference::True);
    update_displays();checkText(multi_hdg_unit_lbl,"\xc2\xb0 T");
    lv_scr_load(screens[4]);update_displays();checkText(wind_view.auxTitle(0),"HDG T");
    lv_scr_load(screens[6]);update_displays();checkText(hdg_digital_unit_lbl,"\xc2\xb0 T");
    lv_scr_load(screens[5]);heading_anim_cb(nullptr);update_displays();checkText(hdg_analog_ref_lbl,"HDG T");checkText(heading_aux.title(0),"HDG T");assert(heading_aux.selection(1)==Field::Temp);
    lv_scr_load(screens[9]);update_displays();checkText(pilot_hdg_ref_lbl,"HDG T");
    s_autopilot_mode=0x0100;update_displays();assert(lv_obj_has_flag(pilot_hdg_ref_lbl,LV_OBJ_FLAG_HIDDEN));
    s_autopilot_mode=0x0180;update_displays();assert(lv_obj_has_flag(pilot_hdg_ref_lbl,LV_OBJ_FLAG_HIDDEN));
    SetN2kPGN127250(msg,3,200*DEG_TO_RAD,N2kDoubleNA,N2kDoubleNA,N2khr_Unavailable);msg.Source=205;OnN2kMessage(msg);copySample();assert(s_heading_ref==HeadingDisplay::Reference::Unknown);
    lv_scr_load(screens[6]);update_displays();checkText(hdg_digital_unit_lbl,"\xc2\xb0 ?");
    SetN2kTrueHeading(msg,4,N2kDoubleNA);msg.Source=205;OnN2kMessage(msg);copySample();assert(s_ts_hdg==0);update_displays();checkText(lbl_main[6],"---");checkText(hdg_digital_unit_lbl,"\xc2\xb0 -");
    lv_scr_load(screens[4]);wind_heading_anim_cb(nullptr);update_displays();assert(wind_view.heading()==-1);checkText(wind_view.auxValue(0),"---");checkText(wind_view.auxTitle(0),"HDG -");
    lv_scr_load(screens[5]);heading_anim_cb(nullptr);checkText(hdg_analog_val_lbl,"---");assert(lv_obj_has_flag(hdg_rose_img,LV_OBJ_FLAG_HIDDEN));
    puts("PASS: independent wind and analog HDG menus, larger typography, real touch hit-testing and modal swipe/overlay protection; actual PGN 127250 decoder, snapshot queue and all five real heading screens, reference-only changes, WIND/TRACK hiding, unknown and explicit NA");
    lv_scr_load(screens[4]);wind_mode=MODE_TWS_TWA;wind_view.setMode(true);wind_angle_initialized=wind_speed_initialized=false;
    ++fake_ms;windMsg(N2kWind_True_water,17.6,298,44);wind_needle_anim_cb(nullptr);update_displays();lv_refr_now(disp);
    assert(wind_view.windAngle()==298);checkText(wind_view.auxValue(1),"062\xc2\xb0");checkText(wind_view.auxTitle(1),"TWA P");save(dir,"true-direct");
    // All wind inputs have now expired, including the independent true stamp.
    fake_ms+=WindData::ExpireMs;copySample();wind_needle_anim_cb(nullptr);update_displays();lv_refr_now(disp);
    assert(wind_view.windAngle()==-1);checkText(wind_view.auxValue(1),"---");
    windMsg(N2kWind_Apparent,9.0,45,41);wind_needle_anim_cb(nullptr);update_displays();
    assert(wind_view.windAngle()==-1&&s_tws<0); // apparent arrival doesn't refresh true timestamp
    stwMsg(0);wind_needle_anim_cb(nullptr);update_displays();assert(wind_view.windAngle()==45);
    checkRightWindInk("045\xc2\xb0");checkText(wind_view.auxTitle(1),"TWA S");
    windMsg(N2kWind_Apparent,0,N2kDoubleNA,41);wind_needle_anim_cb(nullptr);update_displays();
    assert(wind_view.windAngle()==-1&&s_tws==0.f);checkText(wind_view.auxValue(1),"---");
    puts("PASS: real true-wind page/aux display, independent reference expiry and recovery, no direction at calm");

}
