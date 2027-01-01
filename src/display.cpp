#include "display.h"

// ST7701 init sequence for GUITION ESP32-4848S040 panel
static const uint8_t st7701_type4848C080_init_operations[] = {
BEGIN_WRITE,
WRITE_COMMAND_8, 0xFF,
WRITE_BYTES, 5, 0x77, 0x01, 0x00, 0x00, 0x10,

WRITE_C8_D16, 0xC0, 0x3B, 0x00,
WRITE_C8_D16, 0xC1, 0x0D, 0x02,
WRITE_C8_D16, 0xC2, 0x31, 0x05,
WRITE_C8_D8,  0xCD, 0x00,

WRITE_COMMAND_8, 0xB0,
WRITE_BYTES, 16,
0x00, 0x11, 0x18, 0x0E,
0x11, 0x06, 0x07, 0x08,
0x07, 0x22, 0x04, 0x12,
0x0F, 0xAA, 0x31, 0x18,

WRITE_COMMAND_8, 0xB1,
WRITE_BYTES, 16,
0x00, 0x11, 0x19, 0x0E,
0x12, 0x07, 0x08, 0x08,
0x08, 0x22, 0x04, 0x11,
0x11, 0xA9, 0x32, 0x18,

WRITE_COMMAND_8, 0xFF,
WRITE_BYTES, 5, 0x77, 0x01, 0x00, 0x00, 0x11,

WRITE_C8_D8, 0xB0, 0x60,
WRITE_C8_D8, 0xB1, 0x32,
WRITE_C8_D8, 0xB2, 0x07,
WRITE_C8_D8, 0xB3, 0x80,
WRITE_C8_D8, 0xB5, 0x49,
WRITE_C8_D8, 0xB7, 0x85,
WRITE_C8_D8, 0xB8, 0x21,
WRITE_C8_D8, 0xC1, 0x78,
WRITE_C8_D8, 0xC2, 0x78,

WRITE_COMMAND_8, 0xE0,
WRITE_BYTES, 3, 0x00, 0x1B, 0x02,

WRITE_COMMAND_8, 0xE1,
WRITE_BYTES, 11,
0x08, 0xA0, 0x00, 0x00,
0x07, 0xA0, 0x00, 0x00,
0x00, 0x44, 0x44,

WRITE_COMMAND_8, 0xE2,
WRITE_BYTES, 12,
0x11, 0x11, 0x44, 0x44,
0xED, 0xA0, 0x00, 0x00,
0xEC, 0xA0, 0x00, 0x00,

WRITE_COMMAND_8, 0xE3,
WRITE_BYTES, 4, 0x00, 0x00, 0x11, 0x11,

WRITE_C8_D16, 0xE4, 0x44, 0x44,

WRITE_COMMAND_8, 0xE5,
WRITE_BYTES, 16,
0x0A, 0xE9, 0xD8, 0xA0,
0x0C, 0xEB, 0xD8, 0xA0,
0x0E, 0xED, 0xD8, 0xA0,
0x10, 0xEF, 0xD8, 0xA0,

WRITE_COMMAND_8, 0xE6,
WRITE_BYTES, 4, 0x00, 0x00, 0x11, 0x11,

WRITE_C8_D16, 0xE7, 0x44, 0x44,

WRITE_COMMAND_8, 0xE8,
WRITE_BYTES, 16,
0x09, 0xE8, 0xD8, 0xA0,
0x0B, 0xEA, 0xD8, 0xA0,
0x0D, 0xEC, 0xD8, 0xA0,
0x0F, 0xEE, 0xD8, 0xA0,

WRITE_COMMAND_8, 0xEB,
WRITE_BYTES, 7,
0x02, 0x00, 0xE4, 0xE4,
0x88, 0x00, 0x40,

WRITE_C8_D16, 0xEC, 0x3C, 0x00,

WRITE_COMMAND_8, 0xED,
WRITE_BYTES, 16,
0xAB, 0x89, 0x76, 0x54,
0x02, 0xFF, 0xFF, 0xFF,
0xFF, 0xFF, 0xFF, 0x20,
0x45, 0x67, 0x98, 0xBA,

WRITE_COMMAND_8, 0xFF,
WRITE_BYTES, 5, 0x77, 0x01, 0x00, 0x00, 0x13,

WRITE_C8_D8, 0xE5, 0xE4,

WRITE_COMMAND_8, 0xFF,
WRITE_BYTES, 5, 0x77, 0x01, 0x00, 0x00, 0x00,

WRITE_C8_D8, 0x3A, 0x60,

DELAY, 10,
WRITE_COMMAND_8, 0x11,
END_WRITE,

DELAY, 120,

BEGIN_WRITE,
WRITE_COMMAND_8, 0x29,
END_WRITE
};

Arduino_DataBus *bus = new Arduino_SWSPI(
    GFX_NOT_DEFINED /* DC */, 39 /* CS */,
    48 /* SCK */, 47 /* MOSI */, GFX_NOT_DEFINED /* MISO */);

   
	
	/* etwas besseres timing*/
	// Arduino_ESP32RGBPanel *rgbpanel = new Arduino_ESP32RGBPanel(
	//    /* DE */ 18, /* VSYNC */ 17, /* HSYNC */ 16, /* PCLK */ 21,
	//   /* R0 */ 11, /* R1 */ 12, /* R2 */ 13, /* R3 */ 14, /* R4 */ 0,
	//    /* G0 */ 8, /* G1 */ 20, /* G2 */ 3, /* G3 */ 46, /* G4 */ 9, /* G5 */ 10,
	//    /* B0 */ 4, /* B1 */ 5, /* B2 */ 6, /* B3 */ 7, /* B4 */ 15,
	//    /* hsync_polarity */ 1,
	//    /* hsync_front_porch */ 80,   // Geändert
	//    /* hsync_pulse_width */ 8,
	//    /* hsync_back_porch */ 80,
	//    /* vsync_polarity */ 1,
	//    /* vsync_front_porch */ 18,   // Geändert
	//    /* vsync_pulse_width */ 2,    // (vsync_len laut Forum oft 2, 8 ist aber ein typischer Wert und sollte erstmal bleiben)
	//    /* vsync_back_porch */ 30,    // Geändert
	//    /* PCLK */ 20000
	// );

	Arduino_ESP32RGBPanel *rgbpanel = new Arduino_ESP32RGBPanel(
    18, 17, 16, 21,       // DE, VSYNC, HSYNC, PCLK

    11, 12, 13, 14, 0,   // Rot
    8, 20, 3, 46, 9, 10, // Gruen
    4, 5, 6, 7, 15,      // Blau

    1, 10, 8, 50,        // HSYNC
    1, 10, 8, 20,        // VSYNC

    0,                   // PCLK Active Negative
    12000000,            // Pixelclock 12 MHz
    false,               // Big Endian
    0,                   // DE Idle High
    0,                   // PCLK Idle High

    20 * 480             // Bounce Buffer
);

    
Arduino_4848_Display *gfx = new Arduino_4848_Display(
    480, 480, rgbpanel, 0, false,
    bus, GFX_NOT_DEFINED,
    st7701_type4848C080_init_operations,
    sizeof(st7701_type4848C080_init_operations));

// ── Backlight ─────────────────────────────────────────────────
// GPIO38 wird ausschließlich von main.cpp per LEDC gesteuert.
// display.cpp verwaltet nur das Flag, kein analogWrite/digitalWrite.
#define DISPLAY_BACKLIGHT_PIN 38

void Arduino_4848_Display::begin() {
    Arduino_RGB_Display::begin();
    // pinMode NICHT hier – LEDC in main.cpp übernimmt GPIO38
    blON = false;
}


void Arduino_4848_Display::setBacklight(bool on) {
    blON = on;   // nur Flag – kein GPIO-Zugriff hier
}

void Arduino_4848_Display::setBrightness(uint8_t value) {
    _brightness = value;
}

bool Arduino_4848_Display::isBacklightOn() {
    return blON;
}
