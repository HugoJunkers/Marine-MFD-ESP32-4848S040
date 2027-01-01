# Marine MFD – changelog

## 0.6.8 – Concentric curved wind pointer and correct true wind

- Wind pointer retains its approximately 64×63 px visible shape and the 450 px dial.
  Move it radially outward to meet the unchanged inner circle (r129);
  its tip is r192. Paint the existing circular disk and border over the
  triangle base, creating a matching curved cutout in both App/True modes
  without an extra drawing mask, canvas or framebuffer. Bearings and the
  bottom trapezoid retain foreground priority.
- Separate PGN 130306 reference 2 (apparent) and reference 4 (true water).
  References 0/1/3 are ground-referenced and must not replace water-relative
  sailing wind. The older numeric ref==2 True branch was unreachable.
- Prefer complete, fresh true-water data already on the network; otherwise
  compute from the measured AWS/AWA and PGN 128259 STW, including exactly
  0 kn. Never silently substitute SOG. The wind-from vector is
  x=AWS*cos(AWA)-STW, y=AWS*sin(AWA), TWS=hypot(x,y),
  TWA=atan2(y,x). If no applicable data is available, show "---".
- Separate source, validity and age for apparent, true-water and STW
  samples. Older coherent values are amber after 5 s, unavailable at 15 s;
  do not combine inputs with more than 3 s age difference. Computed age
  follows the oldest input. Treat speed/angle unavailable independently,
  reject malformed/truncated PGNs and reserved numeric fields, and hide the
  direction below 0.05 kn. Preserve zero STW and both port/starboard signs.
- Core 0 owns wind inputs; the existing 20 Hz coherent GUI snapshot performs
  source selection and derivation. No new task or shared mutable GUI state.
  Snap damping on origin/sender change; speed/direction still update
  independently. Use correct timestamps on both configurable instrument
  pages and Multi; Multi AWA unit shows P/S.
- New 5-second [WIND] diagnostic on the existing NMEA log cadence; no bus
  requests, newly transmitted PGNs or autopilot command changes.
- No changes to RGB timing, LVGL buffer allocation, TWAI adapter, Track
  resolver, or pinned dependencies. No changes to existing pilot command
  payloads or controls.


## 0.6.7 – Wind and analog heading readability

- Preserve the 450 px wind rose and original 180×100 upper field windows.
  Use the existing bold 72 px face plus a 78%-width numeric-only derivative
  of the supplied 72 px Montserrat Bold bitmap. Select the largest safe
  font and adjust the baseline using each glyph's ink rectangle and the
  actual circle boundary; fall back to 48/36 only for wide values.
  The deterministic offline generator is in tools/generate_aux_numeric_font.py.
- Extend the fixed blue course index to the top edge (51 px); enlarge the
  red/blue wind arrow from 42×42 to 63×64 px, keeping the path concentric.
  Move the base slightly inward (r117; tip r180) to keep bearings readable.
- Extend stationary 45° sector marks from 10 to 21 px nominal length and
  3 to 6 px thickness; use white across the outer colour band and dark
  blue-grey on the pale scale field, draw compass number glyphs on top.
- Extract the reusable AuxTiles component for both wind and analog heading
  screens. Each screen keeps independent selections for its two fields,
  one prebuilt nine-choice menu and the same tap/screen-swipe safeguards.
  Preserve the analog page's navy background, blue borders and aqua live
  numbers; retain true/magnetic/unknown heading reference and data expiry.
  Enlarge the primary analog heading value from 72 px to 120 px.
- Use one fixed transparent vector layer for the enlarged wind arrow and
  invalidate only its previous/new dirty bounds, including the mode button
  when needed. No new framebuffer; all 360-degree incremental/full redraw
  comparisons remain pixel-identical. Large jumps can flush more pixels.
- No changes to display timing, draw-buffer allocation, CAN/AP/Track
  protocol processing or other instrumentation. No flash writes for choices.

## 0.6.6 – Fixed relative-wind sectors and configurable upper readouts

- Limit fixed red and green bands to the forward 90° on each side; use
  neutral grey aft of the beam and fixed white 45° marks. The compass
  scale rotates independently. The 450 px outer diameter, black rim,
  bold compass text, enlarged vector arrow and lower trapezoid stay unchanged.
- Make the two top fields independently selectable: SOG, STW, Depth, HDG,
  AWS, AWA, TWS, TWA and sea temperature. Reuse one pre-built nine-row menu.
- Tap a field, select a row, and the menu closes immediately. Tap outside to
  cancel. Ignore drag-to-select; capture page swipes while the menu is open,
  so it cannot trigger page/AP navigation. Closed tiles still allow swipes.
- Retain choices across screen changes in RAM. At power-up restore SOG/Depth;
  deliberately avoid NVS writes and potential interference with RGB refresh.
- Read values exclusively from the existing GUI snapshot: no new PGNs,
  conversion of heading reference, shared-state access, or TX commands.
  Display invalid/expired values as ---; after 5 s use dark amber, after
  15 s hide the old value (HDG already expires at 3 s).
- Keep existing fonts, LVGL draw buffers, RGB timings, and GUI/CAN task setup.
  Link-time change: +112 bytes static RAM, +2,024 bytes application flash.
- Real LVGL host rendering: all 360° heading and needle sweeps remain
  pixel-identical between partial and full repaint, including menu redraws.
  Verify actual LVGL touch hit-testing through production touch callback,
  independent choices, native M/T/? and correct dismissal on page change.

## 0.6.5 – High-contrast wind dial for distance reading

- Increase compass degree labels from regular Montserrat 24 to the existing
  bold Montserrat 36; increase cardinal directions from 36 to 48.
- Keep the 450 px outer diameter and centre (240,265), the large wind-speed
  readout, top SOG/depth fields, App/True switch and bottom trapezoid.
- Move the fixed port/starboard colours to a saturated 14 px outer band,
  with a 6 px black outer rim, dark inner divider and stronger tick strokes.
  Reduce the internal white disk diameter from 280 to 258 px to make room
  for the larger bearings; no reduction of the outer dial or speed font.
- Constrain bold horizontal glyph extents to the clear annulus. Aim for a
  common tick gap, with additional radial clearance at angles where large
  digits would otherwise enter the colour band. No adjacent label overlap.
- Enlarge the vector wind arrow from 25x28 px to 42x42 px nominal length/base,
  add a dark outline; keep the exact concentric path. Scale labels and
  readouts remain in front; the bottom panel still masks the stern sector.
- Preserve the v0.6.4 heading reference, data processing, mode behaviour,
  5 Hz heading and 80 ms needle scheduling, RGB/LVGL/CAN and pilot commands.
- Test real LVGL over 360 heading angles, 360 wind angles, quarter-turn jumps
  and combined heading/wind movement: partial and full redraw pixel-identical.
  All bold glyph bounds stay clear of both ring boundaries.

## 0.6.4 – Combined heading-up wind display and heading references

- Replace wind page 4 in place; keep the original 450 px diameter and
  centre (240,265), top SOG/depth fields, large wind speed and App/True switch.
- Add a heading-up, 360° compass scale with upright numbers/cardinal directions;
  keep the inner red/green relative-wind sectors fixed. The wind vector uses
  an independent damped AWA/TWA, red in App mode and blue in True mode.
- Fixed trapezoid displays AWA/TWA as 0–180° plus P/S, and HDG plus M/T/?.
  Labels near the bottom can be covered by the trapezoid as designed.
- Draw 72 ticks and 12 upright compass labels from integer trigonometric
  lookups and actual glyph extents. No large rotating wind-page bitmap;
  use clipped dirty bands and a small vector-triangle bounding box.
- Schedule heading redraw at 5 Hz maximum with integer-degree quantization;
  do not update a hidden page. Wind needle timer remains at 80 ms. Speed
  damping is no longer conditional on a change of wind direction.
- Read PGN 127250 reference and source, using the existing atomic GUI snapshot.
  Apply the native reference on wind, analog, digital, multi and actual-
  heading pilot views. M=magnetic, T=true, ?=unknown; no declination conversion.
  Reset display smoothing on reference/source transitions. Stale or explicit
  unavailable heading becomes ---; no fabricated north orientation.
- Keep existing latest-valid-sender selection (no new source preference),
  unchanged Raymarine TX commands/controls, TWAI, Track logic, RGB timings,
  LVGL buffers and pinned dependencies. New five-second WINDUI counters
  report actual flush pixels and maximum GUI handler/flush duration.
- Host regression includes real PGN decode/snapshot/reference-only changes,
  wind/heading movement across 360° and pixel-identical partial/full repaint.
  Physical bench test still required.

## 0.6.3 – Concentric wind rose and balanced scale labels

- Use one wind-rose coordinate system: centre (240, 265), outer radius
  225 px, colour radius 220 px and inner radius 142 px. Keep the
  original size, offset, colours, bold Montserrat 36 and data fields.
- Correct the 35 px vertical mismatch between the needle and scale.
  Use the same rounded angle for needle rotation and position, preserving
  the original 80 × 80 PSRAM canvas and radial needle placement.
- Place horizontal labels using actual glyph bounds, kerning and bitmap
  ink distances to major tick ends; target a 6 px gap. Shorten major
  and minor tick strokes to retain the large numbers and inner circle.
  Pixel measurements on the unobstructed scale: 6.00–7.07 px.
- The bottom angle panel may obscure the 150° labels as requested;
  the numerical angle text stays in front of the needle near 180°.
- No RGB timing, LVGL buffer, CAN, autopilot command or waypoint logic
  changes. Add real-LVGL geometry and rendering regression tests.
- Full ESP32-S3 build successful; hardware test still required.

## 0.6.2 – Track waypoint identity and short-name display

- Correct PGN 129285 variable-length route and repeated waypoint decoding:
  byte 6 belongs to the route ID, not a null-terminated waypoint name.
- Resolve active destination using PGN 129284's full destination ID and,
  where available, coordinates. Cache names from PGN 129285 and optional
  130074, regardless of arrival order or current UI mode.
- Match only names from the active navigation sender. Reject position
  mismatches and conflicting entries; 32-bit/NA destination IDs can use a
  unique same-source coordinate match instead of unsafe low-word truncation.
  Show a numeric WP ID when no authoritative name is available, no target
  after 5 seconds without valid navigation data and a conflict warning
  for simultaneous active navigation senders.
- Validate length, encoding and every repeated entry before changing a
  bounded 40-entry name cache; decode ASCII and UTF-16LE STRING_LAU fields
  into the printable ASCII supported by the installed Montserrat fonts.
  Retain matched names during long active legs; reset on CAN recovery.
- Transfer TrackView through the existing NMEA-to-GUI snapshot; use the
  actual LVGL font widths (48, then 36 px, then ellipsis) and fit the
  distance/time line inside the existing status box, with no animation.
- Correct TTG to distance / positive closing velocity. ETA in 129284 is
  a time of day, not remaining time. Clear unavailable data.
- Add five-second Track receive/source/name diagnostics in real Track mode
  and an opt-in TRACK_NAV_SOURCE build flag for known multi-source networks.
- Add host tests for waypoint matching and real-LVGL headless layout. Keep
  the v0.6.1 native TWAI driver, Raymarine command helpers and payloads,
  display timing, buffers, fonts and pinned dependencies unchanged.

The release is a hardware-test candidate. No automatic route advancement,
navigation message transmission, turn confirmations or new pilot commands.

## 0.6.1 – NMEA2000 stability and diagnostics (hardware test candidate)

Based on Thomas's supplied, unpublished 0.6.0 project.

- Replaced the old offspring/NMEA2000_esp32 direct-register CAN driver with a local adapter for ESP-IDF's native TWAI driver. NMEA2000 parsing and PGNs remain unchanged. The controller, interrupt allocation, receive and transmit all run on core 0; RGB/LVGL remain on core 1.
- Retained CAN GPIO 1 (TX), GPIO 2 (RX), 250 kbit/s, source address 22, and the original Raymarine payload bytes. Native receive queue: 250 frames.
- Native bus-off recovery; no controller restart solely for missing traffic. A stalled transmission is stopped after a bounded wait. One hardware TX frame at a time; no delayed driver or NMEA-library TX FIFO and no application retry. Pending command generation and max age (250 ms) checked against current live pilot status.
- Fixed a dangling PGN-list pointer by changing the receive-PGN list to static storage.
- Removed cross-task writes to individual GUI variables. Publish a coherent snapshot through a one-slot FreeRTOS queue at 20 Hz. Both command and snapshot queues contain only trivially-copyable structures.
- Separate simulation state from the real pilot and block real AP command submission in SIM mode or for swipe gestures, stale status or offline CAN. A fresh PGN 65379 is required after controller recovery. The existing PGNs, priorities, and payloads are byte-for-byte unchanged.
- Limit TX to one queued NMEA message per receive loop; yield one actual FreeRTOS tick.
- Independent NMEA and GUI heartbeats, controller state, raw-frame/PGN counters, age, receive overrun/queue loss, error counters, TX failure, rejection, recovery and heap diagnostics over the existing serial monitor every five seconds.
- No fake receive timestamp at startup. Status dot immediately signals confirmed controller-offline; otherwise actual NMEA message age controls green/yellow/red. After restart, previously displayed values are marked stale until refreshed.
- Keep the 0.6.0 RGB configuration byte-for-byte (12 MHz PCLK, timing, 20×480-pixel bounce buffer). Use one synchronous LVGL draw buffer of 480×40 pixels in internal SRAM (38,400 bytes), with a 480×20 fallback (19,200 bytes) and allocation check.
- Only refresh the visible LVGL screen, avoid identical text writes and remove per-navigation debounce timer allocation.
- Preserve the original *effective* LVGL configuration from the uploaded dependency cache; the original different project-root configuration is archived under docs/history/. Explicit LVGL config include prevents machine-dependent clean builds.
- Pin pioarduino 55.03.37 (Arduino 3.3.7 / ESP-IDF 5.5.2-729-g87912cd291, identified from the uploaded binary). Supply exact uploaded GFX 1.6.5, LVGL 8.4.0, NMEA2000 4.24.1 and GT911 1.0.2 source libraries locally; no registry dependency drift.

### Known limits

This is a candidate for board/bench validation, not a certified autopilot controller.
The exact event that caused the original intermittent failure has not been measured
on hardware. The old CAN ISR, missing error handling and unsafe cross-task access
are concrete defects, not proof of the particular failure sequence. The new
transport also changes the transmit scheduling; a link-level CAN TX success does
not prove the EV-1 accepted/executed the command. Do not rely on this display as
the sole pilot control or standby mechanism. AUTO course-adjustment behavior in
the original UI has not been expanded: the +/- button callback only emitted key
commands in WIND mode; the existing course helper is preserved.

## 0.6.0 – RGB stability (as supplied)
- Explicit RGB timing and 12 MHz pixel clock.
- 20×480-pixel RGB DMA bounce buffer.
