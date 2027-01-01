# Bundled third-party dependencies and font attribution

The `lib/` source versions below are the ones used for the successful v0.6.8 build. Do not update them separately when reproducing this release. Retain all original notices and headers.

| Component | Version | Source / notices |
| --- | --- | --- |
| Arduino_GFX | 1.6.5 | [upstream v1.6.5](https://github.com/moononournation/Arduino_GFX/tree/v1.6.5), [BSD notice from that tag](../lib/Arduino_GFX/license.txt); individual upstream source notices also apply |
| LVGL | 8.4.0 | [upstream](https://github.com/lvgl/lvgl/tree/v8.4.0), [MIT license](../lib/lvgl/LICENCE.txt), individual bundled asset notices also apply |
| NMEA2000 | 4.24.1 | [upstream](https://github.com/ttlappalainen/NMEA2000), MIT terms in [README.adoc](../lib/NMEA2000/README.adoc) and source headers |
| TAMC_GT911 | 1.0.2 | [upstream](https://github.com/TAMCTec/gt911-arduino), [Apache-2.0](../lib/TAMC_GT911/LICENSE) |

The supplied application Montserrat Regular/Bold LVGL bitmap fonts in `src/` were generated from Montserrat font software. The original source font binary/version is not available in the supplied archive. [Montserrat project](https://github.com/JulietaUla/Montserrat) / [SIL Open Font License 1.1 and upstream notice](Montserrat-OFL.txt). The numeric-only condensed bitmap `aux_numeric_font.c` is a modified derivative of the existing 72 px bitmap; the deterministic generator is in `tools/`. Font data remains under its font license, not a replacement project-wide license. The narrow derivative has its own identifier.

Before distributing any further third-party assets, preserve their individual notices. No vendor firmware binaries are distributed here.
