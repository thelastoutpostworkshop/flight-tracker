# Installing and testing Flight Tracker

For first-time network setup and touchscreen controls, start with the [user guide](../README.md). Match the last letter of your board model to the correct touch driver. The USB port alone cannot identify the panel.

## Install over USB

1. Connect the board with a data-capable USB cable. Open the folder containing `flight-tracker.ino` in VS Code with Arduino Maker Workshop.
2. Choose the matching profile in [sketch.yaml](../sketch.yaml). Both use Arduino-ESP32 3.3.12, GFX Library for Arduino 1.7.0 and ArduinoJson 7.4.3.
3. Compile and run the matching flash check below from the sketch folder. Select your ESP32-S3's USB port and upload. This replaces the running firmware. Keep full flash erase disabled to preserve saved network settings on the same layout.
4. Check the screen and the startup messages at 115200 baud. A board without saved Wi-Fi enters demo mode. For the R model, follow the [resistive calibration and tester guide](resistive.md).

| Board | Profile | Touch library | Check the application and partition table |
| --- | --- | --- | --- |
| JC4827W543C (default) | `jc4827w543c` | TAMC_GT911 1.0.2 | `python tools/check_flash.py` |
| JC4827W543R | `jc4827w543r` | XPT2046_Touchscreen 1.4.0 | `python tools/check_flash.py build/build_jc4827w543r` |

Maker Workshop sets `FLIGHT_RESISTIVE=1` for all C++ files in the R profile. When building directly with Arduino CLI, pass this property explicitly. The following commands build without uploading.

```sh
arduino-cli compile --profile jc4827w543c --build-path build/build_jc4827w543c .
arduino-cli compile --profile jc4827w543r --build-property compiler.cpp.extra_flags=-DFLIGHT_RESISTIVE=1 --build-path build/build_jc4827w543r .
```

Versions 1.3 and later use USB for installation and recovery. The [partition table](../partitions.csv) uses one 3.75 MiB application at `0x10000`. The release layout follows Arduino-ESP32’s single-slot `no_ota.csv` convention. The `otadata` entry describes the two sectors at `0xe000` already written by `boot_app0.bin`. There is no second application slot or wireless update service. It keeps the v1.2 preferences, spotting log and crash dump offsets. Back up the board before changing the layout. Select **Custom** and use the normal sketch upload with the generated partition table. Flashing a padded merged image across the whole chip can erase saved data. Automatic rollback is unavailable. Keep a working USB build for recovery. [Phone setup](web.md) still handles Wi-Fi and display settings.

## Release builds

For distribution, select **jc4827w543c_release** for the capacitive board or **jc4827w543r_release** for the resistive board in Arduino Maker Workshop. Both remove local build paths and set `FLIGHT_TOUCH_TESTS=0` to exclude the serial test listener. The R profile also sets `FLIGHT_RESISTIVE=1`. The two development profiles above retain the test commands.

Build each profile independently and check its actual output.

```sh
python tools/check_flash.py build/build_jc4827w543c_release
python tools/check_flash.py build/build_jc4827w543r_release
```

The [USB installation guide](INSTALL.md) describes the four matching files. Install the complete set for the board when upgrading from an earlier factory layout. Never mix binaries from different builds.

## Hardware profile

| Component | Configuration |
| --- | --- |
| ESP32-S3 | 4 MB flash, QIO, 8 MB OPI PSRAM, native USB CDC |
| Flash layout | `custom`, one 3,932,160-byte app, 128 KiB for the [spotting log](journal.md) |
| NV3041A | 480 × 272 IPS, 32 MHz QSPI, CS 45, clock 47, data 21/48/40/39, backlight 1 |
| GT911 (C) | Capacitive touch, SDA 8, SCL 4, interrupt 3, reset 38 |
| XPT2046 (R) | Resistive touch, HSPI clock 12, MISO 13, MOSI 11, CS 38. Poll without IRQ. Keep microSD CS 10 high |
| Optional speaker | P7, I2S bit clock 42, word select 2, data 41 |

The R driver uses rotation 1 and the [BuoyWatch and Traffic Jam touch implementation](TOUCH-LICENSES.md). It filters pressure and position, confirms contact on two consecutive samples and bridges one lost sample. It passes a single point or a release to the shared gesture handler. Holding through reset for 700 ms starts calibration before the intro and Wi-Fi. The four corners determine axis order, direction and span. A separate center check must pass before saving to `flight-touch` / `xpt-cal1` in NVS.

For the C model, `GT911=OK` confirms the controller ID. The R controller has no equivalent ID. `XPT2046=READY` means the driver initialized. `XPT2046=TOUCHED` means it also received a filtered contact during normal operation. The serial tests report `xpt2046_ready` and `touch_seen` separately. A simulated gesture cannot set the hardware contact flag.

The startup line `[journal]` reports which storage mode the board could use and how many rows were restored. If the data partition isn't blank or recognized as a tracker log, the firmware leaves it alone. It uses a smaller preferences record when there is room. [Storage limits and counting](journal.md)

The network worker fetches traffic over HTTPS. A valid clock is required for certificate verification. Aircraft positions older than 60 seconds at fetch time, on-ground reports and missing coordinates are excluded. The tracker keeps the nearest 64 aircraft within 50 nautical miles and applies the display filters locally. Eligible live cards on either screen can request [routes and photos](info.md#aircraft-photos). One worker handles the traffic feed and both lookups in sequence. Only the main loop reads published buffers. The two scans and up to three image buffers live in PSRAM. **Montréal (auto)** uses the [Eastern daylight saving rules](https://nrc.canada.ca/en/certifications-evaluations-standards/canadas-official-time/time-zones-daylight-saving-time).

## Phone sessions

The touchscreen starts one local HTTP session at a time. **More → Live** serves the radar for ten minutes. **More → Wi-Fi** serves settings for five minutes. On a connected tracker, both use [http://flight-tracker.local/](http://flight-tracker.local/) or the displayed IP address. A browser can open the root URL directly or scan the same URL from the QR code. Both pages follow the language selected on the tracker.

The server checks the request host and local subnet. Anyone on that network can access the active page without a key, including reading and changing Home coordinates during setup. The tracker never returns the stored Wi-Fi password. Use a trusted network because HTTP does not encrypt the traffic.

Opening the connected dashboard leaves the ESP32 in station mode. The main loop keeps scheduling feed requests and uses the existing worker. Display settings apply in memory. A new Home goes through the same snapshot invalidation as a manual station change. The temporary setup network handles first-time pairing and network changes. Its handlers check which interface received the request. The Live session can only propose an airport from a current, visible flight. The physical screen must confirm changes.

## Saved location and units

The tracker stores the last chosen airport in a separate `last-airport` preference, keyed by airport code and the Home location at selection time. On startup it resolves the code in the installed directory. Missing, mismatched or invalid entries fall back to Home. Choosing Home clears the override. No Wi-Fi credentials are duplicated in this record.

The existing options record uses byte 6 for units. Values 0 and 1 retain Aviation and Metric. Value 2 enables Imperial. Changing display units leaves the flight calculations in their native units. The touchscreen saves changed settings after 1.2 seconds of inactivity. Airport selection is saved immediately.

## Clock and synchronization

The ESP32 requests UTC from `pool.ntp.org`, `time.cloudflare.com` and `time.google.com` on connection. Its SNTP callback hands the confirmed UTC timestamp to the main loop. The first confirmation since boot enables HTTPS traffic. The tracker can continue keeping time through a network interruption. A time-zone change does not change UTC, restart Wi-Fi or send coordinates to a time service.

**More → Clock & sync** shows local timestamps for the last confirmation and the next expected poll. The poll interval comes from the ESP32 service and is three hours on the tested build. The tracker shows a missing reply after 30 seconds and restarts synchronization two minutes after the start of a failed attempt. Manual requests share a 15-second cooldown. A fresh callback is required for success.

The [offline time zone data](zones.md) uses airport IDs for matching airport coordinates and a world grid for custom points. Auto mode follows the tracked location. Home uses the saved location. Both modes use Home for journal day boundaries. Fixed uses the chosen offset everywhere except the airport’s own time and the phone’s local timestamps. If an automatic lookup has no assigned zone or the date is outside the data range, the main clock falls back to UTC.

## Airport directory

The touchscreen and the phone share a compressed snapshot of the [OurAirports public-domain directory](https://ourairports.com/data/). The refresh tool includes open airports and seaplane bases with IATA codes, medium and large ICAO airports and other ICAO fields with scheduled service. It retains previously listed ICAO fields that remain open. All countries use the same rules. Heliports and closed fields are excluded.

The firmware includes [AirportData.h](../AirportData.h) and [AirportIndex.h](../AirportIndex.h). No download is needed to build or search them. On first use the touchscreen expands the directory and builds search keys using about 1.5 MiB of PSRAM. The index provides localized country ordering, city and code lookups and a coverage bit for every airport. Host tests compare those bits to the centered 10 NM map viewport for every directory entry. The phone downloads the same gzip data from the local setup address. No search terms are sent to a third party.

The separate `airport-lists` preference holds up to 32 favorite codes and 10 distinct recent codes. Using canonical airport codes keeps these lists independent of row order. Stars on the tracker save immediately. The setup page submits changed favorites with the rest of its form. Only tracking a matching airport updates Recent. Custom coordinates and browsing do not count as visits.

To refresh, run `python tools/airports.py --refresh`. To rebuild a specific snapshot, use `python tools/airports.py --source PATH_TO_AIRPORTS_CSV`. The generator records the source SHA-256, preserves the original tracking coordinates for the first four map centers and invokes `node tools/airport_index.mjs`. After rebuilding the [atlas](map.md) alone, run the Node command again to update the coverage index. After changing the directory, rebuild the [airfield and time-zone tables](airfields.md#rebuild-the-data). Recheck screen baselines and firmware size after changing either dataset.

## Run the checks

Install Python 3.9 or newer with Pillow, a C++17 compiler, zlib development headers (`zlib1g-dev` on Ubuntu) and Node.js. On Windows the script can call g++ in WSL Ubuntu-24.04. It looks for ArduinoJson 7.4.3 in `~/Documents/Arduino/libraries/ArduinoJson/src`. Use `--arduinojson PATH` to override this.

```sh
python tools/test.py
python tools/test.py --live CYQB
python tools/check_flash.py
```

The first command is offline. It checks airport search and switching, feed parsing, geometry, filters, the time change, map coverage, log recovery, dashboard validation, network recovery and the same touch sequence that runs on the board. It simulates 72 hours of radio and feed state changes, including a timer wrap, and exercises 100,000 randomized contacts across 2,000 changing scans. The second command resolves the airport from the embedded directory and adds one live query for Québec City. Substitute any included IATA or ICAO code. Using `--live` alone selects YUL. The third command verifies the actual ESP32-S3 application, partition table and offsets in the merged image without writing to the device. Run it after compiling in Maker Workshop. The generic Custom profile can report a larger limit than the installed flash.

The offline suite also runs the R startup code against simulated SPI, display and preference storage in [tests/xpt](../tests/xpt/boot.cpp). It checks startup with and without a held press, calibration after a restart, a missed center, timeouts, bus failure and unavailable or corrupt storage. The [gesture tests](../tests/resistive.cpp) feed raw positions and pressure through the shared touch handler. Use the [tester checklist](resistive.md) for physical alignment and pressure sensitivity.

The simulator renders the real RGB565 interface to 480 × 272 PNGs in `out/`. It compares the raw pixel hashes of deterministic screens against [the checked-in baselines](../tests/screens.json). Live network responses are excluded. If a layout change is intentional, inspect the PNGs first, then use `python tools/test.py --update-screens` and review the diff. Fonts are embedded. To rebuild them, run `python tools/fonts.py PATH_TO_DEJAVU_TTF_DIRECTORY` with DejaVu Sans and DejaVu Sans Bold.

To test the QR screens independently, install the optional `opencv-python` package and run `python tools/check_qr.py` after `python tools/test.py`. The decoder reads the 480 × 272 previews and checks the access point credentials, plain local and numeric URLs, photo link and both Maker Tools codes. The dashboard uses QR version 3-L with a four-module border and a maximum of 53 bytes.

For a preview with audio, install FFmpeg and run `python tools/test.py --intro`. It renders the startup sequence at 30 fps with Cabin welcome at source level and writes `out/intro.mp4`. The tracker applies the saved volume before sending samples to the optional P7 speaker. The preview does not measure the physical display's frame rate or speaker volume.

[IntroSoundData.h](../IntroSoundData.h) contains all 48,000 signed samples and the PCM checksum. A normal build needs no audio tools or external files. To embed a different three-second mono 16 kHz PCM16 recording, run `python tools/intro_sound.py PATH_TO_WAV` and review the level and fade tests.

The first intro preloads 192 ms of audio before starting the I2S clock. Cabin welcome ends with more than 600 ms of silence. After playback, the driver clears each DMA buffer automatically and continues clocking silence to avoid a pop from stopping the amplifier's clock. Replays and alerts reuse that channel. Skipping a note queues a 16 ms fade after the buffered audio.

The static Live page is stored with gzip compression. After changing the `R"VIEW` section of [WebDashboard.h](../WebDashboard.h), run `python tools/live_page.py` and commit the regenerated [LivePageData.h](../LivePageData.h). Both the desktop and browser tests compare the decompressed bytes to the source.

For browser touch testing, install Playwright Core with Chromium and run `node tests/dashboard.cjs`. This uses simulated HTTP responses. [Dashboard test details](web.md#developer-checks)

### Serial tests on the device

Enable firmware tests in Maker Workshop's AI integration. Close Wi-Fi setup. Discover the serial port and call `list_firmware_tests` at 115200 baud. Compare the reported build with the first nine hex digits of the compiled ELF's SHA-256. Supply that build, the exact firmware name and the discovered port to `run_firmware_test` or `run_firmware_test_suite`. Use a 45-second timeout for one test or 120 seconds for a suite with live checks.

| Name | Example parameters | Checks |
| --- | --- | --- |
| `touch` | `{}` | Touchscreen navigation, sync controls, time zone modes, night hours, selecting YQB, aircraft label taps, both About shortcuts, volume, mute, independent sound switches, replay and skip |
| `cards` | `{}` | Swipes, opening and closing a full-screen photo, page limits, multi-touch cancellation, flight updates, airport buttons, exact codes, phone proposals, returning to the flight, favorites, watch controls and units |
| `weather` | `{}` | Queries a fixed CYUL METAR over HTTPS on the network worker. Requires a live feed. Checks the station and observation age, limited to one request per minute. |
| `wifi` | `{}` | Starts and closes a temporary dashboard with an empty settings record. Checks the setup timer, mDNS startup, station mode, the same IP address and continuous association for five seconds. Close Live and setup before running this test |
| `station` | `{}` | Writes a station, airport favorites, recent airports, Imperial units, a UTC−03:30 offset and sound settings to temporary preference keys, reopens and verifies the records, then removes the keys |
| `media` | `{}` | Checks the color of a baseline JPEG and fine stripes in a progressive JPEG, entirely offline |
| `media` | `{"live":true}` | Requests a fixed route and photo, checks route geometry, decoding and credit, and reports the provider, pixel dimensions and byte count. Requires the live feed. Limited to one request per minute |
| `zoom` | `{}` | Replays an off-center pinch and verifies scale, drift, finger lift, range limits, saving and preset animation. Reports maximum drift in pixels and drawing time in microseconds. The draw timing excludes the panel transfer. |
| `airport` | `{"code":"CYQB","map":true}` | Types an IATA or ICAO code on the on-screen keyboard, confirms the selection, places a synthetic plane one nautical mile north, checks map coverage at 25 NM and returns home |
| `airport` | `{"code":"IPC","map":false}` | Checks the same flow in a compass-only area. Omit `map` to report coverage without asserting it |
| `clock` | `{}` | Requires a confirmed sync. Reports confirmation count, last and next UTC timestamps, validity, connection and expected interval in seconds |
| `clock` | `{"live":true}` | Requests **Sync now** and waits up to 30 seconds for a new SNTP confirmation. Wait for the first sync before running this check. The touchscreen cooldown applies |
| `health` | `{}` | Reads controller initialization and startup check results, clock, feed state, visible count, uptime, heap and PSRAM |
| `health` | `{"live":true}` | Requires synchronized time and a healthy feed less than 30 seconds old. Tests the dashboard payload and detail serialization for every visible plane. An empty successful scan is valid |

Example input for the suite's `tests` field

```json
[
  {"name":"touch","params":{}},
  {"name":"zoom","params":{}},
  {"name":"cards","params":{}},
  {"name":"station","params":{}},
  {"name":"media","params":{}},
  {"name":"wifi","params":{}},
  {"name":"weather","params":{}},
  {"name":"airport","params":{"code":"CYQB","map":true}},
  {"name":"clock","params":{}},
  {"name":"clock","params":{"live":true}},
  {"name":"health","params":{}}
]
```

Maker Workshop sends each command as one newline-terminated AMW v1 JSON request with a unique ID. A response with the same ID reports `passed` or `failed`. For a failed gesture, `first` gives the first failed check. An unknown airport or a map expectation that disagrees with the device fails the airport test. `health` reads the current tracker independently of the simulated airport. Opening a serial port may restart the board, so allow time for Wi-Fi and the first flight report before requiring a live feed.

The board decodes synthetic touch reports into an isolated view, journal and PSRAM framebuffer. It checks the four airport tabs, country jumps, stars, keyboard search, touch targets, held fingers, releases, pinch, drag, wake, both languages, the settings ranges and live sharing actions. The desktop suite also feeds simulated raw readings through the resistive filter, calibration and gesture handler. The serial zoom test injects two contacts into the shared gesture code even on an R build. The touch tests leave preferences, Wi-Fi, alerts and speaker output alone. Only the separate `station` test writes temporary keys (`test-airport`, `test-air-lists` and `test-options`). It refuses to overwrite existing keys. The online `media` test sends only the fixed examples `ACA418` to ADSBDB and `3C6444` to Planespotters.net with Airport-Data as a fallback. A change in third-party coverage can cause this test to fail. For a build without the test listener, set `FLIGHT_TOUCH_TESTS=0`.

A physical acceptance check should include finger alignment in the corners, simultaneous touches on the C model, single-contact range changes on the R model, display color, optional speaker output and a real phone session. Tap the intro to skip it. Open **More → About → Volume** to change the level or replay the animation. Host tests check mute and ten increasing levels for all three sounds and render five frames of the three-second sequence. Rebuild the portrait with `node tools/portrait.mjs PATH_TO_PORTRAIT_WEBP` and FFmpeg, using the Workshop [About page](https://thelastoutpostworkshop.github.io/about/) portrait.

The 33-byte `options-v5` record stores the mode in the former Eastern flag at byte 21. The fixed offset uses the floor hour at byte 13 and the additional minutes at byte 32. UTC−03:30 is stored as −4 and 30. The loader accepts `options-v1` through `options-v4`. The old automatic Eastern setting becomes Auto, and manual hours stay fixed. The earliest record has no automatic flag, so its default −5 becomes Auto. The next save writes the new format. The station test uses temporary keys.

Successful favorite, Watch and airport changes share a 48 ms tone with a soft attack and falling pitch. The confirmation switch starts enabled. It works independently of flight alerts and the intro, and respects the master volume. The touchscreen plays the tone when the switch is turned on so you can listen without changing a favorite.

The network worker scales the decoded JPEG into a 128 × 72 tile and a 480 × 272 view in PSRAM, preserving the aspect ratio. The full-screen view adds 255 KiB to each of at most three photo slots. A phone lookup skips the slot currently enlarged on the tracker. The tracker drops the compressed Planespotters preview after decoding and the phone loads the original preview URL directly. Only Airport-Data thumbnails use the local JPEG endpoint.

The [JPEG decoder](../PhotoDecoder.cpp) builds the JPEG-only, memory-only subset of [stb_image 2.34](https://github.com/nothings/stb/blob/1da9ade1e66195252114f5da497f244704a6c58d/stb_image.h). The [vendored header](../src/third_party/stb_image.h) includes the MIT license and has trailing whitespace removed. The worker limits input to 96 KiB for large previews and 32 KiB for fallback images. It checks dimensions before decoding, with a maximum side of 640 pixels and a total limit of 230,400 pixels. Metadata and image requests share a 7.5-second lookup budget. Only validated pairs of image and attribution URLs are accepted. The larger photo QR uses version 8-L to preserve links up to 192 bytes.

### Replay and the Explore screens

The rolling timeline keeps 241 scans of up to 64 aircraft in PSRAM. The main loop appends observations at most once every 15 seconds. The demo, interpolated positions and replay controls never write a second observation into the live journal. Changing coordinates clears all tracks. The phone timeline and path endpoints share the Live gate. They send relative points and ages, with a four-row page limit and at most 241 points per track.

The board uses the existing HTTPS worker for weather, behind traffic requests. It looks up a single airport ICAO code while the airport page is open. The network result is checked against the current station before publication. For generated tables and data licenses see [Airfields](airfields.md). Touch tests use their own PSRAM timeline and run through both audio-independent playback and the new screens without altering tracker settings.

### Observe a long run

Leave the tracker powered and connected. Start a serial monitor before timing the run and leave the connection open. Every five seconds the tracker reports uptime, free heap, minimum free heap, available PSRAM, frame count, feed status and journal availability. After the first hour, `[health]` reports completed hours, full hours without any successful feed, fetch totals and the change in hourly peak free heap relative to hour one. A falling peak warrants investigation. These measurements restart on reboot. To verify a physical 72-hour run, look for uninterrupted uptime and 72 completed hours. An accelerated desktop simulation only tests the scheduling and recovery logic.

## Resistive touchscreen development build

Both Maker Workshop profiles compiled with the bundled Arduino CLI. The JC4827W543R application used 3,644,400 bytes and the JC4827W543C application used 3,634,960 bytes in the standard local builds. Both passed the 4 MB flash layout check with the settings and journal offsets unchanged.

The startup simulation passed with AddressSanitizer and UndefinedBehaviorSanitizer. The desktop tests covered all eight axis arrangements, pressure filtering, wake, taps, drags, swipes and single-touch range changes. The full suite passed 1,300 touch checks, 105 screen comparisons and 13 QR checks.

**Physical verification is pending.** Neither build was uploaded for this check. The USB results below are from earlier capacitive builds.

## Worldwide atlas development build

Arduino Maker Workshop uploaded build `a94d382b8` to the JC4827W543C on COM8 and the running firmware reported the same ID. The application uses 3,634,944 of 3,932,160 bytes with 297,216 bytes free. Full flash erase was disabled.

All 206 serial requests passed. Each of the 200 airport codes selected its own map at 25 NM and returned to Home in the isolated test view. IPC used the compass. Across the airport, touch, flight card and zoom tests, the board completed 9,672 checks with 2,868 simulated taps and 2,893 rendered frames. The maximum pinch anchor drift was one pixel. Live traffic and the clock were healthy before and after the tests.

The [offline atlas](map.md) adds 145 regions. None of their centers previously had full-screen coverage at 10 NM. All 943 previously mapped airports keep coverage, and 1,127 more now have maps. The application grew by 304,416 bytes from the initial v1.5.0 development build. The USB partition layout is unchanged.

The desktop tests covered 200 maps in both themes, full and compact viewports, clipping, panning and all three range presets across 9,264 airports. The Maps tab and phone index agreed. The simulator matched 105 screens and all 13 QR checks passed. A separate run with AddressSanitizer and UndefinedBehaviorSanitizer passed. An independent rebuild from the cached sources reproduced the atlas. The decoded coordinates and bounds matched the uncompressed outlines for every region, including all 55 original regions.

Chromium exercised the dashboard in English and French at 360, 412 and 1,024 pixels. The Maps search used the generated coverage list and real directory to find SYD, NRT, GRU, JNB, DXB and MEX and to exclude IPC.

## v1.5.0 development build

Arduino Maker Workshop uploaded build `e1f123e66` over USB on COM8 with full erase disabled. The JC4827W543C confirmed the same build ID. The application uses 3,330,528 bytes of the 3,932,160-byte partition, leaving 601,632 bytes. NVS and journal offsets are unchanged.

All 15 serial requests passed. The board confirmed one automatic sync after startup. A manual request received a second confirmation in 1,086 ms. A separate status read reported the same new timestamp and a 10,800-second poll interval. These checks verified the scheduled interval without waiting three hours. The board had a live feed before and after the dashboard connectivity test.

The board passed 1,300 touch checks with 400 simulated taps and 390 rendered frames, 266 flight card checks and 66 zoom checks. Airport probes covered SYD, YQB and LHR. The temporary preferences test round-tripped UTC−03:30 and removed its keys.

The desktop suite matched 99 screens and decoded 13 QR codes. A second run with AddressSanitizer and UndefinedBehaviorSanitizer passed. The tests covered all 105 fixed offsets, seasonal changes, quarter-hour zones, journal midnight, lost connections, retry timing and timer rollover. Chromium tested English and French at 360, 412 and 1,024 pixels with simulated responses.

## v1.4.0 development build

Arduino Maker Workshop installed build `73368b369` on the JC4827W543C over USB on COM8. The running build ID matched the compiled ELF. The application uses 3,122,304 bytes, leaving 809,856 bytes free. The NVS and journal offsets are unchanged and full erase was disabled.

All 13 serial requests passed. The board completed 1,220 touch checks with 373 simulated taps and 363 rendered frames, plus 266 flight card checks, 66 zoom checks and three airport probes (SYD, YQB and LHR). It received a live CYUL weather report, retained its Wi-Fi association during the dashboard test and returned live traffic afterward. The touch tests use synthetic GT911 reports. They include timeline playback and scrubbing, collection cards, achievements and paging through Denver runways.

The desktop suite passed 90 screen comparisons and decoded 13 QR codes. A separate run with AddressSanitizer and UndefinedBehaviorSanitizer passed. Replay tests filled all 241 scans with 64 aircraft, exercised time rollover and checked repeated passes. Chrome tests used simulated responses in English and French at 360, 412 and 1,024 pixels. They tested filtering, history, path playback and session expiry.

## v1.3.0 verification record

### Direct dashboard access and language

Maker Workshop installed build `bdcac22ed` on COM8. The board reported the same build ID as the compiled ELF. The USB image uses 2,927,664 bytes and leaves 1,004,496 bytes free. The initial connectivity checks ran before the first live feed was ready. Once the tracker was online, all nine serial tests passed, including 1,099 automated touch checks and live health checks before and after the suite.

During a separate `wifi` test, Windows requested [http://flight-tracker.local/](http://flight-tracker.local/) and received the settings form directly with HTTP 200. The response header, HTML language and settings matched the board’s English selection. The test used empty settings and submitted no changes. The tracker kept its Wi-Fi connection and IP address, closed the server and continued receiving traffic.

Chrome tests at 360, 412 and 1,024 pixels used simulated responses to verify both dashboard modes in English and French with the opposite browser language. They covered reloads, the IP fallback, a saved language change and expired sessions. The simulator matched 75 screens and decoded 13 QR codes.

### Larger aircraft photos and Home labels

Maker Workshop installed build `442fc9197` on COM8 and the running build ID matched the compiled ELF. The USB image occupies 2,927,792 bytes, leaving 1,004,368 bytes free. All ten serial tests passed. The board decoded the baseline and progressive fixtures, completed 266 flight card checks and 1,099 touch checks, and maintained live traffic. The online test decoded a 53,966-byte, 420 × 280 Planespotters preview. The previous Airport-Data test fixture measured 199 × 133. The two fixtures use different aircraft.

The simulator matched 74 screens and decoded 12 QR codes, including the long photo link. AddressSanitizer and UndefinedBehaviorSanitizer passed the photo tests and QR length checks. Chrome tests at 360, 412 and 1,024 pixels used simulated responses to verify photo links, credit, direct image loading, the fallback and coordinate edits. The saved Home on the device was left untouched.

### Repeated dashboard saves

Arduino Maker Workshop installed build `f87f2b555` on COM8 with full erase disabled. The running ID matched the compiled ELF. The USB image occupies 2,912,336 bytes, leaving 1,019,824 bytes free. All eight serial tests passed. The tracker stayed connected during the Wi-Fi test and had a live feed before and after the suite. The 1,099 automated touch checks included two simulated Home changes in one setup session and the Done control.

Chrome reproduced the disabled Save button on the previous version. Browser tests with simulated tracker responses then passed in English and French at 360, 412 and 1,024 pixels. They covered repeat saves, changing coordinates, undoing a favorite, duplicate submission, a failed save and retry, Done, QR expiry and the separate hotspot restart. The desktop suite matched 71 screens and decoded 11 QR codes. The device tests used isolated state and did not submit the user's form.

### International airport directory

Arduino Maker Workshop installed build `daf90c4ba` on COM8 with full erase disabled. The running build ID matched the compiled ELF. The application occupies 2,908,320 bytes, leaving 1,023,840 bytes in the factory partition. The tracker restored 10 sightings and returned to live traffic.

All 15 serial tests passed. The touch test simulated 329 taps and passed 1,089 checks. The settings test saved and read back favorites and recent airports, then removed the temporary data. Seven airport tests covered IATA and ICAO codes, airports with and without maps, and an airport with only an ICAO code. Wi-Fi stayed connected through the dashboard test. Live feed and dashboard checks passed before and after the suite.

On the desktop, browsing all 236 countries and territories in English and French reached each of the 9,264 airports exactly once per language. The Maps tab matched all 943 airports covered at 10 NM. The simulator passed 69 screen comparisons and nine QR checks. AddressSanitizer and UndefinedBehaviorSanitizer reported no runtime errors. Browser tests used simulated tracker responses at widths of 360, 412 and 1,024 pixels.

### Cabin welcome and confirmation sounds

Maker Workshop installed build `b2fc3109e` on COM8. The running build matched the compiled ELF. The application occupies 2,814,928 bytes, leaving 1,117,232 bytes in the factory partition. The board restored 10 sightings and the previous 100% volume. The intro queued 48,000 samples and rendered 47 frames in 3.054 seconds.

All eight serial requests passed, including 1,025 touch checks, 254 flight card checks and the temporary audio settings round trip. The dashboard test kept Wi-Fi connected. The desktop suite passed 63 screen comparisons, nine QR checks and tests for silent endings and mute. Simulated I2S playback checked consecutive replays, mid-note skips and the confirmation samples. The physical speaker still needs a listening check for the reported end click.

### Sunrise, volume and full-screen aircraft photos

Arduino Maker Workshop installed build `7b81e5b8b` on COM8 with full erase disabled. The running build ID matched the compiled ELF. The USB image check measured 2,813,104 bytes in the 3,932,160-byte factory partition, leaving 1,119,056 bytes free. The tracker detected the GT911, restored 10 sightings and returned to live traffic.

All 10 serial requests passed. The touch, card, zoom and YQB tests completed 1,362 checks with 364 simulated taps and 390 frames. The card test opened and dismissed a synthetic photo, swiped across it and received a flight update while enlarged. The online media probe separately verified a route and decoded an 8,135-byte aircraft JPEG. The station test verified the saved audio settings and removed both temporary keys. Wi-Fi remained connected through the dashboard test. Live feed and dashboard checks passed before and after the suite.

On startup, I2S initialized at 50% volume and accepted all 48,000 samples. The display rendered 47 frames in 3.039 seconds. The embedded recording matched the chosen Sunrise WAV sample for sample. Speaker quality and physical finger alignment still need a hands-on check.

The desktop suite matched 63 screens and decoded nine QR codes. AddressSanitizer and UndefinedBehaviorSanitizer reported no runtime errors. Browser tests with simulated responses passed at 360, 412 and 1024 pixels, including photo enlargement, rotation, changing data, dismissal and restoring older settings backups.

### Initial USB layout and atlas

Arduino Maker Workshop installed build `44a63fef6` on COM8 with full erase disabled. The board reported 4 MiB of flash. The application occupies 2,712,096 of 3,932,160 bytes, leaving 1,220,064 bytes. The USB build check confirmed that NVS and the spotting log retained their offsets. The tracker restored 10 sightings from the short log, detected the GT911 and returned to live traffic.

All 64 serial requests passed. Each of the 55 airport centers selected its own region at 25 NM. Sydney used the compass. The touch, zoom, card and airport probes covered 3,454 checks, 994 simulated taps and 1,018 frames. The zoom anchor moved by at most one pixel. The station, JPEG and Wi-Fi checks passed, with live feed and dashboard serialization verified before and after the airport sweep.

The intro rendered 42 frames in 3.03 seconds on startup. The I2S driver initialized. The host tested the generated audio samples, but speaker output and physical touch alignment still need a hands-on check. The desktop suite passed 58 screen comparisons, decoded nine QR codes including the two About views, and verified centered 10 NM coverage for 943 airports. AddressSanitizer and UndefinedBehaviorSanitizer reported no runtime errors.

## v1.2.2 verification record

Arduino Maker Workshop installed `a32283693` over USB on COM8 with full erase disabled. The application image is 1,957,920 bytes, leaving 8,160 bytes in the current app slot. The board restored five sightings, detected the GT911 and resumed live tracking.

All 11 requests in the board suite passed. Synthetic input covered 1,288 checks across the general touch, flight card, zoom and airport tests. The checks included tapping either endpoint, cancelling while the flight updated or disappeared, switching to YQB, approving phone requests, and using both QR address options.

The `wifi` test opened and closed the actual local server. The station remained associated with the same IP throughout the five-second check, and Live health checks succeeded before and after. In a second test, the Windows host reached the board at `http://flight-tracker.local/` and received the public scan prompt without settings or network credentials.

All 48 screen comparisons passed. OpenCV decoded seven QR screens. Chromium tested the packed page, QR sign-in, settings and airport requests at three widths with simulated HTTP responses. AddressSanitizer and UndefinedBehaviorSanitizer reported no runtime errors. These checks did not involve scanning the physical screen with a handset or changing the user's network.

## v1.2.0 verification record

Maker Workshop uploaded build `02aaac165` by USB on COM8. The verified application is 1,921,280 bytes, leaving 44,800 bytes in each 1,966,080-byte slot. The flash layout and full erase setting stayed unchanged. The board recognized the GT911, restored five sightings using the short log and rejoined Wi-Fi.

All 11 serial requests passed. The touch, cards and zoom tests performed 830, 117 and 66 checks respectively. The three airport tests covered CYQB, CYUL and SYD. Together they ran 1,139 checks across 327 rendered frames. The station test recovered Québec City and Imperial after closing and reopening temporary storage, then verified cleanup. The media tests decoded a synthetic JPEG, resolved a live route and downloaded and decoded an 8,135-byte credited thumbnail. Live health checks before and after the online test serialized all 10 visible flights.

Live desktop queries returned 15 aircraft within 50 NM of YUL and 3 within 50 NM of YQB. Desktop testing passed 43 screen comparisons, simulated 72 hours of network changes and ran 100,000 randomized touch reports. AddressSanitizer and UndefinedBehaviorSanitizer reported no runtime failures. Headless Chromium exercised the four pages, rapid swipe-to-tap transitions and all three unit modes at widths of 360, 412 and 1024 pixels using simulated HTTP responses and the firmware's content security policies. These checks leave physical finger alignment and a real handset session for hands-on evaluation.

## v1.1.1 verification record

Maker Workshop installed build `962abade4` on a JC4827W543C over USB with the existing dual-slot layout. The board detected the GT911, restored five sightings and resumed live tracking. The `zoom` command passed 66 checks across 20 rendered frames. The map anchor drifted by at most one pixel in the simulated pinch. Timed draws averaged 49.3 ms and peaked at 66.0 ms. These are framebuffer timings before transfer to the physical display. The `touch` command passed 823 checks, the CYQB airport test passed 43 checks and `health` confirmed a live feed.

The host checks cover an interrupted range change, a 32-bit timer rollover, fractional distances in the phone radar and panning to all four corners at four scales in each of the five map regions. All 40 reference screens matched. Physical finger movement and perceived smoothness still need hands-on evaluation.

## v1.1.0 verification record

Maker Workshop flashed build `d047015c2` over USB with the existing 4 MB layout. The 1,886,496-byte application left 79,584 bytes in its slot. The device detected the GT911, rejoined Wi-Fi, restored five sightings from compact storage and reported live traffic. The application and the three malformed copies passed the update validation tests.

All 13 serial test requests passed. The touchscreen sweep ran 822 checks. Nine airport probes added 372 checks, including all 55 offline map regions (YUL, YQB, YYZ, JFK and LHR), nearby YHU and YMX, and compass fallback at SYD and YVR. Three health requests confirmed live traffic. These commands used synthetic touches and an isolated airport selection. The desktop suite also fetched live reports for Montréal, Québec City and Sydney, checked 40 screen baselines and tested the phone dashboard with simulated HTTP responses at three widths.

## v1.0.0 verification record

The JC4827W543C test build `02d4d84c7` was installed over USB using Maker Workshop. The board reported a 480 × 272 panel, GT911 detection and 8 MiB of PSRAM. It rejoined the saved Wi-Fi network, fetched traffic from adsb.fi and restored five sightings from compact storage after a reset.

The on-board touch test reported 710 passing checks, 202 synthetic taps and 199 rendered frames. The host suite covered 35 deterministic screen comparisons and 100,000 randomized contacts. The browser checks used three viewport widths. The recovery simulation covered 72 hours of simulated time. A physical 72-hour soak, finger alignment, speaker output, a phone on the local network and installation over Wi-Fi remain separate hardware checks.
