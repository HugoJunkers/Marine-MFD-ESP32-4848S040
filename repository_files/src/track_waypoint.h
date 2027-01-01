#pragma once
#include <stdint.h>
#include <N2kMsg.h>

// v0.6.2: Only the NMEA task owns this tracker. The GUI receives TrackView by
// value in the existing snapshot queue; no allocation or LVGL call in RX.
#ifndef TRACK_NAV_SOURCE
#define TRACK_NAV_SOURCE -1  // automatic; optionally pin plotter's CAN address (0..251)
#endif
static_assert(TRACK_NAV_SOURCE >= -1 && TRACK_NAV_SOURCE <= 251, "Invalid TRACK_NAV_SOURCE");

constexpr uint32_t TRACK_NAV_MAX_AGE_MS = 5000;
constexpr uint32_t TRACK_NO_ID = 0xffffffffu;
enum class TrackState : uint8_t { NoTarget, IdOnly, Named, SourceConflict, NameConflict };
struct TrackView {
    TrackState state = TrackState::NoTarget;
    uint8_t source = 255, otherSource = 255;
    uint32_t id = TRACK_NO_ID, updated = 0;
    float dtw = -1, ttg = -1; // nautical miles, minutes
    char name[64] = "---";
};
struct TrackStats {
    uint32_t nav = 0, routes = 0, lists = 0, malformed = 0;
    uint8_t lastNavSource = 255, lastListSource = 255;
};

class TrackWaypointTracker {
public:
    explicit TrackWaypointTracker(int source = TRACK_NAV_SOURCE) : selectedSource(source) {}
    void reset();
    void observe(const tN2kMsg& msg, uint32_t now);
    TrackView view(uint32_t now);
    TrackStats stats() const { return counters; }
private:
    struct Nav {
        bool used = false;
        uint8_t source = 255;
        uint32_t id = TRACK_NO_ID, updated = 0;
        double lat = 1000, lon = 1000;
        float dtw = -1, ttg = -1;
    };
    struct Entry {
        bool used = false;
        uint8_t source = 255;
        uint16_t db = 0, id = 0;
        double lat = 1000, lon = 1000;
        uint32_t seen = 0;
        char name[64]{};
    };
    static constexpr unsigned NAV_SLOTS = 8, NAME_SLOTS = 40;
    static constexpr uint32_t NAME_MAX_AGE_MS = 6u*60*60*1000;
    Nav navs[NAV_SLOTS]{};
    Entry entries[NAME_SLOTS]{};
    TrackStats counters{};
    int selectedSource;
    bool sourceOverflow = false;
    uint32_t overflowAt = 0;
    bool decodeList(const tN2kMsg& msg, uint32_t now, bool apply);
    void cache(const Entry& e, uint32_t now);
};
const char* trackStateName(TrackState state);
