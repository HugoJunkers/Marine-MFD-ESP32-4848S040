// ----------------------------------------------------------------------
// OpenMarine ESP32 MFD
// Copyright (c) 2026 T. Weinreich
// Licensed under the MIT License. See LICENSE file in the project root.
// ----------------------------------------------------------------------
// ACHTUNG: Keine Garantie für Navigation oder Autopilot-Steuerung.
// Nutzung auf eigene Gefahr!
// ----------------------------------------------------------------------


// ── Versionsinformation ────────────────────────────────────────────────────────
#define FW_VERSION      "0.6.8"
#define FW_DATE         "2027-01-01"
#define FW_DESCRIPTION  "Concentric curved wind pointer; corrected water-relative true wind"
// ───────────────────────────────────────────────────────────────────────────────



#include <Arduino.h>
#include <lvgl.h>
#include "display.h"
#include "n2k_twai.h"
#include "track_waypoint.h"
#include "track_display.h"
#include "wind_rose.h"
#include "combined_wind.h"
#include "heading_display.h"
#include "wind_data.h"
#include <N2kMessages.h>
#include <Wire.h>
#include <TAMC_GT911.h>
#include <math.h>

#include <atomic>
#include <type_traits>

// The only CAN driver instance. No NMEA2000_CAN.h / old direct-register driver.
static MfdN2kTwai NMEA2000(ESP32_CAN_TX_PIN, ESP32_CAN_RX_PIN);

//────────────────────────────────────────────────────────────────────────────

// ── Backlight LEDC ─────────────────────────────────────────────────────────────
#define BL_PIN  38
#define BL_FREQ 1000
#define BL_BITS 8



// ── Eigene Schriftarten ────────────────────────────────────────────────────────
LV_FONT_DECLARE(montserrat_240_bold_numeric);
LV_FONT_DECLARE(montserrat_120);
LV_FONT_DECLARE(montserrat_72);
LV_FONT_DECLARE(montserrat_48);
LV_FONT_DECLARE(montserrat_36);
LV_FONT_DECLARE(montserrat_18);

// ── WATCHDOG stuff ────────────────────────────────────────────────────────
TaskHandle_t nmea_task_handle = NULL; // global, statt NULL in xTaskCreate
// Atomic timestamps for the two task-heartbeat checks
static std::atomic<uint32_t> wdg_lvgl_ms{0};
static std::atomic<uint32_t> wdg_nmea_ms{0};



// ── Touch ──────────────────────────────────────────────────────────────────────
#define TP_SDA 19
#define TP_SCL 45
TAMC_GT911 touch(TP_SDA, TP_SCL, -1, -1, 480, 480);

// ── LVGL Puffer ────────────────────────────────────────────────────────────────
static lv_disp_draw_buf_t draw_buf;
static lv_color_t *buf1;
static lv_color_t *buf2;

// Global
static lv_obj_t* nmea_dot = nullptr; //DOT fuer Datenalter NMEA2000

// ═══════════════════════════════════════════════════════════════════════════════
// NMEA Datenwerte
// ═══════════════════════════════════════════════════════════════════════════════
float n_depth      = -1.0f;
float n_water_temp = -1.0f;
float n_heading    = -1.0f;
// Native PGN 127250 reference and source, published atomically with the angle.
static HeadingDisplay::Reference n_heading_ref=HeadingDisplay::Reference::Unknown;
static uint8_t n_heading_source=255;
float n_rudder     = -1.0f;
double         n_lat        = 1000.0;
double         n_lon        = 1000.0;
float n_gps_alt    = -1.0f;

float n_sog      = -1.0f;
static WindData::Tracker wind_tracker; // NMEA core only; separate apparent / true-water inputs

// Receive timestamps owned by NMEA task
uint32_t n_ts_depth  = 0;
uint32_t n_ts_sog    = 0;
uint32_t n_ts_hdg    = 0;
uint32_t n_ts_wtemp  = 0;
uint32_t n_ts_gps    = 0;



int n_autopilot_mode = -1;   // -1 = unbekannt, Werte siehe Tabelle

// ── NEU: Globale Variable für EV-1 Quelladresse ──────────────────────────────
static int n_pilot_addr = -1;  // NMEA-task only
static uint32_t n_pilot_ms = 0;
static int g_pilot_addr = -1;  // GUI snapshot only
static uint32_t s_pilot_ms = 0;
static float ap_target_hdg = -1.0f;  // -1 = unbekannt Kurskorrektur Daten wahrscheinlich
static float ap_locked_wind = 0.0f;  // Gesperrter Windwinkel in Grad, 0=unbekannt
static float ap_target_wind = -999.0f;  // -999 = unbekannt
static bool sim_mode_active = false;   // GUI only; never send real AP commands in SIM
static int sim_pilot_mode = -1;

// v0.6.2: resolve the active target by PGN 129284, not by list order.
static TrackWaypointTracker track_tracker; // exclusively owned by NMEA task
static TrackView s_track;                  // exclusively owned by GUI

// Neues globales Label für die TRCK-Infoleiste
static lv_obj_t* pilot_wpt_lbl  = nullptr;
static lv_obj_t* pilot_wpt_info = nullptr;


#define NMEA_DEBUG false 
#define AUTOPILOT_DEBUG false


// ═══════════════════════════════════════════════════════════════════════════════
// Screen-Definitionen & Globals
// ═══════════════════════════════════════════════════════════════════════════════
#define NUM_SCREENS 11
static lv_obj_t *screens[NUM_SCREENS];
static lv_obj_t *lbl_main[NUM_SCREENS];
static lv_obj_t *lbl_sub[NUM_SCREENS];

// Swipe-Erkennung
static lv_coord_t swipe_start_x = 0, swipe_start_y = 0;
static lv_coord_t swipe_last_x  = 0, swipe_last_y  = 0;
static bool       swipe_active  = false;
static uint32_t   swipe_start_ms = 0;
#define SWIPE_MIN_DIST  90    // px Mindestweg
#define SWIPE_MAX_MS   700    // ms Maximale Dauer

static bool swipe_blocked = false;  // true = dieser Touch gehört einem Widget


// -1 = nichts  |  0..10 = absoluter Screen  |  -2 = relative -1  |  -3 = relative +1
static volatile int8_t swipe_nav_pending = -1;

static uint32_t nav_last_ms = 0;
static bool nav_has_switched = false;
static bool refresh_requested = false;
static bool touch_tap_allowed = false;
static bool touch_started_on_pilot = false;


// ═══════════════════════════════════════════════════════════════════════════════
// Wind Screen Konstanten & UI Zeiger
// ═══════════════════════════════════════════════════════════════════════════════
// Alle Windrosen-Koordinaten stehen zentral in wind_rose.h.
// WICHTIG: Hier fehlte in deinem Code vorher das Semikolon beim active_nav_overlay!
static CombinedWind wind_view;
static AuxTiles heading_aux;
static HeadingDisplay::Filter wind_heading_filter;
static bool wind_angle_initialized=false, wind_speed_initialized=false;
static float current_awa_damped=0.f, current_wspd_damped=0.f;
static constexpr float DAMPING_FACTOR=12.f, WSPD_DAMPING_FACTOR=20.f;
enum WindMode { MODE_AWS_AWA, MODE_TWS_TWA };
static WindMode wind_mode=MODE_AWS_AWA;
// GUI-only performance counters; no CAN task changes or shared mutable state.
struct WindPerf { uint32_t rings=0,pixels=0,flushes=0,maxFlushUs=0,maxHandlerUs=0; };
static WindPerf wind_perf;

// Heading Analog Screen (neu)
#define HDG_ROSE_SIZE       750
#define HDG_RADIUS          355
#define HDG_CENTER          (HDG_ROSE_SIZE / 2)

static lv_obj_t   *hdg_rose_img = nullptr;
static lv_color_t *hdg_rose_buf = nullptr;
static lv_obj_t   *hdg_rose_canvas = nullptr;

static lv_obj_t   *hdg_labels[16];          // Labels für Gradzahlen und Himmelsrichtungen
static float      hdg_label_base_angles[16];
static bool       hdg_label_is_dir[16];
static int        hdg_label_count = 0;

static HeadingDisplay::Filter analog_heading_filter;
static int analog_heading_drawn=-2;

static lv_obj_t *hdg_analog_val_lbl = nullptr;
static lv_obj_t *hdg_analog_ref_lbl = nullptr;
static lv_obj_t *hdg_digital_unit_lbl = nullptr;
static lv_obj_t *multi_hdg_unit_lbl = nullptr;
static lv_obj_t *multi_awa_unit_lbl = nullptr;

static lv_obj_t* multi_lbl[6] = {};  // [0]=SOG [1]=HDG [2]=AWS [3]=AWA [4]=DEPTH [5]=TWS
static int multi_target = 10;


// ── Backlight ──────────────────────────────────────────────────────────────────
static lv_obj_t *slider_brightness = nullptr;
static lv_obj_t *label_brightness  = nullptr;




//=================================================================================================
//=================================================================================================
//=================================================================================================

// v0.6.1: Single owner for real data; a length-one queue publishes complete
// snapshots. LVGL uses only its local copy, never shared individual values.
static uint32_t last_nmea_msg_ms = 0, nmea_msg_count = 0;
static constexpr uint32_t AP_FRESH_MS = 5000;
static constexpr uint32_t BUS_FRESH_MS = 2000;
static constexpr uint32_t AP_COMMAND_MAX_AGE_MS = 250;
// FreeRTOS queues copy bytes, not C++ objects. tN2kMsg is NOT trivially
// copyable in the supplied NMEA2000 4.24.1. Queue a plain wire payload.
struct NmeaSendMsg {
    unsigned long pgn;
    uint8_t priority, destination, length;
    uint8_t data[32]; // existing Raymarine commands are <= 22 bytes
    uint32_t queuedMs, generation, simEpoch;
};
static_assert(std::is_trivially_copyable<NmeaSendMsg>::value, "Queue items must be byte-copyable");
static QueueHandle_t nmea_send_queue = nullptr;
static QueueHandle_t nmea_snapshot_queue = nullptr;
static std::atomic<bool> sim_tx_inhibit{false};
static std::atomic<uint32_t> sim_epoch{0};
static std::atomic<uint32_t> ap_rejected{0};

struct NmeaSnapshot {
    float depth, sog, stw, wind_spd, wind_ang, heading, twa, tws;
    float rudder, water_temp;
    double lat, lon;
    int pilot_mode, pilot_addr;
    uint32_t ts_depth, ts_sog, ts_stw, ts_wind, ts_twind, ts_hdg, ts_wtemp, ts_gps;
    WindData::Origin true_wind_origin;
    uint8_t wind_source, true_wind_source, true_stw_source;
    uint32_t pilot_ms, last_msg_ms, msg_count, generation;
    bool online;
    HeadingDisplay::Reference heading_ref;
    uint8_t heading_source;
    TrackView track;
};
static_assert(std::is_trivially_copyable<NmeaSnapshot>::value, "Snapshot must be byte-copyable");

// GUI-only copies (all LVGL callbacks execute inside the Arduino loop).
float s_depth = -1.0f, s_sog = -1.0f, s_stw = -1.0f;
float s_wind_spd = -1.0f, s_wind_ang = -1.0f;
float s_heading = -1.0f, s_twa = -999.0f, s_tws = -1.0f;
float s_rudder = -1.0f, s_water_temp = -1.0f;
double s_lat = 1000.0, s_lon = 1000.0;
int s_autopilot_mode = -1;
uint32_t s_ts_depth = 0, s_ts_sog = 0, s_ts_stw = 0;
uint32_t s_ts_wind = 0, s_ts_twind = 0, s_ts_hdg = 0, s_ts_wtemp = 0;
static WindData::Origin s_true_wind_origin=WindData::Origin::None;
static uint8_t s_wind_source=255,s_true_wind_source=255,s_true_stw_source=255;
uint32_t s_ts_gps = 0;
static uint32_t s_last_msg_ms = 0, s_msg_count = 0, s_generation = 0;
static bool s_can_online = false;
static HeadingDisplay::Reference s_heading_ref=HeadingDisplay::Reference::Unknown;
static uint8_t s_heading_source=255;
static HeadingDisplay::Sample heading_sample() {
    return {s_heading,s_ts_hdg,s_heading_ref,s_heading_source,s_can_online};
}
static NmeaSnapshot gui_snapshot{};
static bool have_snapshot = false;

static void publish_snapshot() {
    NmeaSnapshot v{};
    const uint32_t now=millis();
    const auto w=NMEA2000.online()?wind_tracker.view(now):WindData::View{};
    v.depth=n_depth; v.sog=n_sog; v.stw=w.stw.speed;
    v.wind_spd=w.apparent.speed; v.wind_ang=WindData::validAngle(w.apparent.angle)?w.apparent.angle:-1.f;
    v.tws=w.trueWater.speed; v.twa=WindData::signedAngle(w.trueWater.angle);
    v.true_wind_origin=w.trueWater.origin; v.wind_source=w.apparent.source;
    v.true_wind_source=w.trueWater.source; v.true_stw_source=w.trueWater.stwSource;
    v.heading=n_heading; v.heading_ref=n_heading_ref; v.heading_source=n_heading_source;
    v.rudder=n_rudder; v.water_temp=n_water_temp;
    v.lat=n_lat; v.lon=n_lon;
    v.pilot_mode=n_autopilot_mode; v.pilot_addr=n_pilot_addr;
    v.ts_depth=n_ts_depth; v.ts_sog=n_ts_sog; v.ts_stw=w.stw.stamp;
    v.ts_wind=w.apparent.stamp; v.ts_twind=w.trueWater.stamp;
    v.ts_hdg=n_ts_hdg; v.ts_wtemp=n_ts_wtemp;
    v.ts_gps=n_ts_gps; v.pilot_ms=n_pilot_ms;
    v.last_msg_ms=last_nmea_msg_ms; v.msg_count=nmea_msg_count;
    v.generation=NMEA2000.generation(); v.online=NMEA2000.online();
    v.track=v.online ? track_tracker.view(now) : TrackView{};
    xQueueOverwrite(nmea_snapshot_queue, &v);
}

static bool fresh(uint32_t ts, uint32_t maxAge, uint32_t now) {
    return ts != 0 && uint32_t(now-ts) < maxAge;
}

static void refresh_gui_snapshot() {
    if (nmea_snapshot_queue && xQueueReceive(nmea_snapshot_queue, &gui_snapshot, 0) == pdTRUE)
        have_snapshot = true;
    if (!have_snapshot) return;
    const auto &v = gui_snapshot;
    s_depth=v.depth; s_sog=v.sog; s_stw=v.stw;
    s_wind_spd=v.wind_spd; s_wind_ang=v.wind_ang;
    s_heading=v.heading; s_heading_ref=v.heading_ref; s_heading_source=v.heading_source;
    s_twa=v.twa; s_tws=v.tws;
    s_true_wind_origin=v.true_wind_origin; s_wind_source=v.wind_source;
    s_true_wind_source=v.true_wind_source; s_true_stw_source=v.true_stw_source;
    s_rudder=v.rudder; s_water_temp=v.water_temp;
    s_lat=v.lat; s_lon=v.lon;
    s_ts_depth=v.ts_depth; s_ts_sog=v.ts_sog; s_ts_stw=v.ts_stw;
    s_ts_wind=v.ts_wind; s_ts_twind=v.ts_twind; s_ts_hdg=v.ts_hdg; s_ts_wtemp=v.ts_wtemp;
    s_ts_gps=v.ts_gps;
    s_pilot_ms=v.pilot_ms; g_pilot_addr=v.pilot_addr;
    s_last_msg_ms=v.last_msg_ms; s_msg_count=v.msg_count;
    s_generation=v.generation; s_can_online=v.online;
    s_track=v.track;
    if (!v.online || ((s_track.state==TrackState::Named || s_track.state==TrackState::IdOnly ||
        s_track.state==TrackState::NameConflict) &&
        uint32_t(millis()-s_track.updated)>=TRACK_NAV_MAX_AGE_MS)) s_track=TrackView{};
    s_autopilot_mode = (v.online && fresh(v.pilot_ms, AP_FRESH_MS, millis())) ? v.pilot_mode : -1;
    if (s_autopilot_mode < 0 && !sim_mode_active) { ap_target_hdg=-1.0f; ap_target_wind=-999.0f; }
    if (sim_mode_active) {
        s_autopilot_mode=sim_pilot_mode;
        s_track=TrackView{};
        s_track.state=TrackState::Named; s_track.dtw=2.35f; s_track.ttg=47.0f;
        s_track.updated=millis();
        snprintf(s_track.name,sizeof(s_track.name),"TARIFA");
    }
}

static void nmea_init();
void nmea_task(void* pv) {
    wdg_nmea_ms.store(millis());
    nmea_init(); // CAN IRQ is now allocated on core 0, not the RGB/LVGL core.
    uint32_t lastPublish = millis(), lastLog = lastPublish;
    uint32_t generation = NMEA2000.generation();
    uint32_t lastRxCount = 0, lastPgnCount = 0, knownEpoch = sim_epoch.load();
    publish_snapshot();
    for (;;) {
        NMEA2000.service();
        // Clear pilot identity when controller recovered. Require a fresh
        // PGN 65379 before accepting any new control command.
        if (generation != NMEA2000.generation()) {
            generation = NMEA2000.generation();
            NMEA2000.discardPartialRx();
            n_pilot_addr=-1; n_pilot_ms=0; n_autopilot_mode=-1;
            last_nmea_msg_ms=0;
            n_ts_depth=n_ts_sog=n_ts_hdg=n_ts_wtemp=n_ts_gps=0;
            wind_tracker.reset();
            n_heading_ref=HeadingDisplay::Reference::Unknown; n_heading_source=255;
            track_tracker.reset();
            xQueueReset(nmea_send_queue);
        }
        // SIM transitions invalidate the queue. Commands are never replayed.
        uint32_t epoch = sim_epoch.load();
        if (knownEpoch != epoch) {
            knownEpoch = epoch;
            xQueueReset(nmea_send_queue);
        }
        NMEA2000.ParseMessages();
        // Bounded TX: at most one fast packet per pass, RX always first.
        NmeaSendMsg qm;
        if (xQueueReceive(nmea_send_queue, &qm, 0) == pdTRUE) {
            const uint32_t now = millis();
            bool valid = NMEA2000.online() && NMEA2000.IsOpen() &&
                !sim_tx_inhibit.load() && knownEpoch == sim_epoch.load() &&
                qm.generation == NMEA2000.generation() && qm.simEpoch == knownEpoch &&
                uint32_t(now-qm.queuedMs) < AP_COMMAND_MAX_AGE_MS &&
                fresh(last_nmea_msg_ms, BUS_FRESH_MS, now) &&
                fresh(n_pilot_ms, AP_FRESH_MS, now) && n_pilot_addr >= 0 &&
                n_pilot_addr < 252 && qm.destination == n_pilot_addr && qm.length > 0 && qm.length <= sizeof(qm.data);
            bool sent=false;
            if (valid) {
                tN2kMsg msg;
                msg.SetPGN(qm.pgn);
                msg.Priority=qm.priority;
                msg.Destination=qm.destination;
                for (uint8_t i=0; i<qm.length; ++i) msg.AddByte(qm.data[i]);
                sent=NMEA2000.SendMsg(msg);
            }
            if (!sent) {
                ++ap_rejected;
                Serial.printf("[AP] not sent/confirmed: PGN=%lu (no retry)\n", qm.pgn);
            }
        }
        uint32_t now=millis();
        wdg_nmea_ms.store(now);
        if (uint32_t(now-lastPublish)>=50) {
            publish_snapshot();
            lastPublish=now;
        }
        if (uint32_t(now-lastLog)>=5000) {
            twai_status_info_t st{};
            bool have=NMEA2000.status(st);
            uint32_t raw=NMEA2000.rawFrames();
            Serial.printf("[N2K] core=%d state=%d raw+%lu PGN+%lu rawAge=%lums age=%lums rxq=%u missed=%lu overrun=%lu TEC=%u REC=%u buserr=%lu txfail=%lu rejected=%lu recovery=%lu alerts=0x%lx stack=%u heap=%u\n",
                xPortGetCoreID(), have ? int(st.state) : -1,
                (unsigned long)(raw-lastRxCount), (unsigned long)(nmea_msg_count-lastPgnCount),
                (unsigned long)(raw ? uint32_t(now-NMEA2000.rawLastMs()) : 0xffffffffu),
                (unsigned long)(last_nmea_msg_ms ? uint32_t(now-last_nmea_msg_ms) : 0xffffffffu),
                unsigned(st.msgs_to_rx), (unsigned long)st.rx_missed_count,
                (unsigned long)st.rx_overrun_count, unsigned(st.tx_error_counter),
                unsigned(st.rx_error_counter), (unsigned long)st.bus_error_count,
                (unsigned long)NMEA2000.txFailures(), (unsigned long)ap_rejected.load(),
                (unsigned long)NMEA2000.recoveries(), (unsigned long)NMEA2000.takeAlerts(),
                unsigned(uxTaskGetStackHighWaterMark(NULL)), unsigned(ESP.getFreeHeap()));
            // Wind origin / input ages for comparison with the i60/plotter.
            if(NMEA2000.online()){
                const auto w=wind_tracker.view(now);
                Serial.printf("[WIND] AWS=%.2f AWA=%.1f appSrc=%u age=%lums STW=%.2f stwSrc=%u stwAge=%lums TWS=%.2f TWA=%.1f origin=%s trueSrc=%u trueAge=%lums\n",
                    w.apparent.speed, WindData::signedAngle(w.apparent.angle), unsigned(w.apparent.source),
                    (unsigned long)WindData::age(now,w.apparent.stamp), w.stw.speed, unsigned(w.stw.source),
                    (unsigned long)WindData::age(now,w.stw.stamp), w.trueWater.speed, WindData::signedAngle(w.trueWater.angle),
                    WindData::originName(w.trueWater.origin), unsigned(w.trueWater.source),
                    (unsigned long)WindData::age(now,w.trueWater.stamp));
            }
            // Bounded diagnostics at the existing five-second interval. No
            // bus requests or new autopilot commands are generated by Track.
            if (n_autopilot_mode==0x0180 || n_autopilot_mode==0x0181) {
                const auto t=track_tracker.view(now);
                const auto st=track_tracker.stats();
                Serial.printf("[TRACK] 129284=%lu 129285=%lu 130074=%lu malformed=%lu lastNavSrc=%u lastListSrc=%u state=%s src=%u other=%u id=%lu name=%s dtw=%.2f ttg=%.1f\n",
                    (unsigned long)st.nav, (unsigned long)st.routes, (unsigned long)st.lists,
                    (unsigned long)st.malformed, unsigned(st.lastNavSource), unsigned(st.lastListSource),
                    trackStateName(t.state), unsigned(t.source), unsigned(t.otherSource),
                    (unsigned long)t.id, t.name, t.dtw, t.ttg);
            }
            lastRxCount=raw; lastPgnCount=nmea_msg_count; lastLog=now;
        }
        vTaskDelay(1); // always yield a real RTOS tick; no zero-tick conversion
    }
}

void backlight_set(uint8_t duty) {
    ledcWrite(BL_PIN, duty);
}

// ═══════════════════════════════════════════════════════════════════════════════
// Vorwärtsdeklarationen
// ═══════════════════════════════════════════════════════════════════════════════
// Vorwärtsdeklarationen
void update_displays();
void navigate_to(int idx);
static void navigate_relative(int delta);
void fmt_pos(lv_obj_t* lbl, double deg, bool is_lat);
static void ap_send_key(uint16_t command);
static void ap_adjust_course(float delta);
static void set_label_if_changed(lv_obj_t* label,const char* value);
void heading_anim_cb(lv_timer_t*);
static lv_color_t wind_angle_color(uint32_t ts_snap);
static void fmt_val_cached(lv_obj_t* lbl, float val, float& last, const char* fmt = "%.1f", float maxval = 99.9f);
lv_obj_t* build_multi_screen();

// ═══════════════════════════════════════════════════════════════════════════════
// Zeiger-Update Funktion (Canvas-basiert)
// ═══════════════════════════════════════════════════════════════════════════════
// All updates run on GUI core. Heading and wind remain independent.
static uint32_t wind_stamp(bool isTrue) {return isTrue?s_ts_twind:s_ts_wind;}
static bool wind_data_usable(bool isTrue) {
    return s_can_online && fresh(wind_stamp(isTrue),WindData::ExpireMs,millis());
}
void wind_needle_anim_cb(lv_timer_t*) {
    if (lv_scr_act()!=screens[4]) return;
    const bool isTrue=wind_mode==MODE_TWS_TWA;
    const auto origin=isTrue?s_true_wind_origin:WindData::Origin::Apparent;
    const uint8_t source=isTrue?s_true_wind_source:s_wind_source;
    const uint8_t stwSource=isTrue?s_true_stw_source:255;
    static WindData::Origin lastOrigin=WindData::Origin::None;
    static uint8_t lastSource=255,lastStwSource=255;
    // Snap on a change of measurement origin/sender; never interpolate
    // between different wind sources or from an unavailable angle.
    if(origin!=lastOrigin||source!=lastSource||stwSource!=lastStwSource){
        wind_angle_initialized=false;wind_speed_initialized=false;
        lastOrigin=origin;lastSource=source;lastStwSource=stwSource;
    }
    const float target=isTrue?s_twa:s_wind_ang;
    const float spd=isTrue?s_tws:s_wind_spd;
    const uint32_t stamp=wind_stamp(isTrue);
    const bool usable=wind_data_usable(isTrue);
    const bool valid=usable && std::isfinite(target) &&
        (isTrue ? target>=-180.f && target<=180.f : WindData::validAngle(target));
    if(valid) {
        if(!wind_angle_initialized)current_awa_damped=HeadingDisplay::normalize(target);
        else current_awa_damped=HeadingDisplay::normalize(current_awa_damped+
               HeadingDisplay::shortest(target,current_awa_damped)/DAMPING_FACTOR);
    }
    wind_angle_initialized=valid;
    wind_view.setWindAngle(current_awa_damped,valid,valid?wind_angle_color(stamp):lv_color_hex(0x888C91));
    // Speed damping is independent of whether the direction changes.
    const bool spdValid=usable && WindData::validSpeed(spd);
    if(spdValid) {
        if(!wind_speed_initialized||spd<WindData::CalmKnots) current_wspd_damped=spd;
        else current_wspd_damped+=(spd-current_wspd_damped)/WSPD_DAMPING_FACTOR;
    }
    wind_speed_initialized=spdValid;
}
void wind_heading_anim_cb(lv_timer_t*) {
    if(lv_scr_act()!=screens[4])return;
    const auto sample=heading_sample();
    // 5 Hz, one-degree quantization. Initial, source and reference changes snap.
    int degree=wind_heading_filter.step(sample,millis(),0.55f);
    if(wind_view.setHeading(degree,sample.reference))++wind_perf.rings;
}
// ═══════════════════════════════════════════════════════════════════════════════
// Water-relative true wind calculation/selection is in wind_data.h.
// It runs with the existing 20 Hz snapshot publishing on the NMEA core.
// No changes to the pilot command path or native TWAI transport.
// ═══════════════════════════════════════════════════════════════════════════════
// Color fuer veraltete NMEA Daten
// ═══════════════════════════════════════════════════════════════════════════════
// Nur im LVGL-Task aufrufen — gibt Farbe je nach Datealter zurück
static lv_color_t data_color(uint32_t ts_snap,
                              uint32_t fresh_ms = 5000,
                              uint32_t warn_ms  = 15000) {
    if (ts_snap == 0) return lv_color_hex(0x444444);         // nie empfangen: dunkelgrau
    uint32_t age = millis() - ts_snap;
    if (age < fresh_ms)  return lv_color_hex(0x00FFCC);      // frisch: teal (bestehende Farbe)
    if (age < warn_ms)   return lv_color_hex(0xBB8800);      // alt: gedämpftes Gelb
    return lv_color_hex(0x555555);                            // sehr alt: grau
}

// Farbe für Windgeschwindigkeit (int + dec Label)
// Fresh: Apparent=dunkel, True=blau  |  Alt: gedämpftes Gelb  |  Kein Signal: grau
static lv_color_t wind_speed_color(uint32_t ts_snap) {
    if (ts_snap == 0) return lv_color_hex(0x444444);
    uint32_t age = millis() - ts_snap;
    if (age > 15000) return lv_color_hex(0x555555);
    if (age >  5000) return lv_color_hex(0xBB8800);
    // frisch → Modus-Farbe
    return (wind_mode == MODE_TWS_TWA)
        ? lv_color_hex(0x0066CC)   // True  = Blau
        : lv_color_hex(0x111111);  // App   = fast schwarz
}

// Farbe für Windwinkel-Label (weißer Hintergrundbereich vs dunkle Box)
static lv_color_t wind_angle_color(uint32_t ts_snap) {
    if (ts_snap == 0) return lv_color_hex(0x444444);
    uint32_t age = millis() - ts_snap;
    if (age > 15000) return lv_color_hex(0x555555);
    if (age >  5000) return lv_color_hex(0xBB8800);
    return (wind_mode == MODE_TWS_TWA)
        ? lv_color_hex(0x0088FF)   // True  = Hellblau
        : lv_color_hex(0xFFFFFF);  // App   = weiß
}
// ═══════════════════════════════════════════════════════════════════════════════
// NMEA2000 Handler
// ═══════════════════════════════════════════════════════════════════════════════
void OnN2kMessage(const tN2kMsg &N2kMsg) {
    #if NMEA_DEBUG
        Serial.printf("PGN: %6lu Src: %3d\n", N2kMsg.PGN, N2kMsg.Source);
    #endif


    last_nmea_msg_ms = millis();
    ++nmea_msg_count;
        switch (N2kMsg.PGN) {
            case 129026: {
                unsigned char SID;
                tN2kHeadingReference ref;
                double COG, SOG;

                if (ParseN2kCOGSOGRapid(N2kMsg, SID, ref, COG, SOG)) {
                    if (!N2kIsNA(SOG)) {
                        n_sog = (float)(SOG * 1.94384f);   // m/s → Knoten
                        n_ts_sog   = millis();
                    }
                }
                break;
            }
            case 128259: {
                unsigned char SID;
                double STW, SOG_water;
                tN2kSpeedWaterReferenceType refType;
                if(N2kMsg.DataLen>=6 && ParseN2kBoatSpeed(N2kMsg,SID,STW,SOG_water,refType))
                    wind_tracker.receiveStw(STW,N2kMsg.Source,millis());
                break;
            }
            case 130306: {
                unsigned char SID;double ws,wa;tN2kWindReference ref;
                static_assert(N2kWind_Apparent==2&&N2kWind_True_water==4&&N2kWind_True_boat==3,
                    "PGN 130306 wind reference mapping");
                if(N2kMsg.DataLen>=6 && ParseN2kWindSpeed(N2kMsg,SID,ws,wa,ref))
                    wind_tracker.receiveWind(static_cast<unsigned>(ref),ws,wa,N2kMsg.Source,millis());
                break;
            }
    case 128267: {
        unsigned char SID; double depth, offset;
        if (ParseN2kWaterDepth(N2kMsg, SID, depth, offset)) {
            if (!N2kIsNA(depth)) {
                n_depth = (float)(depth + (N2kIsNA(offset) ? 0.0 : offset));
                n_ts_depth = millis();
            } else {
                n_depth = -1.0f;
            }
        }
        break;
    }
    case 127250: {
        unsigned char SID;
        double heading, deviation, variation;
        tN2kHeadingReference ref;

        if (ParseN2kHeading(N2kMsg, SID, heading, deviation, variation, ref)) {
            if (!N2kIsNA(heading)) {
                n_heading = heading * RAD_TO_DEG;
                static_assert(N2khr_true==0 && N2khr_magnetic==1,"NMEA heading reference mapping");
                n_heading_ref=HeadingDisplay::fromN2k(static_cast<unsigned>(ref));
                n_heading_source=N2kMsg.Source;
                n_ts_hdg = millis();
            } else if(N2kMsg.Source==n_heading_source) {
                // Explicit NA from the selected/latest sender invalidates the
                // displayed sample immediately; leave the legacy AP angle untouched.
                n_ts_hdg=0;
                n_heading_ref=HeadingDisplay::Reference::Unknown;
            }
        }
        break;
    }
        case 130311: {
            unsigned char SID; tN2kTempSource ts; double temp, st;
            tN2kHumiditySource hs; double hum, pres;
            if (ParseN2kEnvironmentalParameters(N2kMsg, SID, ts, temp, hs, hum, pres) &&
                ts == N2kts_SeaTemperature && !N2kIsNA(temp)) {
                n_water_temp = (float)(temp - 273.15f);
                n_ts_wtemp = millis();
            }
            break;
        }
        case 127245: {
            unsigned char SID; tN2kRudderDirectionOrder ord; double rud, ao;
            if (ParseN2kRudder(N2kMsg, rud, SID, ord, ao))
                if (!N2kIsNA(rud)) n_rudder = (float)(rud * 180.0 / M_PI);
            break;
        }
        case 129029: {
            unsigned char SID, nRefStations;
            uint16_t daysSince1970, refStationID;
            double secSinceMidnight, lat, lon, alt, hdop, pdop, geoidalSep, refStationCorr;
            tN2kGNSStype gnssType, refType;
            tN2kGNSSmethod method;
            if (ParseN2kGNSS(N2kMsg, SID, daysSince1970, secSinceMidnight,
                            lat, lon, alt, gnssType, method,
                            nRefStations, hdop, pdop, geoidalSep,
                            nRefStations, refType, refStationID, refStationCorr)) {
                if (!N2kIsNA(lat)) n_lat = lat;
                if (!N2kIsNA(lon)) n_lon = lon;
                if (!N2kIsNA(alt)) n_gps_alt = (float)alt;
                n_ts_gps = millis();
            }
            break;
        }
        case 65379L: { //RAYMRINE AUTOPILOT
        if (N2kMsg.DataLen >= 8) {
            // ← NEU: Quelladresse des Autopiloten merken
            n_pilot_addr = N2kMsg.Source;
            n_pilot_ms = millis();

            int idx = 0;
            uint8_t b0 = N2kMsg.GetByte(idx);
            uint8_t b1 = N2kMsg.GetByte(idx);
            uint8_t b2 = N2kMsg.GetByte(idx);
            uint8_t b3 = N2kMsg.GetByte(idx);
            uint16_t mode = (b3 << 8) | b2;
            n_autopilot_mode = mode;  // real pilot state is never modified by SIM
        #if AUTOPILOT_DEBUG
            // Temporär zum Debuggen – zeigt unbekannte Werte im Serial Monitor
            if (mode != 0x0000 && mode != 0x0040 &&
                mode != 0x0100 && mode != 0x0180 && mode != 0x0181) {
                Serial.printf("AP unbekannter Mode: 0x%04X (b2=0x%02X b3=0x%02X)\n",
                            mode, b2, b3);
            }
            #endif
        }
            break;
        }
        case 129284L:  // active destination ID, distance and closing velocity
        case 129285L:  // route header + repeated waypoint IDs/names/coordinates
        case 130074L:  // optional waypoint database list
            track_tracker.observe(N2kMsg, millis());
            break;

        }
}


static void nmea_init() {
    // Native TWAI owns RX buffering, no delayed library TX replay.
    NMEA2000.SetN2kCANSendFrameBufSize(0);
    NMEA2000.SetN2kCANMsgBufSize(16);
    NMEA2000.SetN2kCANReceiveFrameBufSize(250);

    // NEU: ESP32 als echten NMEA2000-Node anmelden (nötig zum Senden!)
    NMEA2000.SetProductInformation("00000001", 100,
        "Marine MFD", "1.0", "1.0");
    NMEA2000.SetDeviceInformation(1, 120, 25, 2046);

    NMEA2000.SetMsgHandler(OnN2kMessage);

    // ALT: N2km_ListenOnly  →  NEU: N2km_ListenAndNode
    // NEU — sendet nur was wir explizit senden, kein Heartbeat:
    NMEA2000.SetMode(tNMEA2000::N2km_ListenAndSend, 22);
    
    static const unsigned long rxPGNs[] PROGMEM = {
        128267L, 128259L, 129026L, 130306L,
        65379L, 65359L, 65360L,   // Pilot Mode + Heading
        //65345L,   // ← NEU: Pilot Wind Datum (locked wind angle)
        129284L,   // Navigation Data: active destination
        129285L,   // Route/WP Info: named waypoint list
        130074L,   // optional WP database names
        127250L, 130311L, 127245L, 129029L, 0
    };
    NMEA2000.ExtendReceiveMessages(rxPGNs);
    if (!NMEA2000.Open()) Serial.println("[N2K] open pending/failed; ParseMessages will retry");
    else Serial.println("[N2K] open requested");
}
// ═══════════════════════════════════════════════════════════════════════════════
// LVGL Callbacks & Init
// ═══════════════════════════════════════════════════════════════════════════════


void lvgl_flush(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *colorp) {
    const bool windActive=screens[4] && lv_scr_act()==screens[4];
    const uint32_t started=windActive?micros():0;
    gfx->draw16bitRGBBitmap(
        area->x1, area->y1,
        (uint16_t*)colorp,
        area->x2 - area->x1 + 1,
        area->y2 - area->y1 + 1
    );
    lv_disp_flush_ready(drv);
    if(windActive){
        ++wind_perf.flushes;
        wind_perf.pixels+=uint32_t(area->x2-area->x1+1)*uint32_t(area->y2-area->y1+1);
        wind_perf.maxFlushUs=std::max(wind_perf.maxFlushUs,uint32_t(micros()-started));
    }
}

void lvgl_touch_read(lv_indev_drv_t* drv, lv_indev_data_t* data) {
    touch.read();
    if (touch.isTouched) {
        lv_coord_t tx = 480 - touch.points[0].x;
        lv_coord_t ty = 480 - touch.points[0].y;
        data->point.x = tx;
        data->point.y = ty;
        data->state   = LV_INDEV_STATE_PR;

        if (!swipe_active) {
            // ── TOUCHDOWN: nur einmal beim ersten Kontakt ──
            swipe_start_x  = tx;
            swipe_start_y  = ty;
            swipe_start_ms = millis();
            swipe_active   = true;
            touch_tap_allowed = true;
            touch_started_on_pilot = lv_scr_act() == screens[9];

            // While the wind selector is visible, gestures belong to that
            // modal list. A swipe must not switch to a different screen or AP.
            // On the closed tiles, normal page swipes remain possible.
            swipe_blocked = (lv_scr_act()==screens[4] && wind_view.auxMenuOpen()) ||
                            (lv_scr_act()==screens[5] && heading_aux.menuOpen());
            if (slider_brightness && lv_scr_act() == screens[8]) {
                lv_area_t a;
                lv_obj_get_coords(slider_brightness, &a);
                if (tx >= a.x1 - 20 && tx <= a.x2 + 20 &&
                    ty >= a.y1 - 20 && ty <= a.y2 + 20) {
                    swipe_blocked = true;
                }
            }
        }
        if (abs(tx - swipe_start_x) > 20 || abs(ty - swipe_start_y) > 20)
            touch_tap_allowed = false;
        // aktuelle Position immer nachführen
        swipe_last_x = tx;
        swipe_last_y = ty;
} else {
    // ── RELEASED ──
    data->state = LV_INDEV_STATE_REL;

    if (swipe_active && !swipe_blocked) {
        int dx = swipe_last_x - swipe_start_x;
        int dy = swipe_last_y - swipe_start_y;
        uint32_t dt = millis() - swipe_start_ms;

        if (abs(dx) >= SWIPE_MIN_DIST
            && abs(dx) > abs(dy) * 2
            && dt <= SWIPE_MAX_MS) {
            // Horizontal: links/rechts durch Screens
            swipe_nav_pending = (dx < 0) ? -2 : -3;

        } else if (abs(dy) >= SWIPE_MIN_DIST      // ← NEU: Vertikaler Swipe
                   && abs(dy) > abs(dx) * 2
                   && dt <= SWIPE_MAX_MS) {
            // dy < 0 = Finger nach OBEN  → Homescreen
            // dy > 0 = Finger nach UNTEN → Autopilot
            swipe_nav_pending = (dy < 0) ? 0 : 9;
        }
    }
    swipe_active = false;
    }
}


static bool lvgl_init() {
    lv_init();
    // v0.6.1: Arduino_GFX copies synchronously to the panel framebuffer.
    // The RGB DMA never reads this LVGL buffer directly. One internal buffer
    // releases heap for CAN RX, task stack and LVGL temporary allocations.
    const int candidates[] = {40, 20};
    size_t pixels=0;
    for (int lines : candidates) {
        pixels=480u*lines;
        buf1=(lv_color_t*)heap_caps_malloc(pixels*sizeof(lv_color_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        if (buf1) {
            Serial.printf("[LVGL] one internal draw buffer: 480x%d (%u bytes)\n", lines, unsigned(pixels*sizeof(lv_color_t)));
            break;
        }
    }
    if (!buf1) {
        Serial.println("[LVGL] draw buffer allocation failed");
        return false;
    }
    buf2=nullptr;
    lv_disp_draw_buf_init(&draw_buf, buf1, nullptr, pixels);

    static lv_disp_drv_t disp_drv;
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res      = 480;
    disp_drv.ver_res      = 480;
    disp_drv.flush_cb     = lvgl_flush;
    disp_drv.draw_buf     = &draw_buf;
    disp_drv.antialiasing = 1;
    //disp_drv.full_refresh = 1;
    lv_disp_drv_register(&disp_drv);

    static lv_indev_drv_t indev_drv;
    lv_indev_drv_init(&indev_drv);
    indev_drv.type    = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = lvgl_touch_read;
    lv_indev_drv_register(&indev_drv);
    return true;
}
// ═══════════════════════════════════════════════════════════════════════════════
// Overlay Logik (Animation & Anti-Fragment)
// ═══════════════════════════════════════════════════════════════════════════════

// ═══════════════════════════════════════════════════════════════════════════════
// Navigation
// ═══════════════════════════════════════════════════════════════════════════════
void navigate_to(int idx) {
    if (idx < 0 || idx >= NUM_SCREENS || !screens[idx] || screens[idx] == lv_scr_act()) return;
    uint32_t now=millis();
    if (nav_has_switched && uint32_t(now-nav_last_ms)<100) return;
    nav_has_switched=true;
    nav_last_ms=now;
    // Keep every pre-built screen. No allocation/deletion of a debounce timer.
    // No interpolation from the previous visit or from old reference data.
    if(idx==4){wind_heading_filter.reset();wind_angle_initialized=false;wind_speed_initialized=false;}
    if(idx==5){analog_heading_filter.reset();analog_heading_drawn=-2;}
    lv_scr_load(screens[idx]);
    if(idx==4){wind_heading_anim_cb(nullptr);wind_needle_anim_cb(nullptr);}
    if(idx==5)heading_anim_cb(nullptr);
    refresh_requested=true;
}

static void navigate_relative(int delta) {
    lv_obj_t* current = lv_scr_act();
    int current_idx = -1;
    for (int i = 0; i < NUM_SCREENS; i++) {
        if (screens[i] == current) { current_idx = i; break; }
    }
    if (current_idx < 0) return;

    // ── ALT: Home (0) war ausgesperrt ──
    // if (current_idx == 0) return;   ← ENTFERNEN

    int new_idx = current_idx + delta;

    // Wrap-around: 0..NUM_SCREENS-1 als vollständiger Ring (Home inklusive)
    if (new_idx < 0)           new_idx = NUM_SCREENS - 1;
    if (new_idx >= NUM_SCREENS) new_idx = 0;

    navigate_to(new_idx);
}
// ═════════════════════════════════════════════════════════════
// Callbacks für Buttons und Slider
// ═════════════════════════════════════════════════════════════
static void brightness_event_cb(lv_event_t *e) {
    lv_obj_t *slider = lv_event_get_target(e);
    int val = lv_slider_get_value(slider);
    uint8_t duty = (uint8_t)(30 + (val - 10) * (255 - 30) / 90);
    backlight_set(duty);
    if (label_brightness) {
        char buf[8];
        snprintf(buf, sizeof(buf), "%d%%", val);
        lv_label_set_text(label_brightness, buf);
    }
}

static void wind_mode_btn_cb(lv_event_t*) {
    wind_mode=wind_mode==MODE_AWS_AWA?MODE_TWS_TWA:MODE_AWS_AWA;
    wind_view.setMode(wind_mode==MODE_TWS_TWA);
    wind_angle_initialized=false; wind_speed_initialized=false;
    wind_needle_anim_cb(nullptr); update_displays();
}
// ═══════════════════════════════════════════════════════════════════════════════
// AUTOPILOT STEUERUNG – Raymarine EV-1 / Evolution
// PGN 126208 (Mode + Kurs), PGN 126720 (Key-Events)
// Quelle: matztam/raymarine-evo-pilot-remote, AK-Homberger/ESP32-Evo-Remote-Pilot
// ═══════════════════════════════════════════════════════════════════════════════

// Key-Command Codes (EV-1 reverse-engineered)
#define AP_KEY_MINUS_1      0xf801
#define AP_KEY_MINUS_10     0xf802
#define AP_KEY_PLUS_1       0xf805
#define AP_KEY_PLUS_10      0xf806
#define AP_KEY_TACK_PORT    0xf841
#define AP_KEY_TACK_STBD    0xf842

   

// Enqueue only an explicit tap on the real pilot screen with fresh data.
static bool ap_command_allowed() {
    uint32_t now=millis();
    return nmea_send_queue && touch_tap_allowed && touch_started_on_pilot &&
        !swipe_active && lv_scr_act()==screens[9] &&
        !sim_mode_active && s_can_online && g_pilot_addr >= 0 && g_pilot_addr < 252 &&
        fresh(s_last_msg_ms, BUS_FRESH_MS, now) && fresh(s_pilot_ms, AP_FRESH_MS, now);
}

static bool enqueue_ap(const tN2kMsg &msg) {
    NmeaSendMsg qm{};
    if (!ap_command_allowed() || msg.DataLen <= 0 || msg.DataLen > int(sizeof(qm.data))) {
        ++ap_rejected;
        Serial.println("[AP] blocked (swipe, SIM, stale data or CAN offline)");
        return false;
    }
    qm.pgn=msg.PGN; qm.priority=msg.Priority; qm.destination=msg.Destination;
    qm.length=uint8_t(msg.DataLen);
    memcpy(qm.data,msg.Data,qm.length);
    qm.queuedMs=millis();
    qm.generation=s_generation;
    qm.simEpoch=sim_epoch.load();
    if (xQueueSend(nmea_send_queue, &qm, 0) != pdTRUE) {
        ++ap_rejected;
        Serial.println("[AP] queue full; command dropped, no retry");
        return false;
    }
    return true;
}

static void ap_send_key(uint16_t command) {
    if (!ap_command_allowed()) {
        Serial.printf("[AP] ABORTED – pilot_addr=%d\n", g_pilot_addr);
        return;
    }
    Serial.printf("[AP] Sending cmd=0x%04X to addr=%d\n", command, g_pilot_addr);
    // ... rest wie gehabt
    tN2kMsg msg;

    msg.SetPGN(126720UL);
    msg.Priority = 7;
    msg.Destination = g_pilot_addr;
    msg.AddByte(0x3b); msg.AddByte(0x9f);
    msg.AddByte(0xf0); msg.AddByte(0x81);
    msg.AddByte(0x86); msg.AddByte(0x21);

    msg.AddByte(command & 0xff);  // 0x01 zuerst
    msg.AddByte(command >> 8);    // dann 0xF8

    msg.AddByte(0xff); msg.AddByte(0xff);
    msg.AddByte(0xff); msg.AddByte(0xff); msg.AddByte(0xff);
    msg.AddByte(0xc1); msg.AddByte(0xc2); msg.AddByte(0xcd);
    msg.AddByte(0x66); msg.AddByte(0x80); msg.AddByte(0xd3);
    msg.AddByte(0x42); msg.AddByte(0xb1); msg.AddByte(0xc8);
    enqueue_ap(msg);
}



static void ap_set_mode(uint8_t mode_byte, uint8_t sub_byte) {
    if (!ap_command_allowed()) return;
    tN2kMsg msg;
    msg.SetPGN(126208UL);
    msg.Priority = 3;
    msg.Destination = g_pilot_addr;
    msg.AddByte(0x01); msg.AddByte(0x63);
    msg.AddByte(0xff); msg.AddByte(0x00); msg.AddByte(0xf8);
    msg.AddByte(0x04); msg.AddByte(0x01); msg.AddByte(0x3b);
    msg.AddByte(0x07); msg.AddByte(0x03); msg.AddByte(0x04);
    msg.AddByte(0x04);
    msg.AddByte(mode_byte);
    msg.AddByte(sub_byte);
    msg.AddByte(0x05); msg.AddByte(0xff); msg.AddByte(0xff);
    enqueue_ap(msg);


 

}

static void ap_set_course(float new_heading_deg) {
    if (!ap_command_allowed()) return;
    while (new_heading_deg >= 360.0f) new_heading_deg -= 360.0f;
    while (new_heading_deg < 0.0f) new_heading_deg += 360.0f;
    uint16_t rad10000 = (uint16_t)(new_heading_deg * DEG_TO_RAD * 10000.0f);
    tN2kMsg msg;
    msg.SetPGN(126208UL);
    msg.Priority = 3;
    msg.Destination = g_pilot_addr;
    msg.AddByte(0x01); msg.AddByte(0x50);
    msg.AddByte(0xff); msg.AddByte(0x00); msg.AddByte(0xf8);
    msg.AddByte(0x03); msg.AddByte(0x01); msg.AddByte(0x3b);
    msg.AddByte(0x07); msg.AddByte(0x03); msg.AddByte(0x04);
    msg.AddByte(0x06);
    msg.AddByte(rad10000 & 0xff);
    msg.AddByte(rad10000 >> 8);
    enqueue_ap(msg);
}


// Neue Funktion – ersetzt ap_send_key für Kursänderungen:
static void ap_adjust_course(float delta) {
    if (!ap_command_allowed()) return;
    if (ap_target_hdg < 0.0f) {
        if (s_heading < 0.0f) return;  // kein gültiges Heading → kein Befehl senden
        ap_target_hdg = s_heading;
    }
    ap_target_hdg += delta;
    while (ap_target_hdg >= 360.0f) ap_target_hdg -= 360.0f;
    while (ap_target_hdg <   0.0f) ap_target_hdg += 360.0f;
    ap_set_course(ap_target_hdg);  // PGN 126208 – funktioniert bereits!
}

// ── Global: Status-Label für den Pilot-Screen ─────────────────────────────────
static lv_obj_t *pilot_status_lbl = nullptr;
static lv_obj_t *pilot_hdg_lbl    = nullptr;
static lv_obj_t *pilot_hdg_ref_lbl = nullptr;
static lv_obj_t *pilot_statusbox  = nullptr;  // NEU


        // Zentrale Farbtabelle – einmal definiert, überall genutzt
        struct ApModeColor { uint16_t mode; uint32_t col; };
        static const ApModeColor AP_COLORS[] = {
            { 0x0040, 0x007700 },  // AUTO  – Grün
            { 0x0100, 0x0088CC },  // WIND  – Hellblau
            { 0x0180, 0xAA8800 },  // TRCK  – Gelb
            { 0x0181, 0xAA8800 },  // TRCK  – Gelb
            { 0x0000, 0xAA1111 },  // STBY  – Rot (default)
        };
        lv_color_t ap_mode_color(uint16_t mode) {
            for (auto &c : AP_COLORS)
                if (c.mode == mode) return lv_color_hex(c.col);
            return lv_color_hex(0xAA1111);  // Rot als Fallback
        }

lv_obj_t* build_pilot_screen() {
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x080810), 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    

    // Titel
    lv_obj_t *title = lv_label_create(scr);
    lv_label_set_text(title, "AUTOPILOT");
    lv_obj_set_style_text_font(title, &montserrat_48, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0x0080FF), 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 12, 10);

   

    // statusbox anlegen – Pointer global speichern:
    pilot_statusbox = lv_obj_create(scr);
    lv_obj_set_size(pilot_statusbox, 460, 215);
    lv_obj_set_pos(pilot_statusbox, 10, 66);
    lv_obj_set_style_bg_color(pilot_statusbox, lv_color_hex(0xAA1111), 0); // Start: STBY=Rot
    lv_obj_set_style_bg_opa(pilot_statusbox, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(pilot_statusbox, lv_color_hex(0xFF4444), 0);
    lv_obj_set_style_border_width(pilot_statusbox, 3, 0);
    lv_obj_set_style_radius(pilot_statusbox, 14, 0);
    lv_obj_clear_flag(pilot_statusbox, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    pilot_status_lbl = lv_label_create(pilot_statusbox);
    lv_label_set_text(pilot_status_lbl, "N/A");
    lv_obj_set_style_text_font(pilot_status_lbl, &montserrat_72, 0);
    lv_obj_set_style_text_color(pilot_status_lbl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(pilot_status_lbl, LV_ALIGN_TOP_MID, 0, 10);

    pilot_hdg_lbl = lv_label_create(pilot_statusbox);
    lv_label_set_text(pilot_hdg_lbl, "---");
    lv_obj_set_style_text_font(pilot_hdg_lbl, &montserrat_120, 0);
    lv_obj_set_style_text_color(pilot_hdg_lbl, lv_color_hex(0x00FFCC), 0);
    lv_obj_align(pilot_hdg_lbl, LV_ALIGN_TOP_MID, 0, 85);
    // Actual measured heading, not a purported autopilot target reference.
    pilot_hdg_ref_lbl=lv_label_create(pilot_statusbox);
    lv_label_set_text(pilot_hdg_ref_lbl,"HDG -");
    lv_obj_set_style_text_font(pilot_hdg_ref_lbl,&montserrat_18,0);
    lv_obj_set_style_text_color(pilot_hdg_ref_lbl,lv_color_hex(0xFFFFFF),0);
    lv_obj_align(pilot_hdg_ref_lbl,LV_ALIGN_TOP_RIGHT,0,12);
    lv_obj_add_flag(pilot_hdg_ref_lbl,LV_OBJ_FLAG_HIDDEN);

            // Waypoint-Name (TRCK-Modus), zunächst versteckt
        pilot_wpt_lbl = lv_label_create(pilot_statusbox);
        lv_label_set_text(pilot_wpt_lbl, "---");
        lv_obj_set_style_text_font(pilot_wpt_lbl, &montserrat_48, 0);
        lv_obj_set_style_text_color(pilot_wpt_lbl, lv_color_hex(0x1A0800), 0); // dunkel auf gelbem BG
        lv_obj_set_width(pilot_wpt_lbl, 410);
        lv_label_set_long_mode(pilot_wpt_lbl, LV_LABEL_LONG_CLIP);
        lv_obj_set_style_text_letter_space(pilot_wpt_lbl, 0, 0);
        lv_obj_set_style_text_align(pilot_wpt_lbl, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(pilot_wpt_lbl, LV_ALIGN_TOP_MID, 0, 85);
        lv_obj_add_flag(pilot_wpt_lbl, LV_OBJ_FLAG_HIDDEN);

        // DTW + TTG Info-Zeile
        pilot_wpt_info = lv_label_create(pilot_statusbox);
        lv_label_set_text(pilot_wpt_info, "");
        lv_obj_set_style_text_font(pilot_wpt_info, &montserrat_36, 0); // größer: 24 -> 36
        lv_obj_set_style_text_color(pilot_wpt_info, lv_color_hex(0x1A0800), 0); // dunkel auf gelbem BG
        lv_obj_set_width(pilot_wpt_info, 410);
        lv_label_set_long_mode(pilot_wpt_info, LV_LABEL_LONG_CLIP);
        lv_obj_set_style_text_letter_space(pilot_wpt_info, 0, 0);
        lv_obj_set_style_text_align(pilot_wpt_info, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(pilot_wpt_info, LV_ALIGN_TOP_MID, 0, 145);
        lv_obj_add_flag(pilot_wpt_info, LV_OBJ_FLAG_HIDDEN);

    struct { const char *lbl; uint8_t m; uint8_t s; uint32_t col; } modes[] = {
        { "STBY", 0x00, 0x00, 0xAA1111 },  // Rot
        { "AUTO", 0x40, 0x00, 0x007700 },  // Grün
        { "WND",  0x00, 0x01, 0x0088CC },  // Hellblau
        { "TRCK", 0x80, 0x01, 0xAA8800 },  // Gelb
    };

    int bx = 10, by = 290, bw = 108, bh = 55, gap = 8;
    for (int i = 0; i < 4; i++) {
        lv_obj_t *btn = lv_btn_create(scr);
        lv_obj_set_size(btn, bw, bh);
        lv_obj_set_pos(btn, bx + i * (bw + gap), by);
        lv_obj_set_style_bg_color(btn, lv_color_hex(modes[i].col), 0);
        lv_obj_set_style_border_width(btn, 0, 0);
        lv_obj_set_style_radius(btn, 10, 0);
        lv_obj_t *l = lv_label_create(btn);
        lv_label_set_text(l, modes[i].lbl);
        lv_obj_set_style_text_font(l, &montserrat_36, 0);
        lv_obj_center(l);
        // user_data: mode-Byte (8 bit) | sub-Byte (8 bit) gepackt
        uint32_t packed = ((uint32_t)modes[i].m << 8) | modes[i].s;
        lv_obj_set_user_data(btn, (void*)(uintptr_t)packed);


        lv_obj_add_event_cb(btn, [](lv_event_t *e) {
            if (!ap_command_allowed()) { ++ap_rejected; return; }
            uint32_t p = (uint32_t)(uintptr_t)lv_obj_get_user_data(lv_event_get_target(e));
            uint8_t m = (p >> 8) & 0xff;
            uint8_t s = p & 0xff;

        if (m == 0x40 && s == 0x00) {
        if (ap_target_hdg < 0.0f) ap_target_hdg = s_heading;
        } else if (m == 0x00 && s == 0x01) {  // WND
            if (ap_target_wind <= -999.0f) ap_target_wind = s_wind_ang; // aktuellen AWA übernehmen
        } else if (m == 0x00 && s == 0x00) {  // STBY
            ap_target_hdg = -1.0f;
            ap_target_wind = -999.0f;
        }
        ap_set_mode(m, s);
        }, LV_EVENT_CLICKED, NULL);

    }

    // ── Kurs-Buttons  ─────────────────────────────────────────────────────────
  
    // Kurs-Buttons
    struct { const char *lbl; int delta10; } keys[] = {
        { "-10", -100 },
        { " -1",  -10 },
        { " +1",  +10 },
        { "+10", +100 },
    };
    by = 365;
    for (int i = 0; i < 4; i++) {
        lv_obj_t *btn = lv_btn_create(scr);
        lv_obj_set_size(btn, bw, bh);
        lv_obj_set_pos(btn, bx + i * (bw + gap), by);
        lv_obj_set_style_bg_color(btn, lv_color_hex(0x1A3A5C), 0);
        lv_obj_set_style_border_width(btn, 0, 0);
        lv_obj_set_style_radius(btn, 10, 0);
        lv_obj_t *l = lv_label_create(btn);
        lv_label_set_text(l, keys[i].lbl);
        lv_obj_set_style_text_font(l, &montserrat_48, 0);
        lv_obj_center(l);
        lv_obj_set_user_data(btn, (void*)(intptr_t)keys[i].delta10);
        lv_obj_add_event_cb(btn, [](lv_event_t *e) {       // ← INNERHALB der for-Schleife!
            if (!ap_command_allowed()) { ++ap_rejected; return; }
            lv_obj_t *b = lv_event_get_target(e);
            int delta10 = (int)(intptr_t)lv_obj_get_user_data(b);
        if (s_autopilot_mode == 0x0100) {  // WIND mode
            if (ap_target_wind <= -999.0f) ap_target_wind = s_wind_ang;  // Fallback
            float step = (float)delta10 / 10.0f;
            ap_target_wind += step;
            while (ap_target_wind >  180.0f) ap_target_wind -= 360.0f;
            while (ap_target_wind < -180.0f) ap_target_wind += 360.0f;

            // cmd HIER berechnen, bevor ap_send_key aufgerufen wird:
        uint16_t cmd = (delta10 < 0)
            ? (abs(delta10) >= 100 ? AP_KEY_MINUS_10 : AP_KEY_MINUS_1)
            : (abs(delta10) >= 100 ? AP_KEY_PLUS_10  : AP_KEY_PLUS_1);
            ap_send_key(cmd);
        }

       }, LV_EVENT_CLICKED, NULL);
    }
 
    // ── Tack-Buttons ──────────────────────────────────────────────────────────
    by = 430;
    lv_obj_t *tp = lv_btn_create(scr);
    lv_obj_set_size(tp, 225, 45);
    lv_obj_set_pos(tp, 10, by);
    lv_obj_set_style_bg_color(tp, lv_color_hex(0x5C1A1A), 0);
    lv_obj_set_style_radius(tp, 8, 0);
    lv_obj_set_style_border_width(tp, 0, 0);
    lv_obj_t *tpl = lv_label_create(tp);
    lv_label_set_text(tpl, "TACK PORT");
    lv_obj_set_style_text_font(tpl, &montserrat_36, 0);
    lv_obj_center(tpl);
    lv_obj_t *ts = lv_btn_create(scr);

        // RICHTIG – nach lv_obj_t *ts = lv_btn_create(scr); und lv_obj_center(tsl):
        lv_obj_add_event_cb(tp, [](lv_event_t *e){ ap_send_key(AP_KEY_TACK_PORT); }, LV_EVENT_CLICKED, NULL);
        lv_obj_add_event_cb(ts, [](lv_event_t *e){ ap_send_key(AP_KEY_TACK_STBD); }, LV_EVENT_CLICKED, NULL);

    lv_obj_set_size(ts, 225, 45);
    lv_obj_set_pos(ts, 245, by);
    lv_obj_set_style_bg_color(ts, lv_color_hex(0x1A3A1A), 0);
    lv_obj_set_style_radius(ts, 8, 0);
    lv_obj_set_style_border_width(ts, 0, 0);
    lv_obj_t *tsl = lv_label_create(ts);
    lv_label_set_text(tsl, "TACK STBD");
    lv_obj_set_style_text_font(tsl, &montserrat_36, 0);
    lv_obj_center(tsl);

    return scr;
}
// ═══════════════════════════════════════════════════════════════════════════════
// Home-Screen
// ═══════════════════════════════════════════════════════════════════════════════
static int depth_target = 1;
static int sog_target = 2;
static int stw_target = 3;
static int wind_target = 4;
static int hdg_analog_target = 5;
static int hdg_digital_target = 6;
static int pos_target = 7;
static int setup_target = 8;
static int autopilot_target = 9;

lv_obj_t* build_home_screen() {
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x080810), 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    

    lv_obj_t *title = lv_label_create(scr);
    lv_label_set_text(title, "Marine MFD");
    lv_obj_set_style_text_font(title, &montserrat_48, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0x0080FF), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 14);

    // DEPTH — jetzt halbe Breite
    lv_obj_t* depth_btn = lv_btn_create(scr);
    lv_obj_set_size(depth_btn, 100, 100);          // ← war 212
    lv_obj_set_pos(depth_btn, 14, 80);
    lv_obj_set_style_bg_color(depth_btn, lv_color_hex(0x007ACC), 0);
    lv_obj_set_style_radius(depth_btn, 14, 0);
    lv_obj_set_style_border_width(depth_btn, 0, 0);
    lv_obj_t* depth_lbl = lv_label_create(depth_btn);
    lv_label_set_text(depth_lbl, "DEPTH");
    lv_obj_set_style_text_font(depth_lbl, &lv_font_montserrat_24, 0);
    lv_obj_center(depth_lbl);
    lv_obj_set_user_data(depth_btn, (void*)(intptr_t)depth_target);
    lv_obj_add_event_cb(depth_btn, [](lv_event_t* e){
        int idx = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e));
        navigate_to(idx);
    }, LV_EVENT_CLICKED, NULL);

    // MULTI — neuer Button, rechts daneben
    lv_obj_t* multi_btn = lv_btn_create(scr);
    lv_obj_set_size(multi_btn, 100, 100);
    lv_obj_set_pos(multi_btn, 126, 80);           // 14+100+12=126
    lv_obj_set_style_bg_color(multi_btn, lv_color_hex(0x006655), 0);  // Dunkelgrün
    lv_obj_set_style_radius(multi_btn, 14, 0);
    lv_obj_set_style_border_width(multi_btn, 0, 0);
    lv_obj_t* multi_lbl_btn = lv_label_create(multi_btn);
    lv_label_set_text(multi_lbl_btn, "MULTI");
    lv_obj_set_style_text_font(multi_lbl_btn, &lv_font_montserrat_24, 0);
    lv_obj_center(multi_lbl_btn);
    lv_obj_set_user_data(multi_btn, (void*)(intptr_t)multi_target);
    lv_obj_add_event_cb(multi_btn, [](lv_event_t* e){
        int idx = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e));
        navigate_to(idx);
    }, LV_EVENT_CLICKED, NULL);

    int x_start = 254;
    int btn_w = 100;
    int spacing = 12;

    lv_obj_t *sog_btn = lv_btn_create(scr);
    lv_obj_set_size(sog_btn, btn_w, 100);
    lv_obj_set_pos(sog_btn, x_start, 80);
    lv_obj_set_style_bg_color(sog_btn, lv_color_hex(0x007ACC), 0);
    lv_obj_set_style_radius(sog_btn, 14, 0);
    lv_obj_set_style_border_width(sog_btn, 0, 0);
    lv_obj_t *sog_lbl = lv_label_create(sog_btn);
    lv_label_set_text(sog_lbl, "SOG");
    lv_obj_set_style_text_font(sog_lbl, &lv_font_montserrat_24, 0);
    lv_obj_center(sog_lbl);
    lv_obj_set_user_data(sog_btn, (void *)&sog_target);
    lv_obj_add_event_cb(sog_btn, [](lv_event_t *e) {
        int idx = *(int *)lv_obj_get_user_data(lv_event_get_target(e));
        navigate_to(idx);
    }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *stw_btn = lv_btn_create(scr);
    lv_obj_set_size(stw_btn, btn_w, 100);
    lv_obj_set_pos(stw_btn, x_start + btn_w + spacing, 80);
    lv_obj_set_style_bg_color(stw_btn, lv_color_hex(0x007ACC), 0);
    lv_obj_set_style_radius(stw_btn, 14, 0);
    lv_obj_set_style_border_width(stw_btn, 0, 0);
    lv_obj_t *stw_lbl = lv_label_create(stw_btn);
    lv_label_set_text(stw_lbl, "STW");
    lv_obj_set_style_text_font(stw_lbl, &lv_font_montserrat_24, 0);
    lv_obj_center(stw_lbl);
    lv_obj_set_user_data(stw_btn, (void *)&stw_target);
    lv_obj_add_event_cb(stw_btn, [](lv_event_t *e) {
        int idx = *(int *)lv_obj_get_user_data(lv_event_get_target(e));
        navigate_to(idx);
    }, LV_EVENT_CLICKED, NULL);

// LINKS: WIND
lv_obj_t *wind_btn = lv_btn_create(scr);
lv_obj_set_size(wind_btn, 100, 100);
lv_obj_set_pos(wind_btn, 14, 200);
lv_obj_set_style_bg_color(wind_btn, lv_color_hex(0x00AA55), 0);
lv_obj_set_style_radius(wind_btn, 14, 0);
lv_obj_set_style_border_width(wind_btn, 0, 0);
lv_obj_t *wind_lbl = lv_label_create(wind_btn);
lv_label_set_text(wind_lbl, "WIND");
lv_obj_set_style_text_font(wind_lbl, &lv_font_montserrat_24, 0);
lv_obj_center(wind_lbl);
lv_obj_set_user_data(wind_btn, (void *)&wind_target);
lv_obj_add_event_cb(wind_btn, [](lv_event_t *e) {
    int idx = *(int *)lv_obj_get_user_data(lv_event_get_target(e));
    navigate_to(idx);
}, LV_EVENT_CLICKED, NULL);

// MITTE: POS
lv_obj_t *pos_btn = lv_btn_create(scr);
lv_obj_set_size(pos_btn, 100, 100);
lv_obj_set_pos(pos_btn, 126, 200);
lv_obj_set_style_bg_color(pos_btn, lv_color_hex(0x880055), 0);
lv_obj_set_style_radius(pos_btn, 14, 0);
lv_obj_set_style_border_width(pos_btn, 0, 0);
lv_obj_t *pos_lbl = lv_label_create(pos_btn);
lv_label_set_text(pos_lbl, "POS");
lv_obj_set_style_text_font(pos_lbl, &lv_font_montserrat_24, 0);
lv_obj_center(pos_lbl);
lv_obj_set_user_data(pos_btn, (void *)&pos_target);
lv_obj_add_event_cb(pos_btn, [](lv_event_t *e) {
    int idx = *(int *)lv_obj_get_user_data(lv_event_get_target(e));
    navigate_to(idx);
}, LV_EVENT_CLICKED, NULL);

// UNTEN LINKS: AUTOPILOT (unter WIND + POS)
lv_obj_t *ap_btn = lv_btn_create(scr);
lv_obj_set_size(ap_btn, 212, 100);
lv_obj_set_pos(ap_btn, 14, 320);           // ← war (366, 200) → jetzt links unten
lv_obj_set_style_bg_color(ap_btn, lv_color_hex(0xB00000), 0);
lv_obj_set_style_bg_opa(ap_btn, LV_OPA_COVER, 0);
lv_obj_set_style_border_width(ap_btn, 0, 0);
lv_obj_set_style_radius(ap_btn, 14, 0);
lv_obj_t *ap_lbl = lv_label_create(ap_btn);
lv_label_set_text(ap_lbl, "AUTOPILOT");
lv_obj_set_style_text_font(ap_lbl, &lv_font_montserrat_24, 0);
lv_obj_set_style_text_color(ap_lbl, lv_color_hex(0xFFFFFF), 0);
lv_obj_center(ap_lbl);
lv_obj_set_user_data(ap_btn, (void *)&autopilot_target);
lv_obj_add_event_cb(ap_btn, [](lv_event_t *e) {
    int idx = *(int *)lv_obj_get_user_data(lv_event_get_target(e));
    navigate_to(idx);
}, LV_EVENT_CLICKED, NULL);


     // HDG A - Analoger Heading Screen
    lv_obj_t *hdg_a_btn = lv_btn_create(scr);
    lv_obj_set_size(hdg_a_btn, 100, 100);
    lv_obj_set_pos(hdg_a_btn, 254, 200);
    lv_obj_set_style_bg_color(hdg_a_btn, lv_color_hex(0x886600), 0);
    lv_obj_set_style_radius(hdg_a_btn, 14, 0);
    lv_obj_set_style_border_width(hdg_a_btn, 0, 0);
    lv_obj_t *hdg_a_lbl = lv_label_create(hdg_a_btn);
    lv_label_set_text(hdg_a_lbl, "HDG A");
    lv_obj_set_style_text_font(hdg_a_lbl, &lv_font_montserrat_24, 0);
    lv_obj_center(hdg_a_lbl);
    lv_obj_set_user_data(hdg_a_btn, (void *)&hdg_analog_target);
    lv_obj_add_event_cb(hdg_a_btn, [](lv_event_t *e) {
        int idx = *(int *)lv_obj_get_user_data(lv_event_get_target(e));
        navigate_to(idx);
    }, LV_EVENT_CLICKED, NULL);

    // HDG D - Digitaler Heading Screen
    lv_obj_t *hdg_d_btn = lv_btn_create(scr);
    lv_obj_set_size(hdg_d_btn, 100, 100);
    lv_obj_set_pos(hdg_d_btn, 366, 200);
    lv_obj_set_style_bg_color(hdg_d_btn, lv_color_hex(0x886600), 0);
    lv_obj_set_style_radius(hdg_d_btn, 14, 0);
    lv_obj_set_style_border_width(hdg_d_btn, 0, 0);
    lv_obj_t *hdg_d_lbl = lv_label_create(hdg_d_btn);
    lv_label_set_text(hdg_d_lbl, "HDG D");
    lv_obj_set_style_text_font(hdg_d_lbl, &lv_font_montserrat_24, 0);
    lv_obj_center(hdg_d_lbl);
    lv_obj_set_user_data(hdg_d_btn, (void *)&hdg_digital_target);
    lv_obj_add_event_cb(hdg_d_btn, [](lv_event_t *e) {
        int idx = *(int *)lv_obj_get_user_data(lv_event_get_target(e));
        navigate_to(idx);
    }, LV_EVENT_CLICKED, NULL);


 

    lv_obj_t *setup_btn = lv_btn_create(scr);
    lv_obj_set_size(setup_btn, 212, 100);
    lv_obj_set_pos(setup_btn, 254, 320);
    lv_obj_set_style_bg_color(setup_btn, lv_color_hex(0x333355), 0);
    lv_obj_set_style_radius(setup_btn, 14, 0);
    lv_obj_set_style_border_width(setup_btn, 0, 0);
    lv_obj_t *setup_lbl = lv_label_create(setup_btn);
    lv_label_set_text(setup_lbl, "SETUP");
    lv_obj_set_style_text_font(setup_lbl, &lv_font_montserrat_24, 0);
    lv_obj_center(setup_lbl);
    lv_obj_set_user_data(setup_btn, (void *)&setup_target);
    lv_obj_add_event_cb(setup_btn, [](lv_event_t *e) {
        int idx = *(int *)lv_obj_get_user_data(lv_event_get_target(e));
        navigate_to(idx);
    }, LV_EVENT_CLICKED, NULL);

    return scr;
}

// ═══════════════════════════════════════════════════════════════════════════════
// Setup-Screen
// ═══════════════════════════════════════════════════════════════════════════════
lv_obj_t* build_setup_screen() {
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x080810), 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    

    lv_obj_t *title = lv_label_create(scr);
    lv_label_set_text(title, "SETUP");
    lv_obj_set_style_text_font(title, &montserrat_48, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0x0080FF), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 20);

    lv_obj_t *lbl = lv_label_create(scr);
    lv_label_set_text(lbl, "Helligkeit");
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(lbl, lv_color_hex(0x888888), 0);
    lv_obj_align(lbl, LV_ALIGN_CENTER, 0, -90);
    slider_brightness = lv_slider_create(scr);


    lv_obj_set_width(slider_brightness, 420);
    lv_obj_set_height(slider_brightness, 30);
    lv_obj_align(slider_brightness, LV_ALIGN_CENTER, 0, -20);
    lv_slider_set_range(slider_brightness, 10, 100);
    lv_slider_set_value(slider_brightness, 100, LV_ANIM_OFF);
    lv_obj_add_event_cb(slider_brightness, brightness_event_cb, LV_EVENT_VALUE_CHANGED, NULL);

    label_brightness = lv_label_create(scr);
    lv_label_set_text(label_brightness, "100%");
    lv_obj_set_style_text_font(label_brightness, &montserrat_48, 0);
    lv_obj_set_style_text_color(label_brightness, lv_color_hex(0x00FFCC), 0);
    lv_obj_align(label_brightness, LV_ALIGN_CENTER, 0, 60);
    

    // ── Firmware-Version ──────────────────────────────────────────────────────────
        lv_obj_t *ver_lbl = lv_label_create(scr);
        lv_label_set_text(ver_lbl, "v" FW_VERSION " (" FW_DATE ")");
        lv_obj_set_style_text_font(ver_lbl, &lv_font_montserrat_24, 0);
        lv_obj_set_style_text_color(ver_lbl, lv_color_hex(0x446688), 0);
        lv_obj_set_width(ver_lbl, 460);                          // ← Fix: feste Breite
        lv_obj_set_style_text_align(ver_lbl, LV_TEXT_ALIGN_CENTER, 0);  // ← zentriert
        lv_obj_align(ver_lbl, LV_ALIGN_BOTTOM_MID, 0, -16);
    // ─────────────────────────────────────────────────────────────────────────────

    // ── Simulations-Buttons (AP-Test ohne Netzwerk) ──────────────────────────
    {
        lv_obj_t *sim_title = lv_label_create(scr);
        lv_label_set_text(sim_title, "AP Simulation");
        lv_obj_set_style_text_font(sim_title, &montserrat_18, 0);
        lv_obj_set_style_text_color(sim_title, lv_color_hex(0xAABBCC), 0);
        lv_obj_align(sim_title, LV_ALIGN_TOP_LEFT, 10, 300);

        // Basis-Farben: Index 0=STBY, 1=AUTO, 2=TRCK, 3=SIM OFF
        static const uint32_t sim_base_cols[4] = { 0x223344, 0x223344, 0x223344, 0x553333 };
        static const uint32_t sim_green        = 0x007700;

        const char*  labels[] = { "STBY", "AUTO", "TRCK", "SIM\nOFF" };
        const uint16_t vals[] = { 0x0000,  0x0040, 0x0180, 0xFFFF };
        static lv_obj_t* sim_btns[4];  // Pointer global im Block merken

        for (int i = 0; i < 4; i++) {
            lv_obj_t *btn = lv_btn_create(scr);
            sim_btns[i] = btn;
            lv_obj_set_size(btn, 100, 50);
            lv_obj_set_pos(btn, 10 + i * 112, 325);
            // SIM OFF startet grün (Sim ist aus = SIM OFF aktiv)
            lv_obj_set_style_bg_color(btn, lv_color_hex(i == 3 ? sim_green : sim_base_cols[i]), 0);
            lv_obj_set_style_radius(btn, 8, 0);
            lv_obj_set_style_border_width(btn, 0, 0);
            lv_obj_t *l = lv_label_create(btn);
            lv_label_set_text(l, labels[i]);
            lv_obj_set_style_text_font(l, &montserrat_18, 0);
            lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_center(l);
            lv_obj_set_user_data(btn, (void*)(uintptr_t)vals[i]);
            lv_obj_add_event_cb(btn, [](lv_event_t *e) {
                uint16_t mode = (uint16_t)(uintptr_t)lv_obj_get_user_data(lv_event_get_target(e));
                // Alle 4 Buttons auf Grundfarbe zurücksetzen
                for (int j = 0; j < 4; j++) {
                   if (sim_btns[j]) {
                        lv_obj_set_style_bg_color(sim_btns[j], lv_color_hex(sim_base_cols[j]), 0);
                        lv_obj_invalidate(sim_btns[j]);  // ← Fix
                    }
                }
                // Gedrückten Button grün markieren
                    lv_obj_set_style_bg_color(lv_event_get_target(e), lv_color_hex(sim_green), 0);
                    lv_obj_invalidate(lv_event_get_target(e));  // ← Fix
                // Inhibit TX before changing simulation state.
                sim_tx_inhibit.store(true);
                sim_epoch.fetch_add(1);
                sim_mode_active = mode != 0xFFFF;
                sim_pilot_mode = sim_mode_active ? mode : -1;
                sim_tx_inhibit.store(sim_mode_active);
                ap_target_hdg=-1.0f; ap_target_wind=-999.0f;
                refresh_gui_snapshot();
                refresh_requested=true;
            }, LV_EVENT_CLICKED, NULL);
        }
    }
    // ─────────────────────────────────────────────────────────────────────────
    return scr;
}
// ═══════════════════════════════════════════════════════════════════════════════
// MULTI-Screen
// ═══════════════════════════════════════════════════════════════════════════════
lv_obj_t* build_multi_screen() {
    lv_obj_t* scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x080810), 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    

    lv_obj_t* title = lv_label_create(scr);
    lv_label_set_text(title, "INSTRUMENTS");
    lv_obj_set_style_text_font(title, &montserrat_48, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0x0080FF), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 8);

    struct TileInfo { const char* lbl; const char* unit; int idx; };
    TileInfo tiles[6] = {
        {"SOG",   "kn",  0},
        {"HDG",   "\xc2\xb0",  1},   // °
        {"AWS",   "kn",  2},
        {"AWA",   "\xc2\xb0",  3},
        {"DEPTH", "m",   4},
        {"TWS",   "kn",  5},
    };

    const int TW = 226, TH = 130, GAP = 8, X0 = 10, Y0 = 55;

    for (int i = 0; i < 6; i++) {
        int col = i % 2, row = i / 2;
        int tx = X0 + col * (TW + GAP);
        int ty = Y0 + row * (TH + GAP);

        lv_obj_t* tile = lv_obj_create(scr);
        lv_obj_set_size(tile, TW, TH);
        lv_obj_set_pos(tile, tx, ty);
        lv_obj_set_style_bg_color(tile, lv_color_hex(0x0D1525), 0);
        lv_obj_set_style_border_color(tile, lv_color_hex(0x1E2E50), 0);
        lv_obj_set_style_border_width(tile, 2, 0);
        lv_obj_set_style_radius(tile, 12, 0);
        lv_obj_clear_flag(tile, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_pad_all(tile, 0, 0);

        // Kürzel oben links
        lv_obj_t* name = lv_label_create(tile);
        lv_label_set_text(name, tiles[i].lbl);
        lv_obj_set_style_text_font(name, &montserrat_18, 0);
        lv_obj_set_style_text_color(name, lv_color_hex(0x6677AA), 0);
        lv_obj_align(name, LV_ALIGN_TOP_LEFT, 10, 7);

        // Einheit unten rechts
        lv_obj_t* unit = lv_label_create(tile);
        lv_label_set_text(unit, tiles[i].unit);
        lv_obj_set_style_text_font(unit, &montserrat_18, 0);
        lv_obj_set_style_text_color(unit, lv_color_hex(0x6677AA), 0);
        lv_obj_align(unit, LV_ALIGN_BOTTOM_RIGHT, -10, -7);
        if(i==3)multi_awa_unit_lbl=unit;
        if(i==1){
            multi_hdg_unit_lbl=unit;
            lv_obj_set_style_text_font(unit,&lv_font_montserrat_24,0);
            lv_obj_set_style_text_color(unit,lv_color_hex(0xB8C7D6),0);
        }

        // Großer Wert
        multi_lbl[i] = lv_label_create(tile);
        lv_label_set_text(multi_lbl[i], "---");
        lv_obj_set_style_text_font(multi_lbl[i], &montserrat_72, 0);
        lv_obj_set_style_text_color(multi_lbl[i], lv_color_hex(0x00FFCC), 0);
        lv_obj_set_width(multi_lbl[i], TW - 16);
        lv_obj_set_style_text_align(multi_lbl[i], LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_align(multi_lbl[i], LV_ALIGN_BOTTOM_MID, -8, -24);
    }

    return scr;
}

// ═══════════════════════════════════════════════════════════════════════════════
// Instrument-Screen
// ═══════════════════════════════════════════════════════════════════════════════
lv_obj_t* build_instrument_screen(int idx, const char *title, const char *unit, const char *sub_init) {
   
   
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x0A0A14), 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    

    lv_obj_t *t = lv_label_create(scr);
    lv_label_set_text(t, title);
    lv_obj_set_style_text_font(t, &montserrat_48, 0);
    lv_obj_set_style_text_color(t, lv_color_hex(0xCCCCCC), 0);
    lv_obj_align(t, LV_ALIGN_TOP_LEFT, 12, 10);

    lbl_main[idx] = lv_label_create(scr);
    lv_label_set_text(lbl_main[idx], "---");

    // --- HIER DIE KORREKTUR (idx statt id) ---
    lv_obj_set_style_border_width(lbl_main[idx], 0, 0); 
    lv_obj_set_style_pad_all(lbl_main[idx], 0, 0);      
    lv_obj_set_style_bg_opa(lbl_main[idx], 0, 0);       
    lv_obj_clear_flag(lbl_main[idx], LV_OBJ_FLAG_SCROLLABLE);
    // -----------------------------------------

    lv_obj_set_style_text_font(lbl_main[idx], &montserrat_240_bold_numeric, 0);
    lv_obj_set_style_text_color(lbl_main[idx], lv_color_hex(0x00FFCC), 0);
    lv_obj_set_width(lbl_main[idx], 480);
    lv_obj_set_style_text_align(lbl_main[idx], LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(lbl_main[idx], LV_ALIGN_CENTER, 0, 0);

    lv_obj_t *u = lv_label_create(scr);
    lv_label_set_text(u, unit);
    lv_obj_set_style_text_font(u, &montserrat_48, 0);
    lv_obj_set_style_text_color(u, lv_color_hex(0xCCCCCC), 0);
    lv_obj_align(u, LV_ALIGN_BOTTOM_RIGHT, -12, -80);
    if(idx==6)hdg_digital_unit_lbl=u;

    lbl_sub[idx] = lv_label_create(scr);
    lv_label_set_text(lbl_sub[idx], sub_init);
    lv_obj_set_style_text_font(lbl_sub[idx], &montserrat_48, 0);
    lv_obj_set_style_text_color(lbl_sub[idx], lv_color_hex(0xCCCCCC), 0);
    lv_obj_align(lbl_sub[idx], LV_ALIGN_BOTTOM_LEFT, 12, -80);

    return scr;
}

// ═══════════════════════════════════════════════════════════════════════════════
// Wind Screen – Original Layout
// ═══════════════════════════════════════════════════════════════════════════════
lv_obj_t* build_wind_screen() {
    return wind_view.build(wind_mode_btn_cb, [](){return touch_tap_allowed;});
}

// ═══════════════════════════════════════════════════════════════════════════════
// HEADING ANALOG
// ═══════════════════════════════════════════════════════════════════════════════
void draw_compass_rose(lv_obj_t *canvas) {
    lv_canvas_fill_bg(canvas, lv_color_hex(0x001A33), LV_OPA_TRANSP);

    int cx = HDG_CENTER;
    int cy = HDG_CENTER;
    int r = HDG_RADIUS;

    lv_draw_arc_dsc_t arc_dsc;
    lv_draw_arc_dsc_init(&arc_dsc);

    // Äußerer Ring
    arc_dsc.color = lv_color_hex(0x445566);
    arc_dsc.width = 36;
    lv_canvas_draw_arc(canvas, cx, cy, r - 20, 0, 360, &arc_dsc);

    // Cyan Glow Ring
    arc_dsc.color = lv_color_hex(0x00CCFF);
    arc_dsc.width = 6;
    lv_canvas_draw_arc(canvas, cx, cy, r - 14, 0, 360, &arc_dsc);

    // Skalenstriche
    lv_draw_line_dsc_t line_dsc;
    lv_draw_line_dsc_init(&line_dsc);
    int r_outer_ticks = r - 20;

    for (int deg = 0; deg < 360; deg += 5) {
        bool label_pos = (deg % 30 == 0);
        bool ten_deg   = (deg % 10 == 0);
        int length = 0;

        if (label_pos) {
            line_dsc.color = lv_color_hex(0xFFFFFF);
            line_dsc.width = 8;
            length = 45;
        } else if (ten_deg) {
            line_dsc.color = lv_color_hex(0xFFFFFF);
            line_dsc.width = 4;
            length = 30;
        } else {
            line_dsc.color = lv_color_hex(0xFFFFFF);
            line_dsc.width = 1;
            length = 15;
        }

        float rad = deg * (float)M_PI / 180.0f; 
        lv_point_t pts[2];
        pts[0].x = cx + (int)(r_outer_ticks * sinf(rad));   // sin/cos tauschen!
        pts[0].y = cy - (int)(r_outer_ticks * cosf(rad));   // 0° → oben
        pts[1].x = cx + (int)((r_outer_ticks - length) * sinf(rad));
        pts[1].y = cy - (int)((r_outer_ticks - length) * cosf(rad));
        lv_canvas_draw_line(canvas, pts, 2, &line_dsc);
    }
}

void heading_anim_cb(lv_timer_t*) {
    if(lv_scr_act()!=screens[5])return;
    const auto sample=heading_sample();const uint32_t now=millis();
    const int degree=analog_heading_filter.step(sample,now,1.f/15.f);
    char buf[16];HeadingDisplay::referenceText(buf,sizeof(buf),"HDG",sample,now);
    set_label_if_changed(hdg_analog_ref_lbl,buf);
    if(degree==analog_heading_drawn)return;
    analog_heading_drawn=degree;
    if(degree<0){
        if(hdg_rose_img)lv_obj_add_flag(hdg_rose_img,LV_OBJ_FLAG_HIDDEN);
        for(int i=0;i<hdg_label_count;++i)lv_obj_add_flag(hdg_labels[i],LV_OBJ_FLAG_HIDDEN);
    }else{
        if(hdg_rose_img){lv_obj_clear_flag(hdg_rose_img,LV_OBJ_FLAG_HIDDEN);lv_img_set_angle(hdg_rose_img,int16_t((360-degree)%360*10));}
        // Same displayed angle used for the rose, its upright numbers and value.
        for(int i=0;i<hdg_label_count;++i){
            if(!hdg_labels[i])continue;lv_obj_clear_flag(hdg_labels[i],LV_OBJ_FLAG_HIDDEN);
            int r=hdg_label_is_dir[i]?HDG_RADIUS-110:HDG_RADIUS-90;
            const float rad=(hdg_label_base_angles[i]-degree)*float(M_PI)/180.f;
            int x=240+int(std::lround(r*sinf(rad))),y=665-int(std::lround(r*cosf(rad)));
            lv_obj_set_pos(hdg_labels[i],x-25,y-20);
        }
    }
    HeadingDisplay::number(buf,sizeof(buf),degree,true);set_label_if_changed(hdg_analog_val_lbl,buf);
}

lv_obj_t* build_heading_analog_screen() {
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x001A33), 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    

    // Same independently selectable instruments as the wind screen.
    // Preserve the analog page's navy background, blue borders and aqua digits.
    heading_aux.buildTiles(scr, [](){return touch_tap_allowed;},AuxTiles::Theme::Heading);

    // ─── Kompassrose (Canvas) ─────────────────────────────────
    hdg_rose_buf = (lv_color_t *)ps_malloc(
        LV_CANVAS_BUF_SIZE_TRUE_COLOR_ALPHA(HDG_ROSE_SIZE, HDG_ROSE_SIZE));
    if (!hdg_rose_buf) { Serial.println("ERROR: compass buf"); while(1); }

    hdg_rose_canvas = lv_canvas_create(scr);
    lv_canvas_set_buffer(hdg_rose_canvas, hdg_rose_buf,
        HDG_ROSE_SIZE, HDG_ROSE_SIZE, LV_IMG_CF_TRUE_COLOR_ALPHA);
    lv_canvas_fill_bg(hdg_rose_canvas, lv_color_hex(0x000000), LV_OPA_TRANSP);
    draw_compass_rose(hdg_rose_canvas);

    // Direkt den Canvas positionieren und als Rotations-Objekt verwenden
    // (wie im Original – kein separates lv_img_create!)
    int offset_x = (480 - HDG_ROSE_SIZE) / 2;   // = -135
    int offset_y = 300;
    lv_obj_set_pos(hdg_rose_canvas, offset_x, offset_y);
    lv_img_set_pivot(hdg_rose_canvas, HDG_CENTER, HDG_CENTER);
    lv_obj_clear_flag(hdg_rose_canvas, LV_OBJ_FLAG_CLICKABLE);

    // hdg_rose_img zeigt auf denselben Canvas (für heading_anim_cb)
    hdg_rose_img = hdg_rose_canvas;   // ← kein separates lv_img_create mehr!

    // ── lv_img_create und lv_img_set_src KOMPLETT LÖSCHEN ──
    // hdg_rose_img = lv_img_create(scr);          ← ENTFERNEN
    // lv_img_set_src(hdg_rose_img, hdg_rose_canvas); ← ENTFERNEN

    // ─── Labels (Gradzahlen und Himmelsrichtungen) ─────────────────
    hdg_label_count = 0;

    for (int deg = 0; deg < 360; deg += 30) {
        if (deg % 90 == 0) continue;  // Himmelsrichtungen separat
        hdg_labels[hdg_label_count] = lv_label_create(scr);
        lv_obj_set_style_text_font(hdg_labels[hdg_label_count], &montserrat_48, 0);
        lv_obj_set_style_text_color(hdg_labels[hdg_label_count], lv_color_hex(0xFFFFFF), 0);
        lv_label_set_text_fmt(hdg_labels[hdg_label_count], "%d", deg);
        hdg_label_base_angles[hdg_label_count] = (float)deg;
        hdg_label_is_dir[hdg_label_count] = false;
        hdg_label_count++;
    }

    const char* dirs[] = {"N", "E", "S", "W"};
    const float angles[] = {0, 90, 180, 270};
    lv_color_t dir_colors[] = {lv_color_hex(0xFF6600), lv_color_hex(0xFFD700),
                               lv_color_hex(0xFFD700), lv_color_hex(0xFFD700)};

    for (int i = 0; i < 4; i++) {
        hdg_labels[hdg_label_count] = lv_label_create(scr);
        lv_obj_set_style_text_font(hdg_labels[hdg_label_count], &montserrat_48, 0);
        lv_obj_set_style_text_color(hdg_labels[hdg_label_count], dir_colors[i], 0);
        lv_label_set_text(hdg_labels[hdg_label_count], dirs[i]);
        hdg_label_base_angles[hdg_label_count] = angles[i];
        hdg_label_is_dir[hdg_label_count] = true;
        hdg_label_count++;
    }

// ─── Digitale Heading-Anzeige, mittig zwischen Boxen und Zeiger ──────────────

    hdg_analog_val_lbl = lv_label_create(scr);
    lv_label_set_text(hdg_analog_val_lbl, "---");
    lv_obj_set_style_text_font(hdg_analog_val_lbl, &montserrat_120, 0);
    lv_obj_set_style_text_color(hdg_analog_val_lbl, lv_color_hex(0x00FFCC), 0);
    lv_obj_set_style_bg_opa(hdg_analog_val_lbl, LV_OPA_TRANSP, 0);
    lv_obj_set_width(hdg_analog_val_lbl, 400);      // 3 große Ziffern + Gradzeichen
    lv_obj_set_style_text_align(hdg_analog_val_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(hdg_analog_val_lbl, LV_ALIGN_TOP_MID, 0, 170);
    hdg_analog_ref_lbl=lv_label_create(scr);
    lv_label_set_text(hdg_analog_ref_lbl,"HDG -");
    lv_obj_set_style_text_font(hdg_analog_ref_lbl,&montserrat_18,0);
    lv_obj_set_style_text_color(hdg_analog_ref_lbl,lv_color_hex(0xB8C7D6),0);
    lv_obj_align(hdg_analog_ref_lbl,LV_ALIGN_TOP_MID,0,144);
    // Do not initially display an invented north orientation.
    lv_obj_add_flag(hdg_rose_img,LV_OBJ_FLAG_HIDDEN);
    for(int i=0;i<hdg_label_count;++i)lv_obj_add_flag(hdg_labels[i],LV_OBJ_FLAG_HIDDEN);

// ─── Fester Zeiger (Dreieck) ──────────────────────────────────── (war hier)

    // ─── Fester Zeiger (Dreieck) ───────────────────────────────────
    lv_color_t *needle_buf = (lv_color_t *)ps_malloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR_ALPHA(100, 100));
    if (needle_buf) {
        lv_obj_t *needle_canvas = lv_canvas_create(scr);
        lv_canvas_set_buffer(needle_canvas, needle_buf, 100, 100, LV_IMG_CF_TRUE_COLOR_ALPHA);
        lv_canvas_fill_bg(needle_canvas, lv_color_hex(0x000000), LV_OPA_TRANSP);
        lv_draw_rect_dsc_t rect_dsc;
        lv_draw_rect_dsc_init(&rect_dsc);
        rect_dsc.bg_color = (wind_mode == MODE_TWS_TWA)
                        ? lv_color_hex(0x0066FF)   // Blau = True Wind
                        : lv_color_hex(0xFF3300);  // Rot  = Apparent Wind
        rect_dsc.bg_opa = LV_OPA_COVER;

        lv_point_t pts[3] = {{50, 85}, {40, 10}, {60, 10}};
        lv_canvas_draw_polygon(needle_canvas, pts, 3, &rect_dsc);
        lv_obj_set_pos(needle_canvas, 190, 295);   // Position über der Rose
        lv_obj_clear_flag(needle_canvas, LV_OBJ_FLAG_CLICKABLE);
    }

    heading_aux.buildOverlay();
    return scr;
}
// ═══════════════════════════════════════════════════════════════════════════════
// Hilfsfunktionen für Formatierung
// ═══════════════════════════════════════════════════════════════════════════════
// War: float last  ← pass-by-value, Cache funktioniert NIE
// Fix: float& last ← pass-by-reference
static void fmt_val_cached(lv_obj_t* lbl, float val, float& last,
                            const char* fmt, float maxval) {
    if (!lbl) return;
    if (fabsf(val - last) < 0.05f) return;
    last = val;
    if (val < 0.0f) { lv_label_set_text(lbl, "---"); return; }
    if (val > maxval) { lv_label_set_text(lbl, "MAX"); return; }
    char buf[32];
    snprintf(buf, sizeof(buf), fmt, val);
    lv_label_set_text(lbl, buf);
}

void fmt_pos(lv_obj_t* lbl, double deg, bool is_lat) {
    if (!lbl) return;
    if (fabs(deg) > 180.0) { lv_label_set_text(lbl, "---"); return; }
    char dir = is_lat ? (deg >= 0 ? 'N' : 'S') : (deg >= 0 ? 'E' : 'W');
    double abs_deg = fabs(deg);   // ← NEU: Absolutwert verwenden
    int d = (int)abs_deg;
    double m = (abs_deg - d) * 60.0;
    char buf[32];
    snprintf(buf, sizeof(buf), "%d° %06.3f' %c", d, m, dir);
    lv_label_set_text(lbl, buf);
}

// ═══════════════════════════════════════════════════════════════════════════════
// Display-Update
// ═══════════════════════════════════════════════════════════════════════════════
// Avoid repeated allocation/invalidation when formatted values are unchanged.
static void set_label_if_changed(lv_obj_t *label, const char *value) {
    if (label && strcmp(lv_label_get_text(label),value)!=0)
        lv_label_set_text(label,value);
}

void update_displays() {
    // LVGL loop heartbeat is separate; only the active screen is refreshed.
    lv_obj_t *active=lv_scr_act();
    static float last_depth = -10000, last_stw = -10000, last_sog = -10000,
                 last_wtemp = -10000, last_rudder = -10000;

    // ── NMEA Bus Dot ─────────────────────────────────────────────────────────
    if (nmea_dot) {
        uint32_t age = s_last_msg_ms ? uint32_t(millis()-s_last_msg_ms) : UINT32_MAX;
        uint32_t rgb = !s_can_online ? 0xFF2200 :
            !s_last_msg_ms ? 0x444444 : age < 2000 ? 0x00CC44 :
            age < 10000 ? 0xFFAA00 : 0xFF2200;
        static uint32_t previous=0xFFFFFFFF;
        if (previous != rgb) {
            lv_obj_set_style_bg_color(nmea_dot, lv_color_hex(rgb), 0);
            previous=rgb;
        }
    }

    if (active == screens[1]) {
        // ── lbl_main[1]  DEPTH ───────────────────────────────────────────────────
        if (fabsf(s_depth - last_depth) > 0.05f) {
            last_depth = s_depth;
            if (s_depth < 0.0f) {
                set_label_if_changed(lbl_main[1], "---");
            } else {
                char buf[16];
                if (s_depth < 10.0f) snprintf(buf, sizeof(buf), "%.1f", s_depth);
                else                  snprintf(buf, sizeof(buf), "%.0f", s_depth);
                set_label_if_changed(lbl_main[1], buf);
            }
        }
        // ✅ Farbe IMMER aktualisieren — auch bei eingefrorenen Daten
        lv_obj_set_style_text_color(lbl_main[1], data_color(s_ts_depth), 0);

        // ── lbl_sub[1]  Wassertemperatur ─────────────────────────────────────────
        if (fabsf(s_water_temp - last_wtemp) > 0.1f) {
            last_wtemp = s_water_temp;
            if (s_ts_wtemp == 0 || s_water_temp < -100.0f) {
                set_label_if_changed(lbl_sub[1], "---");
            } else {
                char buf[24];
                snprintf(buf, sizeof(buf), "%.1f\xc2\xb0""C", s_water_temp);   // °C UTF-8
                set_label_if_changed(lbl_sub[1], buf);
            }
        }
    }

    if (active == screens[2]) {
        // ── lbl_main[2]  SOG ─────────────────────────────────────────────────────
        fmt_val_cached(lbl_main[2], s_sog, last_sog);
        lv_obj_set_style_text_color(lbl_main[2], data_color(s_ts_sog), 0);

        // ── lbl_sub[2]  STW-Anzeige auf SOG-Screen ───────────────────────────────
        if (lbl_sub[2]) {
            static float last_stw_for_sog = -99.0f;
            if (fabsf(s_stw - last_stw_for_sog) > 0.05f) {
                last_stw_for_sog = s_stw;
                char buf[32];
                if (s_stw > 0) snprintf(buf, sizeof(buf), "STW %.1f kn", s_stw);
                else            strcpy(buf, "---");
                set_label_if_changed(lbl_sub[2], buf);
            }
        }
    }

    if (active == screens[3]) {
        // ── lbl_main[3]  STW ─────────────────────────────────────────────────────
        fmt_val_cached(lbl_main[3], s_stw, last_stw);
        lv_obj_set_style_text_color(lbl_main[3], data_color(s_ts_stw), 0);

        // ── lbl_sub[3]  SOG-Anzeige auf STW-Screen ───────────────────────────────
        if (lbl_sub[3]) {
            static float last_sog_for_stw = -99.0f;
            if (fabsf(s_sog - last_sog_for_stw) > 0.05f) {
                last_sog_for_stw = s_sog;
                char buf[32];
                if (s_sog > 0) snprintf(buf, sizeof(buf), "SOG %.1f kn", s_sog);
                else            strcpy(buf, "---");
                set_label_if_changed(lbl_sub[3], buf);
            }
        }
    }

    if (active==screens[4] || active==screens[5]) {
        // Display-only data from the same atomic GUI snapshot as the other
        // instruments. Expired/absent data is never substituted with zero.
        CombinedWind::AuxData aux;
        using Aux=CombinedWind::AuxField;
        const uint32_t now=millis();
        auto put=[&](Aux field,float value,uint32_t stamp){
            if(!s_can_online||!fresh(stamp,15000,now))return;
            const auto i=static_cast<unsigned>(field);
            aux.values[i]=value;
            if(!fresh(stamp,5000,now))aux.warningMask|=uint16_t(1u<<i);
        };
        put(Aux::SOG,s_sog,s_ts_sog);put(Aux::STW,s_stw,s_ts_stw);
        put(Aux::Depth,s_depth,s_ts_depth);put(Aux::Temp,s_water_temp,s_ts_wtemp);
        put(Aux::AWS,s_wind_spd,s_ts_wind);put(Aux::AWA,s_wind_ang,s_ts_wind);
        put(Aux::TWS,s_tws,s_ts_twind);put(Aux::TWA,s_twa,s_ts_twind);
        const auto heading=heading_sample();
        if(heading.valid(now)){
            aux.values[static_cast<unsigned>(Aux::HDG)]=heading.degrees;
            aux.headingRef=heading.reference;
        }
        if(active==screens[4]){
            wind_view.setAux(aux);
            const bool isTrue=wind_mode==MODE_TWS_TWA;
            const bool valid=wind_data_usable(isTrue)&&wind_speed_initialized&&WindData::validSpeed(isTrue?s_tws:s_wind_spd);
            wind_view.setSpeed(valid?current_wspd_damped:-1.f,valid?wind_speed_color(wind_stamp(isTrue)):lv_color_hex(0x888C91));
        }else heading_aux.setData(aux);
    }

    if (active == screens[6]) {
        // ── HDG D Screen (idx 6): Kurs-Zahl ─────────────────────────────────────
        const auto sample=heading_sample();const uint32_t now=millis();
        char hdg[16];HeadingDisplay::number(hdg,sizeof(hdg),HeadingDisplay::shown(sample,now));
        set_label_if_changed(lbl_main[6],hdg);
        HeadingDisplay::referenceText(hdg,sizeof(hdg),"\xc2\xb0",sample,now);
        set_label_if_changed(hdg_digital_unit_lbl,hdg);
        lv_obj_set_style_text_color(lbl_main[6],data_color(s_ts_hdg,3000),0);

        // Autopilot-Status als Untertitel
        if (lbl_sub[6]) {
            static int last_mode_d = -2;
            if (s_autopilot_mode != last_mode_d) {
                last_mode_d = s_autopilot_mode;
                const char* mode_str = "---";
                lv_color_t  text_col = lv_color_hex(0xCCCCCC);
                switch (s_autopilot_mode) {
                    case 0x0000: mode_str = "STANDBY";  text_col = lv_color_hex(0xFF6666); break;
                    case 0x0040: mode_str = "HDG";      text_col = lv_color_hex(0x00FFCC); break;
                    case 0x0100: mode_str = "WIND";     text_col = lv_color_hex(0x0088CC); break;
                    case 0x0180: mode_str = "TRACK";    text_col = lv_color_hex(0x00FF88); break;
                    case 0x0181: mode_str = "WAYPOINT"; text_col = lv_color_hex(0x00CCFF); break;
                }
                lv_obj_set_style_text_font(lbl_sub[6], &montserrat_48, 0);
                set_label_if_changed(lbl_sub[6], mode_str);
                lv_obj_set_style_text_color(lbl_sub[6], text_col, 0);
            }
        }
    }

    if (active == screens[7]) {
        // ── POS Screen (idx 7): GPS-Koordinaten ─────────────────────────────────
        fmt_pos(lbl_main[7], s_lat, true);
        fmt_pos(lbl_sub[7],  s_lon, false);
    }

    if (active == screens[9]) {
        // ── Pilot Screen (idx 9) ─────────────────────────────────────────────────
        if (pilot_status_lbl) {
            lv_color_t col = ap_mode_color((uint16_t)s_autopilot_mode);

            const char* txt = (s_autopilot_mode == 0x0000) ? "STBY" : "N/A";
            if      (s_autopilot_mode == 0x0040)                                txt = "AUTO";
            else if (s_autopilot_mode == 0x0100)                                txt = "WIND";
            else if (s_autopilot_mode == 0x0180 || s_autopilot_mode == 0x0181) txt = "TRCK";

            set_label_if_changed(pilot_status_lbl, txt);
            lv_obj_set_style_text_color(pilot_status_lbl, lv_color_hex(0xFFFFFF), 0);

            if (pilot_statusbox) {
                lv_obj_set_style_bg_color(pilot_statusbox, col, 0);
                lv_obj_set_style_border_color(pilot_statusbox,
                    lv_color_mix(col, lv_color_hex(0xFFFFFF), 80), 0);
            }

            bool is_trck = (s_autopilot_mode == 0x0180 || s_autopilot_mode == 0x0181);

            if (pilot_hdg_lbl) {
                if (is_trck) {
                    // ── TRCK: "TRCK" groß zentriert oben, darunter WPT-Name + DTW/TTG ──
                    lv_obj_add_flag(pilot_hdg_lbl, LV_OBJ_FLAG_HIDDEN);
                    lv_obj_add_flag(pilot_hdg_ref_lbl,LV_OBJ_FLAG_HIDDEN);
                    // pilot_status_lbl zeigt "TRCK" – groß zentriert wie AUTO/STBY/WND
                    lv_obj_set_style_text_font(pilot_status_lbl, &montserrat_72, 0);
                    lv_obj_set_style_text_color(pilot_status_lbl, lv_color_hex(0xFFFFFF), 0);
                    lv_obj_clear_flag(pilot_status_lbl, LV_OBJ_FLAG_HIDDEN);
                    lv_obj_clear_flag(pilot_wpt_lbl,  LV_OBJ_FLAG_HIDDEN);
                    lv_obj_clear_flag(pilot_wpt_info, LV_OBJ_FLAG_HIDDEN);

                    update_track_labels(pilot_statusbox,pilot_status_lbl,pilot_wpt_lbl,pilot_wpt_info,s_track);

                } else {
                    // ── AUTO / WIND / STBY: großes Heading- oder Windwinkel-Label ──
                    lv_obj_clear_flag(pilot_hdg_lbl,  LV_OBJ_FLAG_HIDDEN);
                    lv_obj_clear_flag(pilot_status_lbl, LV_OBJ_FLAG_HIDDEN);
                    lv_obj_set_style_text_font(pilot_status_lbl, &montserrat_72, 0);
                    lv_obj_align(pilot_status_lbl, LV_ALIGN_TOP_MID, 0, 10);
                    lv_obj_add_flag(pilot_wpt_lbl,  LV_OBJ_FLAG_HIDDEN);
                    lv_obj_add_flag(pilot_wpt_info, LV_OBJ_FLAG_HIDDEN);

                    if (s_autopilot_mode == 0x0100) {
                        lv_obj_add_flag(pilot_hdg_ref_lbl,LV_OBJ_FLAG_HIDDEN);
                        // WIND mode: gesperrten AWA anzeigen
                        if (ap_locked_wind != 0.0f) {
                            char buf[16];
                            snprintf(buf, sizeof(buf), "%.0f\xc2\xb0", ap_locked_wind);
                            set_label_if_changed(pilot_hdg_lbl, buf);
                        } else {
                            set_label_if_changed(pilot_hdg_lbl, "---");
                        }
                    } else {
                        // AUTO / STBY: aktuelles Heading
                        const auto sample=heading_sample();const uint32_t now=millis();
                        char buf[16];HeadingDisplay::number(buf,sizeof(buf),s_autopilot_mode>=0?HeadingDisplay::shown(sample,now):-1);
                        set_label_if_changed(pilot_hdg_lbl,buf);
                        HeadingDisplay::referenceText(buf,sizeof(buf),"HDG",sample,now);
                        set_label_if_changed(pilot_hdg_ref_lbl,buf);
                        if(s_autopilot_mode>=0)lv_obj_clear_flag(pilot_hdg_ref_lbl,LV_OBJ_FLAG_HIDDEN);
                        else lv_obj_add_flag(pilot_hdg_ref_lbl,LV_OBJ_FLAG_HIDDEN);
                    }
                }
            }
        }
    }

    if (active == screens[10]) {
        // ── Multi-Instrument Screen (idx 10) ─────────────────────────────────────
        if (multi_lbl[0]) {
            char buf[16];

            // [0] SOG
            if (s_sog >= 0) snprintf(buf, sizeof(buf), "%.1f", s_sog); else strcpy(buf, "---");
            set_label_if_changed(multi_lbl[0], buf);
            lv_obj_set_style_text_color(multi_lbl[0], data_color(s_ts_sog), 0);

            // [1] HDG
            const auto sample=heading_sample();const uint32_t now=millis();
            HeadingDisplay::number(buf,sizeof(buf),HeadingDisplay::shown(sample,now));
            set_label_if_changed(multi_lbl[1],buf);
            HeadingDisplay::referenceText(buf,sizeof(buf),"\xc2\xb0",sample,now);
            set_label_if_changed(multi_hdg_unit_lbl,buf);
            lv_obj_set_style_text_color(multi_lbl[1], data_color(s_ts_hdg, 3000), 0);

            // [2] AWS
            if (wind_data_usable(false)&&WindData::validSpeed(s_wind_spd)) snprintf(buf, sizeof(buf), "%.1f", s_wind_spd);
            else                 strcpy(buf, "---");
            set_label_if_changed(multi_lbl[2], buf);
            lv_obj_set_style_text_color(multi_lbl[2], data_color(s_ts_wind), 0);

            // [3] AWA — intern 0..360, anzeigen als 0..180
            const bool awaValid=wind_data_usable(false)&&WindData::validAngle(s_wind_ang);
            const int awa=awaValid?HeadingDisplay::rounded(s_wind_ang):-1;
            if(awaValid)snprintf(buf,sizeof(buf),"%d",awa>180?360-awa:awa);
            else strcpy(buf,"---");
            set_label_if_changed(multi_lbl[3],buf);
            set_label_if_changed(multi_awa_unit_lbl,awa<0||awa==0||awa==180?"\xc2\xb0":awa>180?"\xc2\xb0 P":"\xc2\xb0 S");
            lv_obj_set_style_text_color(multi_lbl[3], data_color(s_ts_wind), 0);

            // [4] DEPTH
            if (s_depth >= 0) snprintf(buf, sizeof(buf), "%.1f", s_depth);
            else               strcpy(buf, "---");
            set_label_if_changed(multi_lbl[4], buf);
            lv_obj_set_style_text_color(multi_lbl[4], data_color(s_ts_depth), 0);

            // [5] TWS
            if (wind_data_usable(true)&&WindData::validSpeed(s_tws)) snprintf(buf, sizeof(buf), "%.1f", s_tws);
            else             strcpy(buf, "---");
            set_label_if_changed(multi_lbl[5], buf);
            lv_obj_set_style_text_color(multi_lbl[5], data_color(s_ts_twind), 0);
        }
    }


}
//===============================================================================
//          WATCHDOG GLOBAL

void watchdog_task(void* pv) {
    vTaskDelay(pdMS_TO_TICKS(30000));
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(5000));
        uint32_t guiBeat=wdg_lvgl_ms.load(), n2kBeat=wdg_nmea_ms.load();
        uint32_t now=millis();
        if (guiBeat && uint32_t(now-guiBeat)>15000) {
            Serial.println("[WDG] LVGL task stalled; restarting MFD");
            esp_restart();
        }
        if (n2kBeat && uint32_t(now-n2kBeat)>15000) {
            Serial.println("[WDG] NMEA task stalled; restarting MFD (no AP replay)");
            esp_restart();
        }
        // Never reboot just because the external NMEA network is silent.
        if (nmea_task_handle && uxTaskGetStackHighWaterMark(nmea_task_handle)<256)
            Serial.println("[WDG] NMEA stack below 256 bytes");
        if (ESP.getFreeHeap()<15000)
            Serial.printf("[WDG] Low heap %u bytes\n", unsigned(ESP.getFreeHeap()));
    }
}
// ═══════════════════════════════════════════════════════════════════════════════
// Setup & Loop
// ═══════════════════════════════════════════════════════════════════════════════
void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("\n=== Marine MFD v" FW_VERSION " ===");
    Serial.printf("[GUI] core=%d\n", xPortGetCoreID());

	gfx->begin();
    
    // --- DEINE BACKLIGHT LOGIK ---
    //gfx->setBacklight(true);
    ledcAttach(BL_PIN, BL_FREQ, BL_BITS);
    ledcWrite(BL_PIN, 255);
	
    Wire.begin(TP_SDA, TP_SCL);
    touch.begin();
    
    if (!lvgl_init()) {
        // No LVGL calls with a null draw buffer. Do not start CAN TX.
        for (;;) delay(1000);
    }

    // NMEA Status-Dot — liegt permanent über allen Screens
    nmea_dot = lv_obj_create(lv_layer_top());
    lv_obj_set_size(nmea_dot, 18, 18);
    lv_obj_align(nmea_dot, LV_ALIGN_TOP_RIGHT, -3, 3);
    lv_obj_set_style_radius(nmea_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(nmea_dot, 2, 0);
    lv_obj_set_style_border_color(nmea_dot, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_color(nmea_dot, lv_color_hex(0x444444), 0);
    lv_obj_clear_flag(nmea_dot, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    
    lv_timer_create(wind_needle_anim_cb,80,NULL); // small vector needle only
    lv_timer_create(wind_heading_anim_cb,200,NULL); // max 5 Hz rotating scale
    lv_timer_create(heading_anim_cb,     50, NULL);// war 30 

    screens[1] = build_instrument_screen(1, "DEPTH",   "m",   "---");
    screens[2] = build_instrument_screen(2, "SOG",     "kn",  "---");
    screens[3] = build_instrument_screen(3, "STW",     "kn",  "---");
    screens[4] = build_wind_screen();

    screens[5] = build_heading_analog_screen();

    screens[6] = build_instrument_screen(6, "HEADING", "\xc2\xb0 -", "---");
    // lbl_main[6] bleibt bei montserrat_240_bold_numeric — NICHTS überschreiben!
    lv_obj_align(lbl_main[6], LV_ALIGN_CENTER, 0, -20);          // leicht nach oben
    lv_obj_set_style_text_font(lbl_sub[6], &montserrat_48, 0);
    lv_obj_align(lbl_sub[6], LV_ALIGN_BOTTOM_LEFT, 12, -60);

       // POS Screen
    screens[7] = build_instrument_screen(7, "POS", "", "---");
    lv_obj_set_style_text_font(lbl_main[7], &montserrat_72, 0);   // Lat/Lon kleiner
    lv_obj_align(lbl_main[7], LV_ALIGN_CENTER, 0, -40);
    lv_obj_set_style_text_font(lbl_sub[7], &montserrat_72, 0);
    lv_obj_align(lbl_sub[7], LV_ALIGN_CENTER, 0, 40);

    screens[8] = build_setup_screen();
    screens[9] = build_pilot_screen();
    screens[10] = build_multi_screen();
    screens[0] = build_home_screen();



    lv_timer_create([](lv_timer_t*){ update_displays(); }, 750, NULL); // war 500
    navigate_to(0);
 
    nmea_send_queue = xQueueCreate(8, sizeof(NmeaSendMsg));
    nmea_snapshot_queue = xQueueCreate(1, sizeof(NmeaSnapshot));
    if (!nmea_send_queue || !nmea_snapshot_queue) {
        Serial.println("[N2K] queue allocation failed; CAN disabled");
        return;
    }
    if (xTaskCreatePinnedToCore(nmea_task, "NMEA2000", 12288, NULL, 5,
                               &nmea_task_handle, 0) != pdPASS) {
        Serial.println("[N2K] task creation failed; CAN disabled");
        return;
    }
    if (xTaskCreatePinnedToCore(watchdog_task, "WDG", 3072, NULL, 2,
                               NULL, 1) != pdPASS)
        Serial.println("[WDG] task creation failed");

}

void loop() {
    refresh_gui_snapshot();
    // Deferred Swipe-Navigation — MUSS vor lv_timer_handler() stehen!
    if (swipe_nav_pending != -1) {
        int8_t nav = swipe_nav_pending;
        swipe_nav_pending = -1;              // Flag sofort löschen
        if      (nav == -2) navigate_relative(-1);
        else if (nav == -3) navigate_relative(+1);
        else                navigate_to(nav);
    }
    const bool measureWind=screens[4] && lv_scr_act()==screens[4];
    const uint32_t handlerStarted=measureWind?micros():0;
    lv_timer_handler();
    if(measureWind)wind_perf.maxHandlerUs=std::max(wind_perf.maxHandlerUs,uint32_t(micros()-handlerStarted));
    if (refresh_requested) {
        refresh_requested=false;
        update_displays();
    }
    // One bounded diagnostic line per five seconds; no logging inside draw callbacks.
    static uint32_t lastWindLog=0;
    const uint32_t now=millis();
    if(uint32_t(now-lastWindLog)>=5000){
        if(wind_perf.flushes||wind_perf.rings)Serial.printf("[WINDUI] rings=%lu flushes=%lu pixels=%lu maxFlushUs=%lu maxHandlerUs=%lu\n",
            (unsigned long)wind_perf.rings,(unsigned long)wind_perf.flushes,(unsigned long)wind_perf.pixels,
            (unsigned long)wind_perf.maxFlushUs,(unsigned long)wind_perf.maxHandlerUs);
        wind_perf=WindPerf{};lastWindLog=now;
    }
    wdg_lvgl_ms.store(now);
    delay(5);
}
