# Test instructions – v0.6.2: Track waypoint reception

This release changes **reception and display only**. All Raymarine command
payloads, CAN driver, LVGL draw buffers and RGB timing remain as in 0.6.1.
Initial autopilot checks must be conducted with the actuator safely isolated,
and with an independent, working original Raymarine control for STBY.
Do not rely on the MFD as the sole navigation or pilot control.

## Build and regression check

1. Unzip into a new folder; keep the working 0.6.1 project for rollback.
2. Open the project root (platformio.ini) in PlatformIO and build/upload.
3. Serial monitor 115200 baud. Startup should report Marine MFD v0.6.2.
4. Repeat the rapid-screen-switch, N2K traffic and LCD tests in TEST_V0.6.1.md.

## Track reception on a test network

1. Use one navigation source (e.g. Raymarine Axiom or a test plotter).
   Create a route with at least three clearly different waypoint names
   (e.g. ORIGIN, TARIFA, MARINA-WEST-LONG-NAME).
2. Activate Go To / Follow Route on the plotter. Confirm the active destination
   on the plotter before selecting TRCK on the MFD. TRCK is still the existing
   Raymarine command; it does not create a route or issue automatic waypoint
   advance/turn confirmations. Compare with the original pilot control.
3. The displayed name must be the current destination (not origin, route name
   or next leg's lookahead waypoint). A short name is shown at 48 px nominal;
   a wider one at 36 px nominal, then shortened to fit with three dots. The
   480x480 status box is not enlarged. The fonts include printable ASCII;
   unsupported Unicode glyphs are approximated or replaced with '?'.
4. Change/advance the active destination on the plotter. The old name must
   disappear as soon as the new active PGN 129284 is processed and the
   750 ms display update runs. If its name is not yet received, a numeric
   'WP <ID>' is shown until a matching list arrives. This is intentionally
   labelled as an ID, not a received name. With an unavailable ID and no
   uniquely matched position, the label is '---'.
5. If the navigation data stop arriving while other N2K messages continue,
   expect NO TARGET / Waiting for NAV within 5 seconds + GUI refresh delay.
   Restore the navigation source. A received, matched name should return.
6. If two navigation sources simultaneously transmit active targets,
   NAV CONFLICT is intentional. Disable navigation transmission from the
   unintended source, or set TRACK_NAV_SOURCE in platformio.ini after checking
   the actual address. Do not select an arbitrary source automatically.
7. Test a single Go To with no lookahead waypoint: Raymarine can emit an
   additional N/A item. It must not be shown as the active name.
8. Check distance and TTG against known values. TTG is derived from distance
   and positive closing velocity, not the ETA UTC time-of-day. With NA or
   nonpositive closing velocity, omit TTG. An out-of-range TTG (>999h59m)
   is also omitted.

## Why these PGNs?

Raymarine EV-1 installation instructions, Appendix A: PGN 129284 (navigation
data) and 129285 (active waypoint data) are received by the EV-1. The source of
these navigation data is normally the active chartplotter. The local
NMEA2000 library's Set/AppendN2kPGN129285 and Set/AppendN2kPGN130074 routines
provide the field layout used by the new decoder.

Reference: https://github.com/SignalK/n2k-signalk/issues/312 describes
observed Raymarine lists containing an origin, active destination and
lookahead, with null/N/A lookahead for Go To. The active target is determined
by 129284, not by indexing the route list.

## Diagnostic log

While live pilot mode is TRCK/WAYPOINT, this line is printed every 5 seconds:

```
[TRACK] 129284=24 129285=2 130074=0 malformed=0 lastNavSrc=15 lastListSrc=15 state=named src=15 other=255 id=2 name=TARIFA dtw=2.35 ttg=47.0
```

This is an illustrative line, not a capture of your network. Counts are
cumulative since startup/controller recovery. A CAN source of 255 or
destination ID 4294967295 denotes unavailable in this log.

- 129284 stays 0: the MFD is not receiving active navigation data.
- 129284 increases, 129285 and 130074 stay 0: no name list has arrived yet.
  Re-activate the plotter route and check supported/transmitted PGNs.
  Some sources send lists only on route/waypoint changes; the MFD cannot
  reconstruct a text name from a numeric ID. No automatic CAN request is sent.
- state=name-missing despite list counts: no valid same-source match. Check
  lastNavSrc and lastListSrc, IDs/coordinates, and malformed count. Send
  the diagnostic lines and, if possible, a CAN capture of 129284 + 129285.
- state=name-conflict: conflicting waypoint entries; the firmware does not
  arbitrarily assign a name.
- state=source-conflict: simultaneous active navigation senders; src/other
  identify two of them (255 if the bounded sender table overflowed).
- malformed increasing: an invalid length, type or truncated list is present.
  The decoder checks all entries before changing the name cache.

Optional **only after verifying your actual network source address**:
add `-DTRACK_NAV_SOURCE=15` under existing build_flags in platformio.ini,
replacing 15 with the confirmed source address of your active plotter.
Default is -1 (automatic, no arbitrary source selection). CAN addresses may
change after an address claim; adjust if your network assignment changes.
This setting changes only the MFD's displayed target source, not the EV-1's
navigation/source selection.

## Automated tests

`bash tests_host/run.sh` – syntax, existing CAN driver simulation, and waypoint
tests using the original NMEA2000 library constructors/decoder. Includes
list and NAV arrival in either order, active vs origin/lookahead, target
changes, malformed packets, missing data, source/DB conflicts, UTC ETA vs TTG,
long legs, unsigned millis rollover and reset.

`bash tests_host/run_display.sh` – actual supplied LVGL 8.4 and Montserrat
fonts on a headless 480x480 display. Checks the three Track labels' geometry,
one-line text widths and no overlaps/clipping inside the status box. This
is a layout test, not a physical 480x480 RGB timing test.

**Not verified:** the actual ship network's PGN payloads, the pilot's response
to TRCK, real rudder control, or prolonged LCD/CAN operation. See
BUILD_CHECK.md for build results.
