# Installing and testing Flight Tracker

For first-time network setup and touchscreen controls, start with the [user guide](../README.md). This project targets the **JC4827W543C** capacitive touchscreen. The resistive R model uses a different input controller.

## Install over USB

1. Connect the board with a data-capable USB cable. Open the folder containing `flight-tracker.ino` in VS Code with Arduino Maker Workshop.
2. Select the **jc4827w543c** profile in [sketch.yaml](../sketch.yaml). Its dependencies are Arduino-ESP32 3.3.12, GFX Library for Arduino 1.7.0, TAMC_GT911 1.0.2 and ArduinoJson 7.4.3.
3. Compile the sketch. Select the USB port for your ESP32-S3 and upload. This replaces the running firmware. Keep full flash erase disabled to preserve saved network settings.
4. Watch the touchscreen or capture the startup log at 115200 baud. A normal start reports the firmware version, build ID, PSRAM, touch controller and self-test. A board with no Wi-Fi credentials enters demo mode.

From v0.1 the first upgrade requires USB because the partition layout changed. Back up unrelated filesystem data before switching. From v0.6 onward, the app uses two slots and can receive a wireless update. The old Wi-Fi settings are reused. The first versioned display preferences are read and migrated when you save. See the [phone setup and update guide](web.md).

## Hardware profile

| Component | Configuration |
| --- | --- |
| ESP32-S3 | 4 MB flash, QIO, 8 MB OPI PSRAM, native USB CDC |
| Flash layout | `min_spiffs`, 2 × 1,966,080-byte app slots, 128 KiB for the [spotting log](journal.md) |
| NV3041A | 480 × 272 IPS, 32 MHz QSPI, CS 45, clock 47, data 21/48/40/39, backlight 1 |
| GT911 | Capacitive touch, SDA 8, SCL 4, interrupt 3, reset 38 |
| Optional speaker | P7, I2S bit clock 42, word select 2, data 41 |

The startup line `[journal]` reports which storage mode the board could use and how many rows were restored. If the data partition isn't blank or recognized as a tracker log, the firmware leaves it alone. It uses a smaller preferences record when there is room. [Storage limits and counting](journal.md)

The network worker fetches traffic over HTTPS. A valid clock is required for certificate verification. Aircraft positions older than 60 seconds at fetch time, on-ground reports and missing coordinates are excluded. The tracker keeps the nearest 64 aircraft within 50 nautical miles and applies the display filters locally. It requests a possible [route](info.md) only for an eligible open live card. **Montréal (auto)** uses the [Eastern daylight saving rules](https://nrc.canada.ca/en/certifications-evaluations-standards/canadas-official-time/time-zones-daylight-saving-time).

## Airport directory

The touchscreen and the phone share a compressed snapshot of the [OurAirports public-domain directory](https://ourairports.com/data/). It covers open airports and seaplane bases with an IATA code, plus ICAO-coded fields in Canada, medium and large ICAO airports elsewhere, and other ICAO fields with scheduled service. Heliports and closed fields are excluded. The [five offline map regions](map.md) are independent of the directory.

The firmware includes [AirportData.h](../AirportData.h). No download is needed to build or search it. On first use the touchscreen expands the directory and builds a search index using about 1.5 MiB of PSRAM. The phone downloads the same gzip data from the local setup address. No search terms are sent to a third party.

To refresh, run `python tools/airports.py --refresh`. To rebuild a specific snapshot, use `python tools/airports.py --source PATH_TO_AIRPORTS_CSV`. The generated header records the source SHA-256. The generator preserves the original YUL, YYZ, LHR and JFK tracking points. Recheck screen baselines and firmware slot capacity after changing the directory.

## Run the checks

Install Python 3.9 or newer with Pillow, a C++17 compiler, zlib development headers (`zlib1g-dev` on Ubuntu) and Node.js. On Windows the script can call g++ in WSL Ubuntu-24.04. It looks for ArduinoJson 7.4.3 in `~/Documents/Arduino/libraries/ArduinoJson/src`. Use `--arduinojson PATH` to override this.

```sh
python tools/test.py
python tools/test.py --live CYQB
python tools/check_ota.py
```

The first command is offline. It checks airport search and switching, feed parsing, geometry, filters, the time change, map coverage, log recovery, dashboard validation, network recovery and the same touch sequence that runs on the board. It simulates 72 hours of radio and feed state changes, including a timer wrap, and exercises 100,000 randomized contacts across 2,000 changing scans. The second command resolves the airport from the embedded directory and adds one live query for Québec City. Substitute any included IATA or ICAO code. Using `--live` alone selects YUL. The third command checks a compiled application and malformed copies without writing to a device.

The simulator renders the real RGB565 interface to 480 × 272 PNGs in `out/`. It compares the raw pixel hashes of deterministic screens against [the checked-in baselines](../tests/screens.json). Live network responses are excluded. If a layout change is intentional, inspect the PNGs first, then use `python tools/test.py --update-screens` and review the diff. Fonts are embedded. To rebuild them, run `python tools/fonts.py PATH_TO_DEJAVU_TTF_DIRECTORY` with DejaVu Sans and DejaVu Sans Bold.

For browser touch testing, install Playwright Core with Chromium and run `node tests/dashboard.cjs`. This uses simulated HTTP responses. [Dashboard test details](web.md#developer-checks)

### Serial tests on the device

Enable firmware tests in Maker Workshop's AI integration. Close Wi-Fi setup. Discover the serial port and call `list_firmware_tests` at 115200 baud. Compare the reported build with the first nine hex digits of the compiled ELF's SHA-256. Supply that build, the exact firmware name and the discovered port to `run_firmware_test` or `run_firmware_test_suite`. Use a 45-second timeout for one test or 90 seconds for a suite.

| Name | Example parameters | Checks |
| --- | --- | --- |
| `touch` | `{}` | Touchscreen navigation, including selecting YQB, opening its map and returning home |
| `zoom` | `{}` | Replays an off-center pinch and verifies scale, drift, finger lift, range limits, saving and preset animation. Reports maximum drift in pixels and drawing time in microseconds. The draw timing excludes the panel transfer. |
| `airport` | `{"code":"CYQB","map":true}` | Types an IATA or ICAO code on the on-screen keyboard, confirms the selection, places a synthetic plane one nautical mile north, checks map coverage at 25 NM and returns home |
| `airport` | `{"code":"SYD","map":false}` | Checks the same flow in a compass-only area. Omit `map` to report coverage without asserting it |
| `health` | `{}` | Reads the actual controller and startup check results, clock, feed state, visible count, uptime, heap and PSRAM |
| `health` | `{"live":true}` | Also requires a synchronized clock and a healthy feed less than 30 seconds old. An empty successful scan is valid |

Example input for the suite's `tests` field

```json
[
  {"name":"touch","params":{}},
  {"name":"zoom","params":{}},
  {"name":"airport","params":{"code":"CYQB","map":true}},
  {"name":"health","params":{}}
]
```

Maker Workshop sends each command as one newline-terminated AMW v1 JSON request with a unique ID. A response with the same ID reports `passed` or `failed`. For a failed gesture, `first` gives the first failed check. An unknown airport or a map expectation that disagrees with the device fails the airport test. `health` reads the current tracker independently of the simulated airport. Opening a serial port may restart the board, so allow time for Wi-Fi and the first flight report before requiring a live feed.

The board decodes synthetic GT911 reports into an isolated view, journal and PSRAM framebuffer. It checks airport shortcuts, keyboard search, touch targets, held fingers, releases, pinch, drag, wake, both languages, the settings ranges and live sharing actions. The test checks the physical controller was detected. It leaves preferences, Wi-Fi, alerts and update state alone. For a build without the test listener, set `FLIGHT_TOUCH_TESTS=0`.

A physical acceptance check should include finger alignment in the corners, simultaneous touches, display color, optional speaker output and a real phone session. The firmware defers confirmation of a pending OTA image until the display, PSRAM, controller, parser and worker checks pass. If they fail it requests [ESP-IDF rollback](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/system/ota.html) when the bootloader and prior image support it. Test wireless installation and rollback with a recoverable spare device. USB remains the recovery path.

### Observe a long run

Leave the tracker powered and connected. Start a serial monitor before timing the run and leave the connection open. Every five seconds the tracker reports uptime, free heap, minimum free heap, available PSRAM, frame count, feed status and journal availability. After the first hour, `[health]` reports completed hours, full hours without any successful feed, fetch totals and the change in hourly peak free heap relative to hour one. A falling peak warrants investigation. These measurements restart on reboot. To verify a physical 72-hour run, look for uninterrupted uptime and 72 completed hours. An accelerated desktop simulation only tests the scheduling and recovery logic.

## v1.1.1 verification record

Maker Workshop installed build `962abade4` on a JC4827W543C over USB with the existing dual-slot layout. The board detected the GT911, restored five sightings and resumed live tracking. The `zoom` command passed 66 checks across 20 rendered frames. The map anchor drifted by at most one pixel in the simulated pinch. Timed draws averaged 49.3 ms and peaked at 66.0 ms. These are framebuffer timings before transfer to the physical display. The `touch` command passed 823 checks, the CYQB airport test passed 43 checks and `health` confirmed a live feed.

The host checks cover an interrupted range change, a 32-bit timer rollover, fractional distances in the phone radar and panning to all four corners at four scales in each of the five map regions. All 40 reference screens matched. Physical finger movement and perceived smoothness still need hands-on evaluation.

## v1.1.0 verification record

Maker Workshop flashed build `d047015c2` over USB with the existing 4 MB layout. The 1,886,496-byte application left 79,584 bytes in its slot. The device detected the GT911, rejoined Wi-Fi, restored five sightings from compact storage and reported live traffic. The application and the three malformed copies passed the update validation tests.

All 13 serial test requests passed. The touchscreen sweep ran 822 checks. Nine airport probes added 372 checks, including all five offline map regions (YUL, YQB, YYZ, JFK and LHR), nearby YHU and YMX, and compass fallback at SYD and YVR. Three health requests confirmed live traffic. These commands used synthetic touches and an isolated airport selection. The desktop suite also fetched live reports for Montréal, Québec City and Sydney, checked 40 screen baselines and tested the phone dashboard with simulated HTTP responses at three widths.

## v1.0.0 verification record

The JC4827W543C test build `02d4d84c7` was installed over USB using Maker Workshop. The board reported a 480 × 272 panel, GT911 detection and 8 MiB of PSRAM. It rejoined the saved Wi-Fi network, fetched traffic from adsb.fi and restored five sightings from compact storage after a reset.

The on-board touch test reported 710 passing checks, 202 synthetic taps and 199 rendered frames. The host suite covered 35 deterministic screen comparisons and 100,000 randomized contacts. The browser checks used three viewport widths. The recovery simulation covered 72 hours of simulated time. A physical 72-hour soak, finger alignment, speaker output, a phone on the local network and installation over Wi-Fi remain separate hardware checks.
