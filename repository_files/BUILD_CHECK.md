# Build and verification result – v0.6.8 (2027-01-01)

**Full clean target build: SUCCESS**

- Pinned PlatformIO/Arduino-ESP32 and bundled libraries unchanged.
- Static RAM: **33,132 / 327,680 bytes** (10.1%).
  Application flash: **1,176,381 / 3,145,728 bytes** (37.4%).
  Compared to the v0.6.7 clean Git-export build: +48 static RAM bytes,
  +2,408 application flash bytes. No additional framebuffer, LVGL buffer,
  or rendering task. Runtime heap/PSRAM/DMA load not determined by build figures.
- Build from the staged v0.6.7 source with modified main.cpp,
  combined_wind.cpp and new wind_data.h. All other production source,
  LVGL/RGB settings, TWAI/Track implementations and library files unchanged.
  Existing pilot command helpers/callbacks untouched.

**Host verification: PASS**

- Actual LVGL: 360 heading angles, 360 wind angles, quarter-turn jumps and
  combined motion, plus menu overlay/dismissal: incremental and full repaint
  are pixel-identical. Changed-heading flush pixels 181,362 (unchanged).
  Max arrow-only sweep/jump dirty pixels = 30,698 (v0.6.7: 33,644).
- Real raster at 7 unobstructed cardinal/diagonal angles: red pixels start
  at radius 128.86–130.14 px, the dark arrow tip outline at 190.90–192.00 px;
  >=1,762 opaque red pixels per test. Inner circle unchanged. The 2 px
  outline makes the solid red tip slightly shorter than the outline.
- Vector test: 5,759 non-calm round trips through cardinal/diagonal and
  intermediate angles; explicit zero/cancellation and near-calm cases,
  signs, reference 2/4, no SOG fallback, direct/derived selection, source
  changes, unavailable fields, independent ages, skew and rollover.
- Actual application PGN 130306/128259/129026 parser and coherent snapshot;
  direct TWA/TWS received, distinct true/apparent ages, raw STW=0, missing
  STW, expired data, recovery, actual true-wind page/aux labels and calm.
  The visible glyph bounds for 045° are verified independently of the
  transparent font line box. Prior TWAI, waypoint, heading and touch
  regressions pass.

**Not verified:** the physical ESP32 RGB panel, actual runtime performance,
live EV-1 or wind-sensor/plotter traffic, compare to Raymarine i60/Axiom,
long-duration hardware flicker. Test with pilot disengaged; retain v0.6.7
for rollback. No physical autopilot behaviour is claimed.

---

# GitHub publication verification – v0.6.7 (2027-01-01)

**Full clean target build of the exact Git-staged sources: SUCCESS**

- The release overlay was applied to a fresh local clone of the public
  repository at commit `404adaea21e922cb4069ae495993e554b1fe6aa9`.
  Existing hardware photographs, root license, contributing guide, history
  and Git configuration remain intact. The obsolete copy_lv_conf.py was
  removed; all 637 vendored library files (including the restored upstream
  Arduino_GFX BSD license) are staged.
- Exported the local Git index into a separate empty directory and built
  with `pio run -e esp32-s3-devkitc-1 -j 4` using the pinned platform and
  four supplied libraries. This checks the source tree as it would arrive
  from Git, including normalised text line endings. No remote writes.
- **33,084 / 327,680 bytes** static RAM (10.1%),
  **1,173,973 / 3,145,728 bytes** application flash (37.3%). Successful
  ESP32-S3 firmware image creation. The original v0.6.7 build below was
  256 flash bytes smaller; exact reason for the small build-context
  difference was not traced. No application source changes were made
  for the publication package.
- Prior host-test results below still apply to this same application
  source. Long-duration physical display, CAN and EV-1 hardware tests
  remain pending.

---

# Build and verification result – v0.6.7 (2027-01-01)

**Full target build: SUCCESS**

- Command: `pio run -e esp32-s3-devkitc-1 -j 4`.
- Same board, pioarduino and bundled libraries as v0.6.6.
- Static RAM: **33,084 / 327,680 bytes** (10.1%); application flash:
  **1,173,717 / 3,145,728 bytes** (37.3%).
  Delta: +160 static RAM bytes, +9,908 application flash bytes.
  The numeric-only narrow bitmap contains 8,685 bytes of glyph data.
  Additional analog selection widgets/styles occupy dynamic LVGL heap
  at construction; link-time RAM is not the total runtime heap.
- No additional framebuffer, LVGL draw buffer or thread.

**Host verification: PASS**

- Existing native TWAI simulated receive/transmit/recovery, waypoint parser,
  track-display layout and original wind geometry tests.
- Geometry-aware font fit for all 360 heading numbers and every tenth
  from -100.0 to 1000.0, both fields on both pages; measured LVGL glyph
  metrics. Representative SOG 5.6, Depth 12.4, HDG 078° and TWA 062°
  use the 72 px font height, with a narrow face when needed.
- Blue index reaches y=0. Fixed outer sectors and their white/dark blue-grey
  marks remain independent of the heading; compass diameter 450 px.
- Complete 360° heading and wind-arrow sweeps, four quarter-turn jumps and
  combined updates: partial/full RGB565 frames match pixel-for-pixel.
  Changed heading flush unchanged at 181,362 pixels. Enlarged arrow has
  >=1,755 solid red pixels at 0/90/270 degrees vs >=722 in v0.6.6.
  Max needle sweep/jump flush 33,644 px vs 21,070 px before; larger dirty
  bounds are expected and may increase physical rendering time.
- Actual application pages with the real LVGL pointer input and the real
  PGN 127250 parser/snapshot: wind and analog selections independent,
  nine choices, menu dismissal, no drag-to-select or page/AP swipe
  while modal, normal swipe on closed fields, reference changes M/T/?,
  no stale heading, preserved analog live colour.
- Actual LVGL render preview included; not a photo of the physical LCD.
- Data parsing, CAN/AP/Track functions, display timing, buffer and library
  configuration unchanged, only visual/UI and touch modal guard changes.

**Not verified:** physical ESP32 RGB panel, runtime heap after the extra
LVGL widgets, live CAN timing and touch, long-duration flicker/artefacts.
Retain v0.6.6 for rollback and use TEST_V0.6.7.md.

---

# Build and verification result – v0.6.6

**Full target build: SUCCESS**

- Command: `pio run -e esp32-s3-devkitc-1 -j 4`.
- Same target configuration, pioarduino and bundled libraries as v0.6.5.
- PlatformIO: **32,924 / 327,680 bytes** static RAM (10.0%),
  **1,163,809 / 3,145,728 bytes** application flash (37.0%).
  Delta from v0.6.5: +112 bytes static RAM, +2,024 bytes flash.
  LVGL also allocates the extra widgets/styles and strings dynamically at
  screen construction, so link-time RAM is not total runtime heap usage.
  No additional image canvas, framebuffer, font file or LVGL draw buffer.
- Source archive excludes .pio cache, ELF and prebuilt binary.

**Host checks: PASS**

- Existing native TWAI transport, waypoint parser and track display tests.
- Real LVGL with supplied fonts and RGB565 480×40 draw buffer: all
  360 headings, 360 wind angles, large jumps and combined updates remain
  pixel-identical between partial and full repaint.
- Same 450 px diameter and common centre; bold bearing labels remain clear
  of both circle boundaries and their neighbours. 181,362 pixels per
  changed heading, no refresh for unchanged heading, and 21,070 max
  pixels flushed on the needle-only sweep (both unchanged from v0.6.5).
- Verified fixed forward red/green, aft grey and white sector marks with
  the compass unavailable; no dependence on rotating HDG.
- All nine choices, independent fields, reference changes M/T/?,
  signed relative wind and sea temperature, unavailable data, cancel,
  retention across screens, repeated open/close while compass is changing:
  menu redraws leave no residual pixels; object count stays constant.
- Integration test uses actual production touch callback, LVGL pointer
  hit testing and real PGN 127250 parser/snapshot. Closed tile swipe still
  generates page navigation, menu drag generates neither navigation nor
  choice, a menu-row tap selects, tapping through backdrop does not toggle
  App/True, changing screen dismisses list.
- Only combined_wind.cpp/h, main.cpp version/touch/GUI-only fields,
  tests and release documentation/previews changed relative to v0.6.5.
  No changes to CAN/AP/Track protocol code, libraries, timing or config.

**Not verified:** runtime heap on the ESP32, physical LCD flicker,
actual touch controller and live NMEA2000 performance. See TEST_V0.6.6.md.
The preview is an actual host-rendered LVGL image, not a photo.

---

# Build and verification result – v0.6.5

**Full target build: SUCCESS**

- Command: `pio run -e esp32-s3-devkitc-1 -j 4`.
- Same pioarduino 55.03.37 / Arduino ESP32 3.3.7, toolchain, board and
  supplied libraries as v0.6.4. Link and image creation succeeded.
- PlatformIO: **32,812 / 327,680 bytes** static RAM (10.0%),
  **1,161,785 / 3,145,728 bytes** application flash (36.9%).
  Change from v0.6.4: 0 static RAM bytes and +156 application flash bytes.
  No new image canvas, no LVGL draw-buffer changes.
- Source archive excludes .pio cache, ELF and prebuilt binary.

**Host checks: PASS**

- `tests_host/run.sh`: real application-header syntax check, simulated native
  TWAI receive/TX/recovery regression and actual NMEA waypoint parser tests.
- `tests_host/run_display.sh`: prior track and v0.6.3 wind regression; real
  combined-screen LVGL/RGB565 rendering with a 480x40 draw buffer.
- 360 heading angles: incremental dirty-band redraw exactly equals full
  repaint pixel by pixel; fixed nominal 450 px diameter and common centre.
  Heading-only flush 181,362 pixels per changed degree, unchanged from v0.6.4;
  0 when heading and reference/readout do not change.
- Bold 36/48 scale over 360 headings: no adjacent bounding-box overlap; all
  glyph ink bounding rectangles remain between radii 130.92 and 204.42 px
  (inner divider r129, outer colour band starts at r205). Distance from
  major tick endpoints to bounds 3.61–17.00 px; the additional clearance
  prevents broad glyph corners from crossing the colour band.
- 360 wind angles, four quadrant jumps and combined heading/wind updates:
  zero pixel differences between incremental and full repaint. Max 21,070
  pixels flushed on the needle sweep vs 19,270 in v0.6.4. Enlarged arrow has
  at least 722 opaque red pixels at 0/90/270 degrees in an unobstructed test.
- PGN 127250 parser/snapshot and all 5 heading view tests still pass.
- Compared to the v0.6.4 archive: only combined_wind.cpp/h, main.cpp version
  strings, new tests and release documentation/previews have changed.
  All CAN/AP/Track, timing, configuration and libraries are byte-identical.
- Preview is an actual headless LVGL render, not an LCD photograph.

**Not verified:** physical ESP32-S3 display and distance-reading conditions,
PSRAM/DMA contention and live CAN/touch operation. The larger needle and
font can change CPU rendering time; the stable timing and buffer settings
are retained. Check WINDUI and N2K logs on the real device.

---

# Build and verification result – v0.6.4

**Full target build: SUCCESS**

- Command: `pio run -e esp32-s3-devkitc-1 -j 4`.
- Same pioarduino 55.03.37 / Arduino ESP32 3.3.7, toolchain, board and
  supplied libraries as v0.6.3. Successful link and ESP32-S3 image creation.
- PlatformIO: **32,812 / 327,680 bytes** static RAM (10.0%),
  **1,161,629 / 3,145,728 bytes** application flash (36.9%).
  Relative to v0.6.3: +1,376 static RAM bytes and +3,772 application flash
  bytes. The old 80x80 RGB565+alpha wind-needle allocation (19,200 PSRAM
  bytes) is no longer needed; the new wind page allocates no image canvas.
  The existing 750x750 analog heading-page canvas is retained.
  Runtime heap/DMA/bandwidth consumption is not inferable from link figures.
- No .pio cache, ELF or prebuilt binary in the source archive.

**Host checks: PASS**

- `tests_host/run.sh`: real application-header syntax check, simulated native
  TWAI receive/TX/recovery regression, actual NMEA waypoint parser tests.
- `tests_host/run_display.sh`: prior track and v0.6.3 wind regression; new
  combined-screen real LVGL/RGB565 rendering with a 480x40 draw buffer.
- 360 heading angles: incremental dirty-band redraw exactly equals a full
  repaint pixel by pixel; fixed nominal 450 px diameter and round centre.
  Heading-only flush 181,362 pixels per changed degree, 0 when unchanged.
- 360 wind arrow angles and four quadrant jumps: zero differing pixels
  between incremental and full repaint. Max 19,270 flush pixels in this test.
  Relative wind angle and the compass are independent; unknown/stale data
  and wraparound are covered.
- Integration test compiles actual main.cpp with real NMEA2000 constructors
  and parser, snapshot queue copy and actual LVGL objects/fonts: M/T/?/NA,
  reference-only change, five heading screens, hidden reference in WIND/TRACK.
- Preview images are actual headless renders, not fabricated LCD photos.
- Compared to the v0.6.3 ZIP: display.cpp/h, n2k_twai.cpp/h, Track source,
  configuration files and existing Raymarine command helpers and control
  button callbacks unchanged byte-for-byte.

**Not verified:** physical ESP32-S3 display flicker, PSRAM/DMA contention,
actual EV-1/plotter message flow and touch reliability. New UART counters
help quantify these in hardware testing. See TEST_V0.6.4.md.

---

# Build and verification result – v0.6.3

**Full target build: SUCCESS**

- Command: `pio run -e esp32-s3-devkitc-1 -j 4`.
- Same toolchain, board and pinned library versions as v0.6.2 (below).
- Link and ESP32-S3 firmware image creation both succeeded.
- PlatformIO: **31,436 / 327,680 bytes** static RAM (9.6%),
  **1,157,857 / 3,145,728 bytes** application flash (36.8%).
  Compared with v0.6.2: no static RAM increase and 2,416 additional flash bytes.
  These are link-time figures, not total runtime heap or RGB DMA/PSRAM.
- Source package contains no build cache or prebuilt binary.

**Host checks: PASS**

- `bash tests_host/run.sh`: application syntax; TWAI regression; waypoint resolver.
- `bash tests_host/run_display.sh`: prior track display regression and new
  wind-rose geometry with real LVGL 8.4 / RGB565 at 480 × 480.
- Common centre (240, 265) and original 450 px diameter confirmed.
- Unobstructed scale: measured dark-pixel gap 6.00–7.07 px across all 11 labels.
- Actual rasterized red needle swept through all 360 integer-degree angles:
  visible tip radius 204.36–206.42 px (nominal geometric radius 208 px;
  solid-colour pixel threshold, antialiasing and integer rasterization).
- `images/history/WIND_ROSE_PREVIEW.png`: actual headless render of the complete wind page
  before/after, with the original bottom panel and other readouts retained.
  150° labels can be obscured intentionally.
- RGB and CAN transport files, PlatformIO configuration and LVGL config
  unchanged. No new runtime buffer or update loop.

**Not verified:** physical ESP32-S3 LCD behaviour, touch and CAN traffic.
A real device check is necessary, particularly the previous intermittent
flicker/artifact issue. See TEST_V0.6.3.md.

---

# Build and verification result – v0.6.2

**Full target build: SUCCESS**

- Command: `pio run -e esp32-s3-devkitc-1 -j 4`.
- pioarduino: 55.03.37 (commit a9fac0739db3490cf80bd06af22f72d0d7259768).
- Arduino ESP32: 3.3.7; bundled ESP-IDF commit 87912cd291.
- Xtensa: GCC 14.2.0+20251107.
- NMEA2000 4.24.1, TAMC_GT911 1.0.2, LVGL 8.4.0, Arduino_GFX 1.6.5.
- Board: ESP32-S3 devkitc-1, qio_opi, huge_app, 8 MB flash.
- Link and ESP32-S3 firmware image creation both succeeded.
- PlatformIO reported **31,436 / 327,680 bytes** static RAM (9.6%),
  **1,155,441 / 3,145,728 bytes** application flash (36.7%).
  v0.6.1 reported 27,172 bytes RAM and 1,150,357 bytes flash.
  The bounded waypoint cache and active source table are the main RAM increase.
  These link-time figures do not represent total runtime heap or RGB DMA/PSRAM.
- Firmware package contains source and dependencies, not the .pio build cache,
  ELF or standalone binary. Use PlatformIO to build/upload.

**Host checks: PASS**
- Existing main application syntax and native TWAI simulated transport
  regression (RX filter, TX results, no replay, bus-off and TX timeout recovery,
  healthy idle bus).
- Waypoint resolver using actual supplied NMEA2000 library constructors
  and parser: lists before/after NAV, origin/active/lookahead, target changes,
  ID fallback, source and DB conflicts, mismatched coordinates, large ID
  resolution by position, malformed lists, missing/NA values, Unicode LAU,
  TTL/rollover/reset, long legs, correct TTG.
- Real LVGL headless layout at 480x480: status box content 422 x 177 px.
  Verified title, name and info all fit inside it, without overlap/wrap.
  Actual font metrics: TARIFA kept at 48; Muelle de la Marina fits in 36;
  30 wide W characters become WWWWWWWWW... at 36. Tested named, missing
  target, numeric ID and both conflict displays.
- Compared against the original v0.6.1 ZIP: display.cpp/h, n2k_twai.cpp/h,
  platformio.ini, both active LVGL configuration headers and all 636 existing
  library files unchanged byte-for-byte. The existing ap_send_key,
  ap_set_mode, ap_set_course helper functions are unchanged.

**Not verified:** physical ESP32-S3 LCD operation and flicker, live CAN
traffic from the user's EV-1/plotter, actual PGN timings and ID conventions
on that network, acceptance/execution of Track by the EV-1, rudder motion.
The NMEA parser and screen geometry are verified, but a real-network
test remains necessary. See TEST_V0.6.2.md.
