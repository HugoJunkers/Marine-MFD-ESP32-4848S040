# Wind rose validation – v0.6.3

## Geometry and intended layout

The supplied wind rose is retained at 450 px diameter, centre (240, 265)
with its original white centre, red/green arcs and 36 px bold numbers.
The screen is 480 × 480; the lower edge of the rose is intentionally clipped
by the existing display boundary and angle panel. The major/minor ticks are
now 18/12 px long (previously 33/18 px). This allows the labels to maintain
an even separation without reducing the rose or font. All label placements
are calculated once when the wind screen is constructed. Exact ink geometry
is evaluated for the supplied uncompressed 4-bit Montserrat font.

The 150° labels may be hidden by the bottom panel. The red pointer may
naturally overlap the number at the current angle, including the 90° labels;
the bottom digital angle text is drawn in front of it for legibility near 180°.
The displayed data, true/apparent mode and wind-angle mapping are unchanged.

## Reproducible tests

From the project directory (Linux/macOS with Bash and GCC; native host tests):

```sh
bash tests_host/run.sh
bash tests_host/run_display.sh
pio run -e esp32-s3-devkitc-1
```

The headless LVGL check uses the supplied configuration and fonts. It checks
all major labels before overlay panels, radial geometry, concentric circles,
pixel gaps and the rendered needle over a full revolution. Results: see
BUILD_CHECK.md and images/history/WIND_ROSE_PREVIEW.png. These are not LCD photos.

## Real hardware test

1. Save the previous version and build/upload v0.6.3 in PlatformIO.
2. With the autopilot disengaged, compare the wind page in apparent and true
   wind modes. Check wind angle and the red pointer at 0°, 90°, 180°, 270°,
   plus intermediate angles. The pointer must point at the matching radial
   tick and maintain a fixed distance from the outer arc, except for overlay
   occlusion. If using the existing simulator, keep it isolated from active
   pilot control; do not generate pilot commands for this display test.
3. Check that the unoccluded 30°, 60°, 90° and 120° labels look balanced on
   both sides. The 150° labels may sit behind the bottom field. No scale
   shrinkage; SOG/depth and numeric angle fields remain in their places.
4. Swipe repeatedly between pages; observe the N2K status and serial counters
   over at least the previous failure interval. Look for any flicker/artifacts.
5. Report a photo/video and UART output if anything is still misaligned or
   the previous intermittent CAN/display problem returns.

No change to the CAN protocol, pilot command path, Track logic, RGB refresh
frequency, LVGL draw buffers or thread partitioning was made for this release.
