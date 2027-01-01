# Hardware validation – v0.6.4

## Scope

The existing wind page is replaced, not duplicated. Same 480x480 panel,
450 px rose diameter, centre (240,265), top data boxes, large wind speed
and App/True button. Compass rose is heading-up: the bow/index stays at the
top, the compass numbers move as heading changes, the relative wind sectors
stay red on port and green on starboard. The wind arrow moves independently.
The lower trapezoid may cover rotating compass labels, by design. AWA/TWA
readouts show 000–180° with P/S where the side is defined (not at 0/180).
North is relative to the indicated native heading reference, not a COG marker.

## Heading reference and data validity

Receive PGN 127250 heading/reference/source and publish together in the
existing one-slot NMEA-to-GUI snapshot. Native M or T is displayed without
conversion, ? if the reference is unavailable/error; '-' if the heading is
not usable. The same angle/reference sample is used by all heading pages.
Explicit NA from the latest heading source, bus-offline or 3 s without a valid
heading clears the display. The compass ticks/labels disappear when invalid;
fixed wind sectors and usable wind measurements can remain. Snap the graphical
filter to a newly received source/reference and on entry; never interpolate
between magnetic and true headings. The existing latest-valid-heading-source
selection remains unchanged; a network with competing heading broadcasts may
require deliberate source selection in a future release. Do not mix the
reference of the navigation sensor with an unknown autopilot target reference.
Pilot AUTO/STBY shows actual HDG, WIND and TRACK do not display an HDG suffix.
No course conversion, new pilot command or automatic action is introduced.

## Bench test (pilot disengaged)

1. Save v0.6.3; build/upload v0.6.4 using the same PlatformIO environment.
2. Verify the wind page (App then True), HDG A, HDG D, Multi and STBY mode.
   Compare heading and reference with EV-1/plotter. If the plotter is changed
   from magnetic to true, verify that PGN 127250's actual reference also changes;
   a plotter display-setting change alone may not change the bus PGN.
3. Turn heading through 359/000/001 and other cardinals, with a different wind
   angle. Check that the wind pointer does not follow compass rotation. Switch
   App/True while stationary. Check 0/180 and both sides of the wind scale.
4. Observe with missing heading data (without issuing pilot commands). No north
   is fabricated and the heading field shows --- after 3 seconds. Check fresh
   heading recovery; after an explicit unavailable sample from the active sender
   it should clear at the next display refresh. Wind data ages independently.
5. Swipe quickly between all screens, then stay on the new wind page for
   15–30 minutes while heading varies. Use a longer test than the previous
   artifact/flicker interval. Compare N2K and WINDUI logs and inspect touch.

## UART diagnostics

One `[WINDUI] rings=... flushes=... pixels=... maxFlushUs=... maxHandlerUs=...`
line per 5 seconds containing activity on the wind page. `rings` counts actual
heading geometry changes (normally <=25 in 5 s; entry refresh can add one).
`pixels` counts all actual LVGL flush pixels on that page, including wind and
other fields. `maxFlushUs` is the maximum synchronous GFX copy duration;
`maxHandlerUs` is maximum measured `lv_timer_handler` duration on that page.
In the headless test, a heading update requested 181,362 pixels (78.7% of the
screen); a 5 Hz continuous rotation implies about 1.81 MB/s RGB565 writes
from these heading-only flushes, not total PSRAM bandwidth. Wind-needle tests
including quadrant jumps had at most 19,270 flushed pixels. At unchanged
heading, reference and readout, there is no scale redraw. Host timings and
pixels are not proof of ESP32 rendering speed or RGB DMA reliability.

As starting guidance, observe whether GUI handler times stay well below
200,000 us (heading interval), whether N2K rawAge/age remain close to the usual
baseline, and whether rxq/missed/overrun/TEC/REC and recovery remain healthy.
No universal threshold guarantees flicker-free RGB. If there are artifacts,
first reduce the new 5 Hz heading update rate to 2.5 Hz (timer 400 ms in main.cpp)
without changing pixel clock or DMA buffers; compare logs under the same load.
Report log lines and photos. The separate v0.6.3 archive is the rollback.

## Host checks

`bash tests_host/run.sh` and `bash tests_host/run_display.sh` run the native
CAN simulation, Track tests, old wind geometry regression, real LVGL combined
wind and actual application heading-display tests with PGN decoding and
snapshot copy. `pio run -e esp32-s3-devkitc-1` builds the target firmware.
The screenshot previews are rendered from the actual LVGL code, not LCD photos.
