# Build and upload – Marine MFD v0.6.8

This experimental source release targets the GUITION ESP32-4848S040 (ESP32-S3, 480×480 RGB/ST7701, GT911, PSRAM) using the `esp32-s3-devkitc-1` PlatformIO environment. The hardware modification guide remains in the [main README](../readme.md). Other boards are not drop-in substitutes.

## Build a clean copy

1. Download the [tagged v0.6.8 source ZIP](https://github.com/HugoJunkers/Marine-MFD-ESP32-4848S040/releases/tag/v0.6.8) and extract it into a new folder. Keep your previous tested firmware archive as a fallback.
2. Install VS Code with the official PlatformIO IDE extension. Use PlatformIO Home → Open Project and select the folder containing `platformio.ini`. Do not create a new Arduino IDE project or copy only main.cpp.
3. Keep the existing project configuration and the entire `lib/` and `include/` folders. The first build requires internet access to install the pinned platform and toolchain. Do not separately install or update the four source libraries.
4. In the PlatformIO terminal:
   ```sh
   pio run -e esp32-s3-devkitc-1
   ```
   The VS Code PlatformIO Build task also works. Expect SUCCESS. The exact target was built with Arduino-ESP32 3.3.7 and the following dependencies:

| Component | Version |
| --- | --- |
| [pioarduino](https://github.com/pioarduino/platform-espressif32/tree/55.03.37) | 55.03.37 |
| Arduino-ESP32 | 3.3.7 (from platform) |
| Arduino_GFX | 1.6.5 (bundled) |
| LVGL | 8.4.0 (bundled) |
| NMEA2000 | 4.24.1 (bundled) |
| TAMC_GT911 | 1.0.2 (bundled) |

The old NMEA2000_esp32 dependency is not needed: this project uses the native ESP-IDF TWAI peripheral. Both LVGL configuration headers are included. Do not mix in libraries or source from an older project.

## Safe bench upload

Disconnect the pilot actuator and test independently of active steering. Isolate external boat power and NMEA2000 when working on the case/wiring. Use the documented USB-UART connection and a data-capable cable. Close any serial monitor that has the port open.

```sh
pio device list
pio run -e esp32-s3-devkitc-1 -t upload
pio device monitor -b 115200
```

Select the appropriate upload port if more than one exists (`--upload-port YOUR_PORT`). Many boards automatically enter download mode. If esptool cannot connect, consult the specific board revision's documentation before opening the enclosure; if documented BOOT/RESET controls are accessible, hold BOOT, briefly press RESET, release BOOT, then retry. Do not short unidentified contacts. See [Espressif boot-mode guidance](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/advanced-topics/boot-mode-selection.html).

Confirm v0.6.8 in the application and follow the [hardware test checklist](../TEST_V0.6.8.md) with the pilot disengaged. An older known good copy is useful for rollback. Never use experimental firmware as the sole navigation instrument or sole way to disengage the autopilot.

## If compilation fails

Use a fresh extracted release rather than upgrading an older project in place. If necessary clean that project's own build cache using `pio run -e esp32-s3-devkitc-1 -t clean`. Do not delete the global PlatformIO installation. Report the first actual compiler error, OS and output of:
```sh
pio pkg list -e esp32-s3-devkitc-1
```
Include relevant `[N2K]` and `[WINDUI]` UART logs when reporting runtime problems.

## Verification and contribution

[Build check](../BUILD_CHECK.md) and [changelog](../CHANGELOG.md). On a Linux host with Bash, C and C++ compilers, the software tests run with `bash tests_host/run.sh` and `bash tests_host/run_display.sh`. They do not measure physical CAN or LCD timing.

The repository license covers the project code. Bundled libraries and generated font data carry their own upstream notices; see [third-party notices](THIRD_PARTY.md).
