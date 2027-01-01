# Readability update – v0.6.5

This version replaces the v0.6.4 wind page styling; there are no new pages
or changes to the control behaviour. Keep v0.6.4 as the rollback archive.

## Intended layout

The 450 px outer diameter and its centre (240,265) are unchanged. Existing
bold Montserrat 36 is used for degree labels instead of Montserrat 24;
cardinal directions use the existing bold 48 instead of 36. A 6 px black
outer border surrounds 14 px fixed red (port) and green (starboard) arcs.
The inner white disk diameter is 258 px instead of 280 px, leaving room
for the larger numbers. Large wind speed, SOG/depth, App/True switch and
lower trapezoid keep their prior positions and font sizes.

The nominal vector arrow grows from 25x28 to 42x42 px, with a dark outline.
Its radial base remains at 128 px; the tip radius changes from 153 to 170 px.
The arrow is drawn below the bearing labels and readouts, so the numbers
remain readable even if they meet. At the stern the bottom panel intentionally
occludes part of the rotating ring and wind arrow; the digital angle remains
visible. Holding a fixed radial position is more important than moving the
pointer inward at this angle. Larger glyphs are constrained off the outer
colour band; the tick-to-glyph gap is therefore not exactly identical at all
angles (3.61–17.00 px at the bounding boxes). No adjacent labels overlap.

## Hardware check (pilot disengaged)

1. Build/upload in the existing PlatformIO environment, confirm v0.6.5
   over UART and on the version page. No display configuration changes.
2. Compare the scale, arrow and colour bands in App and True modes, including
   in daylight and from the desired viewing distance. Check several headings
   and wind angles, particularly 90/270 and the lower masked sector.
3. Change heading across 000/359, change wind independently, and swipe rapidly
   between pages. Check reference M/T/? and the other heading pages as in
   v0.6.4. No automatic navigation or pilot action should result.
4. Observe the UART `[WINDUI]` and `[N2K]` lines over a longer interval than
   the previous flicker/artifact failure interval. The 5 Hz heading rate
   and 80 ms needle update timer are unchanged. Heading-only dirty pixels
   stayed at 181,362 in the host test; the maximum wind-only sweep flush
   grew from 19,270 to 21,070 pixels. These are counts, not measured hardware
   CPU/memory bandwidth. Check actual `maxHandlerUs`, `maxFlushUs`, N2K age,
   errors, queue losses and recovery counters, plus physical screen behaviour.
5. If any instability returns, retain logs and a photo/video and roll back
   to the separate v0.6.4 archive. Do not change RGB/PCLK/buffers blindly.

Host verification: `bash tests_host/run.sh`, `bash tests_host/run_display.sh`.
Build: `pio run -e esp32-s3-devkitc-1`. Actual results in BUILD_CHECK.md.
