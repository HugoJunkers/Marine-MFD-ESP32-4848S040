# Fine tuning wind and analog heading displays – v0.6.7

## Visual changes

- The 180×100 field windows and 450 px wind rose are unchanged.
- Bold 72 px digits, with a narrow numeric-only variant when needed;
  glyph metrics and a small baseline shift protect the sloping dial edge.
  Very wide values can use 48 or 36 px. The font has no runtime scaling.
- Fixed course index now starts at y=0 and points to the same y=51.
- Wind arrow dimensions 63×64 px (old 42×42 px), tip/base radii 180/117.
  Both Apparent and True modes share geometry. Lower trapezoid can still
  deliberately cover part of the aft pointer; the digital angle remains.
- Relative-wind marks now 6 px wide, white on the outer colour band and
  dark blue-grey on the light inner section. The compass text stays above
  the marks and pointer so bearings remain readable.
- Analog heading page uses identical auxiliary selector functionality
  with independently retained selections and 120 px central HDG.
  Original background and valid-number colours preserved; stale/absent
  auxiliary values follow the same warning and placeholder rules as wind.

## Physical board test (pilot disengaged)

1. Build/upload in PlatformIO. Confirm v0.6.7 at boot and on version page.
2. Compare wind page at viewing distance: e.g. SOG 5.6, Depth 12.4,
   HDG 078°, wind angles 0/45/90/135/180/270/359. Check red/blue pointer
   visibility, fixed index, marks and labels. Test very wide numeric values.
3. On analog page, verify SOG/Depth default, large central M/T/?
   HDG and original navy/aqua palette. Tap each upper field, try all nine
   choices, including signed wind angle and temperature. Verify units and
   no clipping. Confirm independent selections on both pages.
4. Tap outside open menu, drag across it (no navigation or choice), swipe
   normally with menu closed, leave/reenter page (selections retained),
   reboot (SOG/Depth defaults). No unintended AP actions.
5. On safe bench-test setup simulate unavailable/stale data, confirm
   placeholders and warning colours. Verify reference change at same angle.
6. Observe `[WINDUI]` and `[N2K]` UART logs in a longer test than the
   known intermittent flicker interval, including repeated menu choices
   and fast page changes. Compare heap, rxq/missed/overrun/recovery, age,
   maxHandlerUs/maxFlushUs with v0.6.6. Host counts for changed-heading
   dirty pixels are unchanged; largest arrow-only flush increased from
   21,070 to 33,644 pixels in sweep/jump tests. These are counts, not
   physical ESP32 timing measurements.
7. If instability returns keep logs/photo and revert to v0.6.6. No RGB
   hardware parameters have been modified.

Host checks: `bash tests_host/run.sh`, `bash tests_host/run_display.sh`.
Target build: `pio run -e esp32-s3-devkitc-1`. See BUILD_CHECK.md.
