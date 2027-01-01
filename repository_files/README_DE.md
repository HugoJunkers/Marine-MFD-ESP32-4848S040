# ⛵ OpenMarine ESP32 MFD & Autopilot Controller

![Windinstrument v0.6.8 – LVGL-Rendering](images/v0.6.8/wind-apparent.png)

Ein Open-Source Multi-Function Display (MFD) für Segelyachten. Das Projekt basiert auf einem ESP32-S3 und liest über einen CAN-Transceiver Live-Daten aus dem **NMEA2000-Netzwerk**. Es bietet zudem eine direkte Steuerung für Raymarine Evolution Autopiloten.

---

## ⚠️ Wichtiger Sicherheitshinweis & Haftungsausschluss
> **Dieses Projekt ist experimentell!** 
> Die Software steuert sicherheitskritische Systeme (Autopilot) und liefert Navigationsdaten. Ein Softwarefehler, ein Absturz des ESP32 oder WLAN/CAN-Probleme können dazu führen, dass das Boot unkontrolliert manövriert oder falsche Tiefen anzeigt. 
> * **Niemals** als primäres Navigationssystem nutzen!
> * **Immer** das physische Steuerpanel des Autopiloten griffbereit haben, um im Notfall den Standby-Modus zu erzwingen.
> * Nutzung erfolgt vollständig auf **eigene Gefahr**. Der Autor übernimmt keinerlei Haftung für Schäden an Schiff, Personen oder Material.

---

## ✨ Funktionen

* **Wind- & Navigationsdaten:** Flüssige Anzeige von TWA/TWS (True Wind), AWA/AWS, SOG, STW und Tiefe.
* **Autopilot (Raymarine EV-1):**
  * Wechsel zwischen STBY, AUTO, WIND und TRCK.
  * Bestehende Kursänderungs- und Tack-Bedienelemente; Pilotfunktionen ausschließlich auf sicherem Prüfstand testen.
* **Touchbedienung:** Slide horizontally/vertically oder Direktwahl über den home-screen

## v0.6.8 – Entwicklungsversion für den Hardwaretest

- Windpfeil mit gekrümmter, exakt am inneren Kreis anliegender Basis;
  Größe der Windrose und annähernd gleiche Pfeilfläche.
- Korrekte Trennung zwischen scheinbarem Wind (PGN 130306 Referenz 2),
  wahrem Wind über Wasser (Referenz 4) und Wind über Grund (0/1/3).
- Vollständige frische True-Water-Daten haben Vorrang. Andernfalls
  Vektorrechnung aus AWS, AWA und STW, einschließlich 0 kn STW.
  Kein unbemerkter Ersatz von STW durch SOG.
- Separate Zeitstempel und Quellen, fehlende/alte Daten als "---",
  bei Flaute keine scheinbar genaue Richtung. [WIND]-Log zur Diagnose.
- Displayparameter, CAN-Transport und Pilotbefehle unverändert.

[Vergleich der Windpfeile](images/v0.6.8/wind-comparison.png) ·
[Hardware-Prüfliste v0.6.8](TEST_V0.6.8.md) · [Build-Prüfung](BUILD_CHECK.md)

## Weitere Neuerungen in v0.6.8 (interne Entwicklung v0.6.0–v0.6.7)

- RGB-Timing explizit konfiguriert: Pixeltakt 12 MHz, Bounce-Buffer 20×480 Pixel; ein einziger LVGL-Zeichenpuffer mit 40 Zeilen (Fallback 20). Erste Tests mit den geänderten RGB-Einstellungen verliefen ohne beobachtetes Flackern bzw. Artefakte. Ein Langzeittest steht noch aus.
- CAN über natives TWAI auf Core 0; GUI auf Core 1 erhält konsistente Datensnapshots. Diagnose, Datenalter, Fehlerbehandlung und Schutz vor ungewollten Pilotbefehlen durch Wischgesten/SIM wurden verbessert.
- TRACK: aktiven Wegpunkt anhand von Navigationsdaten und Wegpunktlisten zuordnen; bei fehlendem Namen die ID anzeigen. Lange Namen werden passend gekürzt. TTG korrigiert.
- Alle Kursanzeigen kennzeichnen den empfangenen Bezug: M (magnetisch), T (rechtweisend), ? (unbekannt). Keine angenommene Umrechnung.
- Neue kursorientierte Windrose mit großen Zahlen, größerem Windpfeil und festen rot/grünen Sektoren bis 90° beidseits des Bugs, dahinter grau.
- Beide oberen Datenfelder der Wind- und analogen Kursanzeige einzeln über ein Tap-Menü aus neun Messwerten wählbar. Auswahl bleibt beim Seitenwechsel erhalten, nach Neustart wieder SOG/Tiefe.
- Fest vorgegebene PlatformIO-Plattform und mitgelieferte Bibliotheken für reproduzierbare Builds.

[V0.6.8 herunterladen](https://github.com/HugoJunkers/Marine-MFD-ESP32-4848S040/releases/tag/v0.6.8) · [Änderungsliste](CHANGELOG.md) · [Build- und Testergebnisse](BUILD_CHECK.md) · [Prüfliste](TEST_V0.6.8.md)

## Screenshots

LVGL-Software-Renderings (480×480 Pixel) mit simulierten Beispieldaten, keine Fotos vom LCD.

| Scheinbarer Wind | Wahrer Wind | Auswahl Winddaten |
| :---: | :---: | :---: |
| ![Apparent](images/v0.6.8/wind-apparent.png) | ![True](images/v0.6.8/wind-true.png) | ![Auswahl](images/v0.6.8/wind-selection.png) |
| Analoger Kurs | Konfigurierbare Werte | Auswahl Kursdaten |
| ![Kurs](images/v0.6.8/heading-analog.png) | ![Konfiguration](images/v0.6.8/heading-custom.png) | ![Auswahl](images/v0.6.8/heading-selection.png) |

## Hardware-Setup
* **Mikrocontroller:** ESP32-S3 (mit PSRAM)
* **Display:** Guition ESP32-4848S040, 480×480 RGB/ST7701 und GT911
* **Netzwerk:** CAN-Transceiver an ESP32-TWAI (TX GPIO1, RX GPIO2), kein MCP2515 erforderlich. Die korrekte Terminierung des bestehenden NMEA2000-Backbones beachten.
* Die ausführliche bebilderte Umbauanleitung steht im [englischen README](readme.md).

## Installation (PlatformIO)
1. Release-Quellcode (ZIP) herunterladen und entpacken oder Repository klonen.
2. In VS Code / PlatformIO den **gesamten Projektordner** mit `platformio.ini` öffnen.
3. Unveränderte Plattform-/Bibliotheksversionen verwenden; `lib/` gehört zum Projekt. Build: `pio run -e esp32-s3-devkitc-1`.
4. Erst auf sicherem Prüfstand mit deaktiviertem Pilot/abgekoppeltem Antrieb hochladen. Anleitung: [Build und Upload](docs/BUILD_PLATFORMIO.md).

**Teststatus:** ESP32-S3-Build und Software-Regressionstests bestanden. Längere Hardwaretests, tatsächliche CAN-/RGB-Zeitverhältnisse und Wegpunktnamen am EV-1/Plotter müssen noch bestätigt werden. Keine Zusicherung von Fehlerfreiheit oder Zertifizierung. Bei Fehlern bitte `[N2K]`-/`[WINDUI]`-/`[WIND]`-Log und Boardrevision melden.

Vielen Dank an @rolywebb, @deividAlfa, @martin-lotus, @yxshee, @mikekolling1966 und @redwoodtree für Vorschläge, Tests und Rückmeldungen!

## 📜 Lizenz
Dieses Projekt ist unter der **MIT Lizenz** veröffentlicht. Details siehe `LICENSE` Datei.
