# Configurable wind-page fields – v0.6.6

The two top numeric tiles default to SOG and Depth. Press either tile to
open a list directly below it with nine rows. The current selection is
blue. Tap a row to select; tap outside to cancel. A drag while the menu
is open does not select or navigate. When the menu is closed, swiping
from a tile still navigates normally.

The chosen fields remain selected while navigating between screens but
reset to the defaults on reboot. This release intentionally does not write
NVS/flash, to avoid adding possible interruptions to RGB refresh.

All values use existing GUI snapshot data only. SOG/STW/AWS/TWS are in kn,
Depth in m, Temp in °C, HDG in ° with the native M/T/? reference, AWA/TWA
in 0–180° with P/S in the label (no P/S at 0/180). Relative wind uses the
existing apparent and calculated/received true-wind values; no algorithm
changes. Each field hides invalid values as ---. Timestamp age is based
on the existing per-data timestamps; older than 5 seconds is dark amber,
at 15 seconds the field is unavailable (HDG 3 seconds, as on other pages).
The actual source and validity rules of the existing snapshot remain.

## Hardware test (pilot disengaged)

1. Build/upload in the existing PlatformIO environment, verify v0.6.6.
2. Compare the wind page: 450 px rose, fixed red/green in forward sectors,
   grey aft sectors, fixed white guide marks at 45-degree intervals, black
   rim, bold compass scale and large pointer stay readable.
3. Tap left/right tile; choose several fields, including HDG (verify M/T
   agrees with the plotter) and TWA (verify P/S). Choose sea temperature
   when sensor data is available. Verify no truncation. SOG of 0 is valid.
4. Open either list, tap outside, particularly over App/True; verify no
   action is triggered underneath. Swipe quickly with list open and
   verify page remains, no selection changes. Close it and swipe normally
   from the tile; check that page navigation still works. Revisit wind to
   verify selection retention. Reboot: defaults are SOG/Depth.
5. On a suitable bench test, stop data for an individual field or disconnect
   the source; verify unavailable values disappear rather than stay live.
6. Watch the existing [N2K] and [WINDUI] UART logs with menu closed, repeated
   selection and open-menu compass movement. Compare heap with v0.6.5 after
   startup and after many (e.g. 100) selection changes. Check bus ages,
   rxq/missed/overrun/recovery counters, heap stability, maxHandlerUs and
   maxFlushUs. New list has nine pre-created rows, no framebuffer,
   no animation and no non-volatile writes; host tests cannot prove absence
   of hardware flicker. Keep v0.6.5 as rollback.

Host verification: `bash tests_host/run.sh`, `bash tests_host/run_display.sh`.
Target: `pio run -e esp32-s3-devkitc-1`. Build results in BUILD_CHECK.md.
