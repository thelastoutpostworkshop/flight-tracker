# Flight Tracker

A touchscreen display of nearby air traffic for the **JC4827W543C**. It starts at Montréal–Trudeau (YUL) with a 25 nautical mile radius. A Wi-Fi connection brings in flight reports from [adsb.fi](https://adsb.fi/). No API key or radio receiver is needed.

![Flight Tracker radar showing simulated flights around YUL](docs/radar.png)

## First start

1. Power on the board. **DEMO** indicates simulated traffic. Try tapping a plane or opening **Flights**.
2. Tap **Wi-Fi**. On a phone, join the temporary `Flight-XXXX` network with the password shown on the display. Stay connected if the phone warns that the network has no internet.
3. Open **http://192.168.4.1/** on the phone. Enter the name and password for a secured 2.4 GHz network.
4. Keep YUL, choose YYZ, LHR or JFK, or enter decimal coordinates and a short label. Use negative values for west longitude and south latitude.
5. Tap **Save and restart**. The tracker connects to Wi-Fi, synchronizes UTC for HTTPS and loads nearby aircraft. **LIVE** shows the time since the last successful fetch.

The setup network accepts one client and closes on cancel, save or after five minutes. Each session has a new password. Reopen **Wi-Fi** to change location while keeping the saved network. The board stores settings in its own NVS namespace. Anyone with physical access to the flash may be able to read them. The selected coordinates are sent to adsb.fi. Wi-Fi credentials stay off Git and the serial console.

## Touch controls

| Control | Action |
| --- | --- |
| Radar | Show the north-up view. The small target marks the tracking location. |
| Aircraft | Tap a blue plane to select it. The gold plane matches the detail panel. A ring without a plane means the track is unknown. |
| Left and right arrows | Step through nearby aircraft in order of distance. |
| Flights | Browse four flights per page. Tap a row to locate it on the radar. |
| Range | Cycle through 10, 25 and 50 NM without another network request. |
| Wi-Fi | Configure the network or location. Cancel returns to the radar. |

![Flight list in demo mode](docs/flights.png)

The panel shows callsign, aircraft type, registration, altitude in feet, ground speed in knots, distance in nautical miles and ground track in degrees clockwise from true north. An arrow marks a climb or descent of at least 100 ft/min. A missing callsign falls back to registration or aircraft address. Missing measurements show `--`.

## Data and connectivity

The firmware queries the [adsb.fi public v3 radius endpoint](https://github.com/adsbfi/opendata) over HTTPS about every 15 seconds. It keeps up to 64 nearest contacts within 50 NM. Reports flagged as on the ground, lacking coordinates or reporting a position older than 60 seconds are skipped. The board uses the last reported positions without extrapolation.

A network or feed error replaces **LIVE** with a status message. Retries back off to five minutes. The last snapshot expires after 90 seconds. The tracker never switches to simulated aircraft during an outage. Check 2.4 GHz coverage and the saved credentials for **Wi-Fi offline**. For **NTP unavailable**, check that the network allows time synchronization. Setup can take a few seconds to start if a download is already in progress.

Data from [adsb.fi](https://adsb.fi/) is for personal, noncommercial use under the [provider's terms](https://github.com/adsbfi/opendata#terms). Coverage and update times vary. For hobby observation only. Do not use for navigation or collision avoidance.

## Build and upload

Open this folder in VS Code with Arduino Maker Workshop. Choose the **jc4827w543c** profile in `sketch.yaml`, compile, select the board's USB serial port and upload. Upload replaces the installed application. The profile uses Huge APP and leaves full flash erase disabled. A different partition layout can affect existing filesystem data.

| Hardware | Configuration |
| --- | --- |
| ESP32-S3 | Arduino-ESP32 3.3.12, 4 MB QIO flash, OPI PSRAM, native USB CDC |
| NV3041A | 480 × 272 IPS, 32 MHz QSPI. CS 45, clock 47, D0–D3 on 21, 48, 40, 39. Backlight 1 |
| GT911 | Capacitive touch, SDA 8, SCL 4, INT 3, reset 38 |
| Libraries | GFX Library for Arduino 1.7.0, TAMC_GT911 1.0.2, ArduinoJson 7.4.3 |

This profile targets the **C** model. The **R** model has a different touch controller.

## Test

**On the board**, use Maker Workshop's reset and serial capture at 115200 baud. Look for `GT911=OK`, a nonzero PSRAM size, and `[check] parser + touch reports + framebuffer PASS`. Every five seconds the board reports its build ID, rendered frame count, tap count, mode, visible count and free heap. After setup, `[feed] adsb.fi OK` confirms a successful on-board fetch. The startup check injects synthetic touch reports. Confirm physical touch by tapping **Flights** and checking that the tap counter increases.

**On a computer**, use Python 3 with Pillow, a C++17 compiler and ArduinoJson 7.4.3 headers. Windows can use g++ in WSL Ubuntu-24.04. The default include path is `~/Documents/Arduino/libraries/ArduinoJson/src`. Override it with `--arduinojson PATH`.

```sh
python tools/test.py
python tools/test.py --live
```

The first command exercises the parser, geometry, selection, touch reports, pagination and display bounds offline. It renders the firmware's RGB565 frames to PNG files in `out/`. The second adds one verified HTTPS request for YUL and renders the result with the same parser and screen code. No flight data is required in the repository.

Fonts are pre-rendered from DejaVu Sans. See [FONT-LICENSE.txt](FONT-LICENSE.txt). To rebuild the glyph tables, run `python tools/fonts.py PATH_TO_DEJAVU_TTF_DIRECTORY`.
