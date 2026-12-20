# Code from others

This project uses the work of the people below. Thank you. Each part keeps its own licence. Everything else here is ours, see [decision 9](docs/decisions/0009-licences.md).

## In the frame's software

The program in [installer/firmware](installer/firmware) contains all of these.

| What | Used for | Licence |
|---|---|---|
| [ESP-IDF](https://github.com/espressif/esp-idf) 6.0.3, by Espressif | Runs the board | Apache-2.0. The parts inside it have their own, listed in the [firmware's README](firmware/README.md#code-and-fonts-from-others) |
| [libjpeg-turbo](https://github.com/libjpeg-turbo/libjpeg-turbo) 3.2.0 | Opens photos | IJG and modified BSD |
| [esp_hosted](https://components.espressif.com/components/espressif/esp_hosted), [esp_wifi_remote](https://components.espressif.com/components/espressif/esp_wifi_remote), [mdns](https://components.espressif.com/components/espressif/mdns) and what they need, by Espressif | Wi-Fi, and the name photoframe.local | Apache-2.0 |
| Start-up table from [waveshare/esp_lcd_jd9365](https://components.espressif.com/components/waveshare/esp_lcd_jd9365) 2.0.0, (c) Espressif Systems | Switches the screen on | [Apache-2.0](firmware/third_party/esp_lcd_jd9365/LICENSE) |
| [Atkinson Hyperlegible Next](https://github.com/google/fonts/tree/main/ofl/atkinsonhyperlegiblenext), by the Braille Institute and others | The letters on the screen, made to be easy to read | [SIL OFL 1.1](firmware/third_party/atkinson-hyperlegible-next/OFL.txt) |
| [Time zone database](https://www.iana.org/time-zones) 2026f | Knows when the clocks change | Public domain |

This software is based in part on the work of the Independent JPEG Group.

## In the web installer

| What | Used for | Licence |
|---|---|---|
| [esptool-js](https://github.com/espressif/esptool-js) 0.7.1, by Espressif, as `installer/vendor/esptool-js-0.7.1.js` | Writes the software to the frame over USB | [Apache-2.0](installer/vendor/LICENSE-esptool-js.txt) |
| [pako](https://github.com/nodeca/pako), inside esptool-js | Makes the data smaller on the way | MIT and Zlib |
| [atob-lite](https://github.com/hughsk/atob-lite), inside esptool-js | Unpacks data | MIT |

## In the circuit diagram

Only for our own board, which nobody needs to build a frame.

| What | Used for | Licence |
|---|---|---|
| [Footprint of the ESP32-P4](https://github.com/espressif/kicad-libraries), by Espressif | `hardware/kicad/lib/photoframe.pretty/ESP32-P4.kicad_mod` | CC BY-SA 4.0, with an exception for designs that use it |
| 28 symbols of the [KiCad libraries](https://gitlab.com/kicad/libraries) | Inside the circuit diagram | CC BY-SA 4.0, with the same exception |

## In the mailbox

Nothing in the program itself. [Wrangler](https://github.com/cloudflare/workers-sdk), by Cloudflare (MIT or Apache-2.0), is only used to test it and put it online.

## In the Android app

The versions and the small parts that come along are in the [app's README](app/android/README.md#code-from-others).

| What | Used for | Licence |
|---|---|---|
| [AndroidX, Jetpack Compose, Material 3 and CameraX](https://developer.android.com/jetpack/androidx), by Google | Screens, and the camera of the phone for scanning a code | Apache-2.0, one part also BSD-3-Clause |
| [Kotlin and kotlinx](https://github.com/Kotlin) (coroutines, serialization, atomicfu), by JetBrains | Language and tools | Apache-2.0 |
| [OkHttp and Okio](https://github.com/square/okhttp), by Square | Talks to the frame and the mailbox | Apache-2.0 |
| [Public Suffix List](https://publicsuffix.org), by Mozilla, inside OkHttp | Tells web addresses apart | MPL-2.0 |
| [ZXing core](https://github.com/zxing/zxing) | Reads a scanned code | Apache-2.0 |
| [Guava](https://github.com/google/guava) and [Dagger](https://github.com/google/dagger), by Google, the [Checker Framework](https://checkerframework.org) annotations and other small sets of annotations | Come with the ones above | Apache-2.0. Checker Framework: MIT |
| [Gradle wrapper](https://github.com/gradle/gradle) (`gradlew`, `gradle-wrapper.jar`) | Builds the app | Apache-2.0 |
| [JUnit 4](https://github.com/junit-team/junit4) and Hamcrest | Tests only, not in the app | EPL-1.0 and BSD-3-Clause |

## In the iPhone app

Nothing. It only uses what comes with iOS and Swift.
