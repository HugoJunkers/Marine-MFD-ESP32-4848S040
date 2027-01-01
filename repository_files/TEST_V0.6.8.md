# v0.6.8 – Wind pointer and water-referenced wind

## What changed

The enlarged pointer is now painted underneath the unchanged inner circle.
Its base is cut by the circle itself, including the 3 px black border, so
the contact arc is exact at every bearing. Radius 129 px; pointer tip radius
192 px (63 px radial height), nominal width about 64 px and same 450 px
outer diameter. Both apparent/red and true/blue have identical geometry.
No extra graphics buffer or task; the existing partially invalidated
vector layer is retained.

The PGN 130306 decoder uses the named references from the bundled
NMEA2000 library: 2 is Apparent, 4 is true water relative to the vessel
centreline. 0/1/3 are ground references and are not interchangeable with
sailing TWA/TWS. Complete fresh type 4 is preferred; otherwise derive
the water-relative wind from AWS, AWA and measured STW (PGN 128259).
Raymarine's sailing glossary identifies STW as the required input for
true wind over water, distinguishing it from SOG for ground wind:
https://docs.raymarine.com/81406/en-US/latest/SailingGlossary-71147499.html

Formula for the wind-FROM vector along bow/starboard axes:
x = AWS*cos(AWA) - STW; y = AWS*sin(AWA);
TWS = hypot(x,y); TWA = atan2(y,x).
STW is assumed along the bow; no leeway, heel, calibration or sensor
position compensation. No SOG substitution. At an actual fresh 0 kn
STW, TWS/TWA agree with AWS/AWA. The direction is hidden below 0.05 kn.
Unknown speed and angle are handled independently; explicit NA clears
the corresponding value from the selected sender.

True/apparent timestamps are independent. If deriving, the oldest input
determines displayed age; inputs must be <=3 seconds apart. A coherent
value can warn amber (5–15 s); at 15 s it expires. A newer valid pair can
replace it sooner. Missing STW and no direct true-water data yields
"---", even if GPS SOG is available. If a valid true-water reading is
available on the bus, it still works without local STW. No conversion of
ground or magnetic-north wind to water-relative wind is assumed.

## hardware checklist (pilot disengaged; retain physical standby)

1. Build/upload with the unchanged PlatformIO environment, verify v0.6.8.
2. On the wind page change App/True and check the pointer's circular base.
   At 0/45/90/135/180/225/270/315°, the visible base should always meet
   the same black line; the bottom panel and bearing labels may cover the
   tip as before. No artefacts or flicker on rapid swipes.
3. Compare AWS/AWA and TWS/TWA against the i60/Axiom on the same network
   during steady conditions. Note the wind data source and the actual
   STW (not SOG). Example 12.3 kn AWS, 32° starboard, STW 5.2 kn
   calculates to ~8.36 kn TWS, 51.25° starboard TWA.
4. With known fresh STW=0 (e.g. on bench/simulator), TWA/TWS should equal
   AWA/AWS except when calm. Test apparent headwind, port/starboard
   beam wind and aft wind; repeated slower/faster STW should update
   True without waiting for a new wind message. Do not disconnect
   sensors or steering controls in operation; test loss on a bench.
5. On safe simulated input, remove STW while continuing apparent and GPS
   traffic: local computed true wind must not silently become ground wind.
   If a fresh PGN 130306 ref 4 is present the directly reported true
   water wind remains usable. Explicit NA or expiration should clear
   unavailable displays. At near-zero wind speed show 0.0 without a pointer.
6. Verify all 9 selectable fields on both pages; TWA P/S and multi-screen
   AWA P/S correctly indicate the side. Verify independent data age.
7. Monitor [N2K], [WINDUI] and new [WIND] UART logs @115200. The latter
   gives AWS/AWA, STW, TWS/TWA, respective ages/sources and origin
   N2K-WATER, AWS+STW or NA. Wind angle in log is signed (P negative,
   S positive); -999 means unavailable angle, -1 unavailable speed,
   4294967295 ms unavailable age. Compare with real i60 data.
8. Keep v0.6.7 as a rollback. Long-duration physical display/CAN tests,
   runtime heap, real sensor behaviour and Raymarine comparison remain
   unverified by software tests. This project remains experimental.

Software checks: bash tests_host/run.sh; bash tests_host/run_display.sh.
Target build: pio run -e esp32-s3-devkitc-1.
