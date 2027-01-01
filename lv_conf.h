#ifndef LV_CONF_H
#define LV_CONF_H

#include <stdint.h>

#define LV_COLOR_DEPTH          16
#define LV_COLOR_16_SWAP        0

/* Speicher aus PSRAM */
#define LV_MEM_CUSTOM           1
#define LV_MEM_CUSTOM_INCLUDE   <stdlib.h>
#define LV_MEM_CUSTOM_ALLOC     malloc
#define LV_MEM_CUSTOM_FREE      free
#define LV_MEM_CUSTOM_REALLOC   realloc

/* Ticker */
#define LV_TICK_CUSTOM          1
#define LV_TICK_CUSTOM_INCLUDE  <Arduino.h>
#define LV_TICK_CUSTOM_SYS_TIME_EXPR (millis())

/* Logging */
#define LV_USE_LOG              1
#define LV_LOG_LEVEL            LV_LOG_LEVEL_WARN
#define LV_LOG_PRINTF           1

/* Widgets – nur was wir brauchen, Rest explizit AUS */
#define LV_USE_LABEL            1
#define LV_USE_BTN              1
#define LV_USE_ARC              1
#define LV_USE_METER            1
#define LV_USE_CHART            1
#define LV_USE_IMG              1

/* Diese Widgets haben Abhängigkeiten untereinander –
   alle aus, wenn nicht benötigt */
#define LV_USE_TEXTAREA         0
#define LV_USE_KEYBOARD         0
#define LV_USE_SPINBOX          0   /* braucht TEXTAREA */
#define LV_USE_MSGBOX           0   /* braucht TEXTAREA + BTN */
#define LV_USE_SPINNER          0
#define LV_USE_CALENDAR         0
#define LV_USE_COLORWHEEL       0
#define LV_USE_IMGBTN           0
#define LV_USE_LIST             0
#define LV_USE_MENU             0
#define LV_USE_TABVIEW          0
#define LV_USE_TILEVIEW         0
#define LV_USE_WIN              0

/* Fonts */
#define LV_FONT_MONTSERRAT_14   1
#define LV_FONT_MONTSERRAT_24   1
#define LV_FONT_MONTSERRAT_48   1
#define LV_FONT_DEFAULT         &lv_font_montserrat_14

/* Theme */
#define LV_USE_THEME_DEFAULT    1
#define LV_THEME_DEFAULT_DARK   1

#endif /* LV_CONF_H */
