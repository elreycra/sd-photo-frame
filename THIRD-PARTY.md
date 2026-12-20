# Code from others

This project uses the work of the people below. Thank you. Each part keeps its own licence. Everything else here is ours, see [decision 9](docs/decisions/0009-licences.md).

## In the frame's software

| What | Used for | Licence |
|---|---|---|
| [ESP-IDF](https://github.com/espressif/esp-idf) 6.0.3, by Espressif, with the parts it contains | Runs the board | Apache-2.0, its parts have their own |
| [libjpeg-turbo](https://github.com/libjpeg-turbo/libjpeg-turbo) 3.2.0 | Opens photos | IJG and modified BSD |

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

| What | Used for | Licence |
|---|---|---|
| [AndroidX, Jetpack Compose, Material 3 and CameraX](https://developer.android.com/jetpack/androidx), by Google | Screens, and the camera of the phone for scanning a code | Apache-2.0 |
| [Kotlin and kotlinx](https://github.com/Kotlin) (coroutines, serialization), by JetBrains | Language and tools | Apache-2.0 |
| [OkHttp](https://github.com/square/okhttp), by Square | Talks to the frame | Apache-2.0 |
| [ZXing core](https://github.com/zxing/zxing) | Reads a scanned code | Apache-2.0 |
| [Gradle wrapper](https://github.com/gradle/gradle) (`gradlew`, `gradle-wrapper.jar`) | Builds the app | Apache-2.0 |
| [JUnit 4](https://github.com/junit-team/junit4) | Tests only, not in the app | EPL-1.0 |

## In the iPhone app

Nothing. It only uses what comes with iOS and Swift.
