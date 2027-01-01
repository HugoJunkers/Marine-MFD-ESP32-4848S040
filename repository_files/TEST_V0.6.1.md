# Test instructions – v0.6.1

## 1. Build and install

1. Unzip into a **new folder**, not over the only working v0.6.0 copy.
2. Open that project's root (the folder containing platformio.ini) in PlatformIO.
3. Build from a clean source project: `pio run -e esp32-s3-devkitc-1` (or Build in VS Code). The platform is pinned to 55.03.37, same Arduino 3.3.7 as the original binary. All four source libraries are supplied in lib/. No .pio cache must be copied from 0.6.0.
4. Upload to ESP32-S3 only after a successful build. Open Serial Monitor at 115200 baud. Do not connect any active rudder/motor actuator during first tests. Preserve the existing working firmware for rollback.

Expected startup messages (example; exact heap and buffer fallback vary):
```
=== Marine MFD v0.6.1 ===
[GUI] core=1
[LVGL] one internal draw buffer: 480x40 (38400 bytes)
[TWAI] 250 kbit/s, core=0 RX queue=250 TX queue=0
[N2K] open requested
```

## 2. Functional and stress test

- **Reception:** Connect a correctly terminated, live NMEA2000 bench network, including other CAN nodes to ACK transmissions. Check depth, speed, wind, heading and pilot status. Dot green once actual PGNs arrive.
- **Rapid navigation:** For at least 5 minutes continuously switch screens, including up/down gestures and the pilot screen. Repeat for 30–60 minutes with simulated or real inbound network traffic. Verify data keep changing, dot stays green under continuous traffic, and flicker/artifacts do not return. Start with **no** real pilot command presses.
- **No unintended send:** On a CAN monitor verify swipes that cross pilot buttons generate no control PGNs (126208/126720) from this MFD. Test SIM activation (when enabled in the setup screen): SIM does not send actual pilot commands. No real pilot motor connected.
- **Pilot command test:** With real EV-1 status/ACK and actuator safely disconnected, deliberately tap one button at a time. Compare PGNs and payloads with v0.6.0 on the CAN monitor; confirm pilot status feedback explicitly. If a button is blocked because data is stale, use the independent original Raymarine control. Test AUTO/WIND/TRCK/STBY and changes only within the pre-existing behavior. A serial TX success is not a pilot ACK.
- **Silence / resume:** Stop the *test source* sending without disrupting the rest of the bus. After 2 s dot yellow, after 10 s red (up to 750 ms UI refresh delay). Restore traffic; dot should return green without an ESP restart. Confirm stale AP command is not transmitted.
- **Controller recovery:** Only on an isolated bench with a proper CAN fault-injection setup, test bus-off recovery. Do not short the boat's NMEA2000 network. Monitor native BUS_OFF/restarted messages and the recovery counter. Check no previous AP command appears after recovery. New commands require fresh pilot status.
- **Power-cycle / memory:** Repeat 10 cold starts, check both internal draw-buffer allocation and CAN task creation. Stable or near stable heap/stack and no persistent receive overrun are required.

## 3. Serial diagnostics

Every five seconds:
```
[N2K] core=0 state=1 raw+... PGN+... rawAge=...ms age=...ms rxq=... missed=... overrun=... TEC=... REC=... buserr=... txfail=... rejected=... recovery=... alerts=... stack=... heap=...
```

| Field | Meaning / expected behavior |
| --- | --- |
| core | 0. GUI startup should report 1. |
| state | 0 stopped, 1 running, 2 bus-off, 3 recovering, -1 driver not available. |
| raw+ | Number of raw CAN frames dequeued by the transport since the last log. Not an independent external bus measurement. |
| PGN+ | Complete NMEA2000 messages delivered to the application in the interval. |
| rawAge / age | Age of last raw dequeued frame / complete NMEA message. 4294967295 = no timestamp. |
| rxq | Pending CAN frames; normally near zero, not continually growing. |
| missed / overrun | Native driver cumulative software receive losses / hardware FIFO overruns. Should not grow during normal stress test. |
| TEC / REC | Current CAN error counters; usually low or zero on a healthy bus. |
| buserr | CAN bus error count. Watch for increases. |
| txfail | Transport's failed/timeout TX frame count. No application replay. |
| rejected | AP requests blocked, expired, dropped or not successfully transmitted. |
| recovery | Native bus-off or confirmed stopped/TX-stall controller restart count. |
| alerts | Native TWAI alert bitfield accumulated since previous diagnostic. |
| stack / heap | NMEA free stack minimum (bytes on ESP-IDF), free heap (bytes). |

If the issue reappears, capture 30 seconds before and after the red dot and
record which screen was active and whether a control button was deliberately
pressed. Compare raw+ and PGN+:
- raw+ > 0, PGN+ = 0: parser/filter/fast-packet issue, not complete CAN interruption.
- raw+ = 0, PGN+ = 0, state=1 with the external monitor still receiving: local receiver/transceiver/interrupt/pin or driver problem.
- missed/overrun increasing: sustained receiver overload.
- state=2/3 or error counters rising: local CAN error state / electrical issue.
- no diagnostic lines, watchdog heartbeat warning: task stall; investigate stack, locks or memory.
- PGN+ > 0 but GUI stale: inspect GUI snapshot path and relevant PGN timestamps.

## 4. Verification scope

`bash tests_host/run.sh` performs C++ syntax checks against original library
headers with hardware stubs and executes a simulated native TWAI state test (RX
filtering, TX success/fail, timeout, bus-off recovery, no replay and no restart on
ordinary silence). This is not a real LCD/CAN hardware test. Read BUILD_CHECK.md
for the actual build status of this delivered revision.

References:
- ESP-IDF 5.4 legacy TWAI interface:
  https://docs.espressif.com/projects/esp-idf/en/v5.4/esp32s3/api-reference/peripherals/twai.html
- ESP32-S3 interrupt allocation:
  https://docs.espressif.com/projects/esp-idf/en/release-v5.0/esp32s3/api-reference/system/intr_alloc.html
