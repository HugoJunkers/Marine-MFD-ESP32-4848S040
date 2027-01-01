<h1 align="center">⛵ Marine MFD – NMEA2000 Smart Display</h1>
<p align="center">
  <strong>Experimental boat instrument panel – built from a modified <code>ESP32-4848S040</code> touch display</strong><br/>
  Full NMEA2000 integration, LVGL graphics, Raymarine EV‑1 autopilot control
</p>

<p align="center">
  <img src="https://img.shields.io/badge/version-0.6.8-blue.svg" alt="Version"/>
  <img src="https://img.shields.io/badge/LVGL-8.4.0-green.svg" alt="LVGL"/>
  <img src="https://img.shields.io/badge/NMEA2000-✔-brightgreen.svg" alt="NMEA2000"/>
  <img src="https://img.shields.io/badge/Hardware-ESP32--4848S040-orange.svg" alt="Hardware"/>
  <img src="https://img.shields.io/github/issues/HugoJunkers/Marine-MFD-ESP32-4848S040" alt="GitHub issues"/>
  <img src="https://img.shields.io/github/discussions/HugoJunkers/Marine-MFD-ESP32-4848S040" alt="GitHub discussions"/>
</p>

[Deutsche Kurzfassung / German README](README_DE.md)

## ⚠️ Important Safety Notice & Disclaimer

> **This project is experimental!**  
> The software controls safety‑critical systems (autopilot) and provides navigation data. A software bug, an ESP32 crash, or CAN/Wi‑Fi issues could cause the boat to steer uncontrollably or display incorrect depth readings.
>
> * **Never** use this as your primary navigation system.
> * **Always** keep the autopilot’s physical control panel within reach to force standby mode in an emergency.
> * Use of this project is entirely **at your own risk**. The author accepts no liability for damage to vessels, people, or property.

---

## 📌 Project Overview

This project turns a **low‑cost 4‑inch touch display** (ESP32‑4848S040, ~25€ on AliExpress) into a DIY **Marine Multi‑Function Display** for your boat. The device connects directly to the NMEA2000 network (CAN bus) and consolidates several instrument readouts on a single touch interface.

The original consumer display (intended for home automation) is heavily modified: the 220 V power supply and relay section are removed, a rugged 12 V→5 V DC‑DC converter is added, and a CAN transceiver is wired to the ESP32’s GPIOs. After flashing the provided firmware, you get a DIY NMEA2000 display with 11 instrument screens, autopilot control, waypoint navigation, and data age colour coding.

---

## ✨ Key Features

| Category             | Details                                                                                   |
|----------------------|-------------------------------------------------------------------------------------------|
| **Instrument pages** | Depth, SOG, STW, Water temp, Heading (analog compass + digital), Wind (AWS/AWA & TWS/TWA) |
| **Wind screen**      | Heading-up compass, apparent/true wind, fixed relative-wind colour sectors, configurable upper data fields  |
| **Autopilot**        | Experimental Raymarine EV-1 controls: STBY, AUTO, WIND, TRACK and existing adjustment/tack controls; bench-test before use      |
| **Navigation data**  | Active waypoint name or ID, DTW (nm), TTG (minutes) on TRACK page; depends on navigation sender data                         |
| **Setup page**       | LED brightness slider, AP simulation (test without real network), firmware version       |
| **Data quality**     | Data-age indication and invalid-data placeholders; M/T/? for native heading reference                               |
| **Touch navigation** | Horizontal swipe = next/previous page, vertical swipe up = Home, down = Autopilot        |
| **Watchdog**         | Monitors LVGL task and NMEA stack; auto‑reboot on freeze                                  |
| **NMEA2000 Rx/Tx**   | Sends key commands; listens to all relevant PGNs (129025, 130306, 127250, 65379, …)      |
| **Power supply**     | Single cable solution – 5‑wire NMEA2000 provides both data and 12V power                 |

---

## 🔧 Hardware Details (ESP32-4848S040)

- **Display Model**: ESP32-4848S040 (also known as *JCZN Guition ESP32-4848S040*)
- **Processor**: ESP32-S3-WROOM-1 (ESP32-S3 with 16 MB Flash and 8 MB PSRAM)
- **Display Driver**: ST7701 (480×480 pixel, RGB interface)
- **Touch Controller**: GT911 (capacitive, I²C, address 0x5D)
- **Backlight**: PWM via GPIO38

---

## 🔌 NMEA2000 Connection (CAN Bus)

| Component                  | Description                                                                                   |
|----------------------------|-----------------------------------------------------------------------------------------------|
| **Connector Type**         | 5‑pin Micro‑C connector (M12 × 1.0, A‑coded) – **male panel mount connector** with screw thread |
| **Standard**               | Device and cable connector according to DeviceNet / CANopen specification                     |
| **Example Part**           | *NMEA2000 male connector / Micro‑C* (e.g., SVB article number 61045) 
								or way cheaper – search for: "M12 5 pin male panel mount connector NMEA 2000" |

---

## v0.6.8 – wind pointer and true wind correction (hardware-test pre-release)

The wind pointer now terminates in a curved base on the original inner
circle; its size and compass dial are retained. The wind-data path
separates apparent wind (PGN 130306 reference 2), true wind over water
(reference 4), and ground wind. True-water data is preferred if complete
and fresh, otherwise TWS/TWA are derived from AWS/AWA and STW (including
zero STW). No silent SOG fallback; absent data is shown as "---". Independent
validity/age, a bounded input time difference, and calm-angle suppression
prevent stale/mislabelled wind. New [WIND] UART diagnostics identify the
origin. See [v0.6.8 test checklist](TEST_V0.6.8.md), [changelog](CHANGELOG.md),
[build verification](BUILD_CHECK.md), and the [screen preview](images/v0.6.8/wind-comparison.png).
The existing v0.6.7 hardware settings, native CAN driver and pilot commands
are unchanged. Physical hardware validation is required.

## Other improvements in the cumulative v0.6.8 release (internal development v0.6.0–v0.6.7)

- RGB display refresh: explicit panel timing, 12 MHz pixel clock, 20×480-pixel bounce buffer; smaller single 40-row LVGL buffer (20-row fallback). Initial bench observations are encouraging, with no flicker or artefacts observed during the first tests of the new RGB settings. Extended testing is still needed.
- Native ESP32 TWAI transport on core 0, coherent snapshots for the GUI on core 1, bounded TX handling, better recovery/age diagnostics and prevention of accidental pilot commands during swipe or simulation.
- TRACK: active waypoint names resolved from navigation and waypoint-list PGNs, with numeric ID fallback; improved name fitting and TTG.
- All heading views show the received reference: **M** (magnetic), **T** (true), or **?** (unknown). No assumed magnetic/true conversion.
- New heading-up wind compass with a large concentric pointer and fixed port/starboard colours for 0–90° from the bow, grey aft. Tap either top field on the wind **or analog heading** page to select one of nine instruments. Selections are independent and retained until reboot.
- Increased number sizes, a longer course index and improved scale contrast on the 480×480 display.
- Pinned PlatformIO platform and bundled library sources for repeatable builds.

**Download:** [v0.6.8 release](https://github.com/HugoJunkers/Marine-MFD-ESP32-4848S040/releases/tag/v0.6.8) · [Changelog](CHANGELOG.md) · [Build guide](docs/BUILD_PLATFORMIO.md) · [Build and test results](BUILD_CHECK.md) · [Hardware test checklist](TEST_V0.6.8.md)

## Current screen previews (v0.6.8)

Actual 480×480 LVGL software-rendered screenshots with simulated example data, not photographs of the physical LCD.

| Apparent wind | True wind | Wind data selector |
| :---: | :---: | :---: |
| ![Apparent wind](images/v0.6.8/wind-apparent.png) | ![True wind](images/v0.6.8/wind-true.png) | ![Data selector](images/v0.6.8/wind-selection.png) |
| Analog heading | Custom heading fields | Heading data selector |
| ![Analog heading](images/v0.6.8/heading-analog.png) | ![Custom heading fields](images/v0.6.8/heading-custom.png) | ![Heading data selector](images/v0.6.8/heading-selection.png) |

## Known limitations and testing status

The ESP32 RGB peripheral continuously refreshes the panel from memory. Timing, PSRAM/DMA contention and rendering load can produce flicker or artefacts. The current refresh configuration and smaller drawing buffer address this pressure, but a successful build or pixel-identical host render does not prove a flicker-free physical display on every board revision. Report panel revision, screenshots and `[WINDUI]` / `[N2K]` / `[WIND]` logs if problems recur.

Native TWAI and waypoint handling passed software regression tests. Prolonged live NMEA2000 tests and EV-1 TRACK waypoint-name reception still require confirmation on the actual network. A waypoint name can only appear when an authoritative matching name is transmitted; the display falls back to the ID otherwise. CAN transmission is not proof of pilot execution.

**This remains experimental.** Test on a safe bench with pilot/actuator disengaged, retain independent instruments and the physical standby control. No certification or universal board support is claimed.

Many thanks to @rolywebb for the RGB bounce-buffer experiment, @deividAlfa for PR #5 and RGB constructor feedback, @martin-lotus and @yxshee for helping diagnose dependency drift, and @mikekolling1966 and @redwoodtree for their questions and feedback.

---

## 📱 Earlier screen gallery (original firmware photographs)

<p align="center">
  <img src="images/Marine%20Touch%20MFD%20ESP32%2000001.jpeg" width="600"/>
</p>

<p align="center">
  <img src="images/Marine%20Touch%20MFD%20ESP32%2000002.jpeg" width="600"/>
</p>

<p align="center">
  <img src="images/Marine%20Touch%20MFD%20ESP32%2000003.jpeg" width="600"/>
</p>

<p align="center">
  <img src="images/Marine%20Touch%20MFD%20ESP32%2000004.jpeg" width="600"/>
</p>

<p align="center">
  <img src="images/Marine%20Touch%20MFD%20ESP32%2000005.jpeg" width="600"/>
</p>

<p align="center">
  <img src="images/Marine%20Touch%20MFD%20ESP32%2000006.jpeg" width="600"/>
</p>

<p align="center">
  <img src="images/Marine%20Touch%20MFD%20ESP32%2000007.jpeg" width="600"/>
</p>

<p align="center">
  <img src="images/Marine%20Touch%20MFD%20ESP32%2000008.jpeg" width="600"/>
</p>

<p align="center">
  <img src="images/Marine%20Touch%20MFD%20ESP32%2000009.jpeg" width="600"/>
</p>

<p align="center">
  <img src="images/Marine%20Touch%20MFD%20ESP32%2000010.jpeg" width="600"/>
</p>

<p align="center">
  <img src="images/Marine%20Touch%20MFD%20ESP32%2000011.jpeg" width="600"/>
</p>


## 🛠️ Hardware Modifications – ESP32‑4848S040

The base unit is an **ESP32‑4848S040** (480×480, capacitive touch, originally with a 220 V → 5 V power supply and relays). We transform it into a marine‑ready NMEA2000 device.

### 🔧 Required Modification Steps

1.  **Remove all unnecessary components**
    - Relay(s)
    - 220 V AC to 5 V DC converter board
    - Keep only the 6‑pin connector that links to the mainboard.
    
1a. **Use a knife or a small milling cutter to cut some of the original traces in order to reuse them for soldering the diode and a couple of wires – checkout the modification pictures**

2.  **Install a 12 V → 5 V DC‑DC converter** (3 A capable)
    - Powers the ESP32, display backlight, and CAN transceiver.

3.  **Add a male NMEA2000 connector** (Micro‑C style) to the enclosure back.

4.  **Route four wires** from the NMEA2000 plug to the mainboard:
    - **+12 V** (red) → DC‑DC converter input
    - **GND** (black) → DC‑DC converter input & ESP32 GND
    - **CAN‑L** (blue) → transceiver CANL
    - **CAN‑H** (yellow) → transceiver CANH

5.  **Cut the TX or RX trace** on the mainboard to obtain a 3.3 V rail for the CAN transceiver.
    - Repurpose the former RX pin as a **3.3 V output** from the ESP32’s onboard regulator.

6.  **Install a WCMCU230 (or SN65HVD230) CAN transceiver module**
    - Connect **3.3 V** to the repurposed RX pin (now a power output).
    - Connect **CAN_TX** and **CAN_RX** to available GPIOs on the 6‑pin connector.
    - Verified configuration: **GPIO1 (L3) = CAN_TX**, **GPIO2 (L2) = CAN_RX**
    - (Alternative if those are not free: solder directly to GPIO36 – but this requires soldering on the ESP32 chip itself - change configuration in software.)

7.  **Power supply options**
    - 12 V input via the CAN bus (using a Schottky diode parallel to the bus) **or** via two screw terminals added to the enclosure (with reverse polarity protection).
    - The DC‑DC converter outputs 5 V – feed it to the **5 V pin** of the 6‑pin board connector.

8.  **Optional: Mini speaker** (requires re‑routing audio GPIOs – not needed in this project)

---

## 📦 Bill of Materials (Modified Display)

| Part                               | Description / Source                                      | Qty |
|------------------------------------|-----------------------------------------------------------|-----|
| **ESP32‑4848S040**                 | 4" 480×480 touch display (AliExpress, ~25€)              | 1   |
| **DC‑DC converter**                | 12 V → 5 V / 3 A (e.g., LM2596‑based, best enclosed)     | 1   |
| **NMEA2000 male connector**        | 12 mm waterproof panel mount (Micro‑C compatible)        | 1   |
| **CAN transceiver**                | WCMCU230 or SN65HVD230 module (3.3 V)                    | 1   |
| **Schottky diode**                 | 1N5819 or similar (for 12 V OR‑ing)                      | 1   |
| **Screw terminals** (optional)     | 2‑pin, 5.08 mm pitch (for direct 12 V input)             | 1   |
| **4‑pin cable + connectors**       | For internal connections                                 | 1   |
| **Heat shrink tubing & wires**     | AWG24, colours: red/black/blue/yellow if needed          | –   |

---

## 🖼️ Hardware Modification Gallery

> ⚠️ **Safety first**  
> - Disconnect the device from any power source before opening.  
> - The original board contains high‑voltage traces (220 V) – handle with care and remove them completely.  
> - Use a **2 A slow‑blow fuse** on the 12 V input line.

<p align="center">
  <img src="images/Hardware%20Modifications%2000001.jpeg" width="600"/>
</p>

<p align="center">
  <img src="images/Hardware%20Modifications%2000002.jpeg" width="600"/>
</p>

<p align="center">
  <img src="images/Hardware%20Modifications%2000003.jpeg" width="600"/>
</p>

<p align="center">
  <img src="images/Hardware%20Modifications%2000004.jpeg" width="600"/>
</p>

<p align="center">
  <img src="images/Hardware%20Modifications%2000005.jpeg" width="600"/>
</p>

<p align="center">
  <img src="images/Hardware%20Modifications%2000006.jpeg" width="600"/>
</p>

<p align="center">
  <img src="images/Hardware%20Modifications%2000007.jpeg" width="600"/>
</p>

<p align="center">
  <img src="images/Hardware%20Modifications%2000008.jpeg" width="600"/>
</p>



### 1️⃣ Open the case and remove original PSU & relays
Unscrew the back cover. Desolder the 220 V AC/DC converter board and the relay(s). Keep only the 6‑pin connector that goes to the mainboard.


### 2️⃣ Install the DC‑DC converter
Fix the 12 V→5 V converter inside the case (e.g., with double‑sided tape or a 3D‑printed bracket). Connect its input to the incoming 12 V wires and output to the **5 V pin** of the 6‑pin board connector.


### 3️⃣ Cut the TX/RX trace and repurpose for 3.3 V
Locate the trace that originally fed the relay board. Cut it and connect a wire from the ESP32’s **3.3 V** regulator output to the now‑isolated pin (e.g., former RX). This pin will supply power to the CAN transceiver.


### 4️⃣ Connect CAN transceiver (WCMCU230)
Solder the transceiver module according to the verified pinout:

| Module pin | ESP32‑4848S040 connection         |
|------------|------------------------------------|
| **3.3 V**  | Repurposed RX pin (from step 3)    |
| **GND**    | Board GND (pin 4 on 6‑pin header)  |
| **CAN_TX** | GPIO1 (L3 on the 6‑pin connector)  |
| **CAN_RX** | GPIO2 (L2 on the 6‑pin connector)  |
| **CANH**   | Yellow wire → NMEA2000 connector H |
| **CANL**   | Blue wire → NMEA2000 connector L   |

Secure the module with hot glue.


### 5️⃣ Mount NMEA2000 connector & final wiring
Drill a 12 mm hole into the case back. Install the male NMEA2000 plug. Connect the four wires as per the table above. Optionally add screw terminals for a direct 12 V power input (with Schottky diode).


### 6️⃣ Flash firmware and test
Use VS Code with **PlatformIO** and open the complete repository folder, not an individual `main.cpp`. The pinned platform and bundled libraries are configured in `platformio.ini`. Build with `pio run -e esp32-s3-devkitc-1`; upload only after a successful build and with the pilot/actuator safely disengaged. See [the build/upload guide](docs/BUILD_PLATFORMIO.md). Arduino IDE is not supported. After boot, check the firmware version and verify data age against a safe test NMEA2000 network.



---
## ❓ Help & Contributing

### 🐞 Report a bug or view known issues
→ **[GitHub Issues](https://github.com/HugoJunkers/Marine-MFD-ESP32-4848S040/issues)** (please search first)

### 💬 Ask for help (modification, wiring, software)
→ **[GitHub Discussions – Q&A](https://github.com/HugoJunkers/Marine-MFD-ESP32-4848S040/discussions/categories/q-a)**

### 💡 Suggest a new feature
→ **[GitHub Discussions – Ideas](https://github.com/HugoJunkers/Marine-MFD-ESP32-4848S040/discussions/categories/ideas)**

### 📸 Show your built MFD
→ **[GitHub Discussions – Show and tell](https://github.com/HugoJunkers/Marine-MFD-ESP32-4848S040/discussions/categories/show-and-tell)**

### 📖 Known limitations (read only)
→ **[Discussions – Known issues](https://github.com/HugoJunkers/Marine-MFD-ESP32-4848S040/discussions/categories/known-issues-read-only)**

### ✏️ Contribute code or documentation
→ Please read [`CONTRIBUTING.md`](CONTRIBUTING.md) first.
