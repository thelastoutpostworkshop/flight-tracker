# Flight Tracker · 0.6.0

Track nearby aircraft on the JC4827W543C touchscreen. Live reports come from [adsb.fi](https://adsb.fi/) over Wi-Fi. No API key or separate radio receiver is required. The default center is Montréal–Trudeau (YUL), with a 25 nautical mile radius.

![Full map of Montréal with simulated traffic and altitude labels](docs/map-full.png)

## Start here

**Upgrading from v0.1** requires one USB upload using the `jc4827w543c` profile. The new dual-slot layout keeps the settings partition at the same address. Your saved Wi-Fi network and tracking location carry over. The filesystem region shrinks to 128 KB. Back up any unrelated filesystem data before changing the partition table.

**First use** starts with simulated flights labeled **DEMO**. Tap **More → Wi-Fi & web dashboard**. Join the temporary `Flight-XXXX` network from your phone using the password displayed on the tracker. Stay connected when warned that the network lacks internet access.

Open **http://192.168.4.1/** on your phone. Enter a secured 2.4 GHz Wi-Fi network and choose a tracking center. You can use the YUL, YYZ, LHR or JFK presets, or enter your own decimal coordinates. Longitudes west of Greenwich and latitudes south of the equator are negative. Choose **Save and restart**. The tracker synchronizes its clock and fetches traffic every 15 seconds when connected.

The [local dashboard](docs/web.md) also controls display preferences, tracking and alerts. It opens only on demand and pauses tracking while active. The setup network accepts one phone, rotates its password on each session and closes on cancel, save or five minutes of inactivity outside an update. The saved home Wi-Fi password never appears on the page or in the logs. Treat the board and its flash as private.

## Using the touchscreen

| Control | What it does |
| --- | --- |
| Radar | Return to the split view. North is up and the small center target is your chosen location. |
| Map or Radar | Switch between the offline map and compass. If **No map** appears, the compass stays usable. A closer zoom may bring a custom location into coverage. |
| Full | Expand the view and show altitude labels alongside callsigns when space permits. Use **Back** to return. |
| Plane | Tap to select. Tap the selected plane, callsign in full screen or detail panel to open its aircraft card. The arrows beside **Details** step through aircraft. |
| Flights | Browse in distance order. Tap a row to find it on the radar, or its right edge to open details. |
| 25 NM | Cycle through 10, 25 and 50 NM. The equivalent kilometer ranges appear in metric mode. |
| Log | Browse recent sightings, favorites and special aircraft. Tap a sighting for its saved information. |
| More | Change settings on four tabs or open the phone dashboard. |

![Split radar](docs/radar.png)
![Aircraft details](docs/detail.png)

### Radar and map

The selected flight is gold. Other aircraft are teal below 10,000 ft, blue up to 25,000 ft and violet above that. Unknown altitudes are gray. An empty ring indicates unavailable ground track. Labels yield to aircraft in crowded areas. **Auto** on the full view cycles the selection every 10, 20 or 30 seconds. Tapping a control restarts the timer.

**LIVE** age is the time since the last successful fetch. **EST** indicates estimated motion between reports. The tracker projects recent positions using reported ground speed and track for at most 20 seconds after the report. Turn this off under **More → Radar**. The panel, filters, trails and alerts use observations. Trails hold up to 12 samples and break after a long gap or large jump.

The offline [map atlas](docs/map.md) includes water, urban areas, selected airports, runway orientations and landmarks around Montréal, Toronto, London Heathrow and New York JFK. Other locations work with the compass. Water layer attribution is **Source: EC JRC/Google**. See the atlas notes for Natural Earth, OurAirports, landmark credits and regeneration instructions.

### Aircraft details and spotting

The [aircraft card](docs/info.md) includes identification, a silhouette, altitude, ground speed, distance, vertical speed and a climb, descent or level indicator. It uses 96 operator codes, 34 airline marks and 145 aircraft type entries, with text or generic fallbacks. **Schedule** is a possible airport pair from [ADSBDB](https://www.adsbdb.com/), requested for eligible live callsigns when details are open. A flight can be diverted or unmatched. No route history is stored.

Use the two buttons at the bottom of the card to save or remove a favorite aircraft or airline. Up to 16 of each survive restart. The Favorites tab shows matching recent sightings. **Special** uses a curated set of distinctive types, including historic and firefighting aircraft. It does not measure statistical rarity.

**Log** holds the latest observation for up to 128 aircraft in memory. The daily counters show unique aircraft addresses (up to 4,096), peak aircraft in a scan, overhead passes and unique special aircraft. They count all retained reports within 50 NM regardless of the display filter. Counters reset at local midnight on the next scan. History and counters start fresh on reboot.

Alerts mark aircraft entering a 2 NM circle, returning favorites and newly seen special types. The tracker uses a 2.5 NM exit threshold to reduce repeat alerts. Only one alert appears per 15 seconds. **Speaker** is off by default. Enabling it previews a short chirp on an optional speaker attached to P7. Sleep silences alerts.

![Spotting log](docs/log.png)
![Day theme](docs/map-day.png)

### Settings

- **Display** selects night, day or automatic theme, five brightness levels, scheduled dimming and sleep. Automatic dimming uses the clock. It reduces brightness to 20% during the chosen night hours.
- **Radar** controls labels, trails, motion estimates and automatic flight selection.
- **Spotting** controls visual and speaker alerts, altitude filtering and aviation or metric units.
- **Clock** sets the fixed UTC offset and night hours. The default is UTC−5, 22:00 to 07:00. Adjust the offset manually for daylight saving time. Matching start and end hours disable the night window.
- Sleep can start after 5 or 15 idle minutes, or after 30 idle seconds at night. The first tap wakes the panel without activating a control. Tracking continues during sleep.

## Build and update

Open the repository in VS Code with Arduino Maker Workshop. Select **jc4827w543c**, compile, choose the detected local USB port and upload. The profile in [sketch.yaml](sketch.yaml) pins Arduino-ESP32 3.3.12, GFX Library for Arduino 1.7.0, TAMC_GT911 1.0.2 and ArduinoJson 7.4.3.

| Component | Configuration |
| --- | --- |
| ESP32-S3 | 4 MB QIO flash, 8 MB OPI PSRAM, native USB CDC, full erase disabled |
| Partitions | `min_spiffs`, two 1,966,080-byte application slots |
| NV3041A | 480 × 272 IPS, 32 MHz QSPI. CS 45, clock 47, D0–D3 on 21, 48, 40, 39. Backlight 1 |
| GT911 | Capacitive touch, SDA 8, SCL 4, INT 3, reset 38 |
| Optional audio | I2S bit clock 42, word select 2, data 41 |

This profile is for the capacitive **C** model. The resistive **R** model needs a different touch driver.

For later updates open the dashboard's **Firmware** tab and choose the trusted application file `build/build_jc4827w543c/flight-tracker.ino.bin`. Leave power connected. See [wireless update instructions and recovery](docs/web.md). File validation checks image compatibility and integrity. It cannot identify a trusted publisher.

## Automated tests

**Arduino Maker Workshop** can run the `touch` test over native USB at 115200 baud. Enable firmware tests in its AI integration settings. Discover the board and its announced firmware and build with `list_firmware_tests`, then request `run_firmware_test` for that exact build and test name with empty parameters. Close the setup page first. Opening serial may reset the board.

The test uses a separate view, log and PSRAM framebuffer. It sends 43 synthetic contacts through the GT911 report decoder, including releases, held fingers, out-of-bounds coordinates and a multitouch rejection. It checks navigation, selection, map, zoom, favorites, settings and wake behavior without saving preferences, playing audio, joining a network or uploading firmware. It also checks the controller was detected. The test cannot verify finger alignment or the physical LCD. For distribution, set the build define `FLIGHT_TOUCH_TESTS=0` to omit the serial test interface.

Startup logs identify the build, GT911, PSRAM, OTA slot status and parser self-check. Look for `[feed] adsb.fi OK` to verify a live fetch. If **NTP unavailable** persists, check network time access. Fetch errors back off to five minutes. A stale snapshot disappears after 90 seconds. Live mode never substitutes demo data.

**Desktop tests** use Python 3.9+, Pillow, a C++17 compiler, ArduinoJson 7.4.3 headers and Node.js for the dashboard checks. Windows can use g++ in WSL Ubuntu-24.04. Override the default `~/Documents/Arduino/libraries/ArduinoJson/src` with `--arduinojson PATH`.

```sh
python tools/test.py
python tools/test.py --live
python tools/check_ota.py
```

The first command runs the same touch sequence plus 12,000 randomized contacts across 240 changing traffic scans. It also checks rendering, map coverage, feed parsing, route filtering, alerts, clock and dashboard. It saves 480 × 272 previews in `out/`. The second adds a single live YUL request and preview. The third checks a compiled application and rejects negative test cases without touching a board.

## Data sources

[adsb.fi](https://adsb.fi/) provides the live feed for personal, noncommercial use under its [terms](https://github.com/adsbfi/opendata#terms). Queries include the selected coordinates. The tracker keeps up to 64 nearest contacts, skips on-ground reports and discards missing coordinates or positions older than 60 seconds at fetch time. Coverage and update intervals vary. This is a hobby display. Do not use it for navigation or collision avoidance.

See [aircraft and route credits](docs/info.md), [map credits](docs/map.md) and [DejaVu Sans license](FONT-LICENSE.txt). Generated assets are included. Run `python tools/fonts.py PATH_TO_DEJAVU_TTF_DIRECTORY` only to rebuild the glyph tables.
