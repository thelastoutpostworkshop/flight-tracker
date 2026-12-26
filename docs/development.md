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

## Run the checks

Install Python 3.9 or newer with Pillow, a C++17 compiler and Node.js. On Windows the script can call g++ in WSL Ubuntu-24.04. It looks for ArduinoJson 7.4.3 in `~/Documents/Arduino/libraries/ArduinoJson/src`. Use `--arduinojson PATH` to override this.

```sh
python tools/test.py
python tools/test.py --live
python tools/check_ota.py
```

The first command is offline. It checks feed parsing, geometry, filters, the time change, map coverage, log recovery, dashboard validation, network recovery and the same touch sequence that runs on the board. It simulates 72 hours of radio and feed state changes, including a timer wrap, and exercises 100,000 randomized contacts across 2,000 changing scans. The second command adds one live YUL query. The third command checks a compiled application and malformed copies without writing to a device.

The simulator renders the real RGB565 interface to 480 × 272 PNGs in `out/`. It compares the raw pixel hashes of deterministic screens against [the checked-in baselines](../tests/screens.json). Live network responses are excluded. If a layout change is intentional, inspect the PNGs first, then use `python tools/test.py --update-screens` and review the diff. Fonts are embedded. To rebuild them, run `python tools/fonts.py PATH_TO_DEJAVU_TTF_DIRECTORY` with DejaVu Sans and DejaVu Sans Bold.

For browser touch testing, install Playwright Core with Chromium and run `node tests/dashboard.cjs`. This uses simulated HTTP responses. [Dashboard test details](web.md#developer-checks)

### On the device

Enable firmware tests in Maker Workshop's AI integration. Close Wi-Fi setup, discover the serial port and use `list_firmware_tests` at 115200 baud. Then use `run_firmware_test` with the exact reported firmware, build and test name `touch`, with empty parameters and a 45-second timeout.

The board decodes synthetic GT911 reports into an isolated view, journal and PSRAM framebuffer. It checks touch targets, held fingers, releases, pinch, drag, wake, both languages, the settings ranges and live sharing actions. The test checks the physical controller was detected. It leaves preferences, Wi-Fi, alerts and update state alone. Opening the serial port can reset the board. For a build without the test listener, set `FLIGHT_TOUCH_TESTS=0`.

A physical acceptance check should include finger alignment in the corners, simultaneous touches, display color, optional speaker output and a real phone session. The firmware defers confirmation of a pending OTA image until the display, PSRAM, controller, parser and worker checks pass. If they fail it requests [ESP-IDF rollback](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/system/ota.html) when the bootloader and prior image support it. Test wireless installation and rollback with a recoverable spare device. USB remains the recovery path.

### Observe a long run

Leave the tracker powered and connected. Start a serial monitor before timing the run and leave the connection open. Every five seconds the tracker reports uptime, free heap, minimum free heap, available PSRAM, frame count, feed status and journal availability. After the first hour, `[health]` reports completed hours, full hours without any successful feed, fetch totals and the change in hourly peak free heap relative to hour one. A falling peak warrants investigation. These measurements restart on reboot. To verify a physical 72-hour run, look for uninterrupted uptime and 72 completed hours. An accelerated desktop simulation only tests the scheduling and recovery logic.
## v1.0.0 verification record

The JC4827W543C test build `02d4d84c7` was installed over USB using Maker Workshop. The board reported a 480 × 272 panel, GT911 detection and 8 MiB of PSRAM. It rejoined the saved Wi-Fi network, fetched traffic from adsb.fi and restored five sightings from compact storage after a reset.

The on-board touch test reported 710 passing checks, 202 synthetic taps and 199 rendered frames. The host suite covered 35 deterministic screen comparisons and 100,000 randomized contacts. The browser checks used three viewport widths. The recovery simulation covered 72 hours of simulated time. A physical 72-hour soak, finger alignment, speaker output, a phone on the local network and installation over Wi-Fi remain separate hardware checks.
