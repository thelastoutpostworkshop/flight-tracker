# Use your phone with Flight Tracker

If the tracker already has Wi-Fi, join the same trusted network on your phone. Open **More → Live** for the radar or **More → Wi-Fi** for settings. Scan the QR on the touchscreen. The dashboard opens at `flight-tracker.local` with a temporary link. You don't need to type a code.

If the name fails to resolve, tap **Use IP address** and scan again. Guest Wi-Fi can block communication between devices. The local pages use HTTP, so use a network you trust and keep the QR link private. The sample screens below show simulated sessions. Use the QR on your own tracker.

## Live radar

![Phone radar with simulated traffic](phone-live.png)

1. Open **More → Live** and scan the QR. Tap **< Radar** to keep sharing while using the tracker.
2. Tap an aircraft, a row or **Aircraft details**. Swipe inside the card or tap **Overview**, **Flight**, **Telemetry** or **Technical**. Tap **×** to collapse the card. Filter by callsign, aircraft identifier, registration or type. The list starts with the nearest aircraft.
3. **Lock view** forgets the link and removes traffic from that browser tab. End the session on the tracker to turn off access for everyone.

| Identify the aircraft | Check its route |
| --- | --- |
| ![Phone overview with sample aircraft](phone-overview.png) | ![Possible route and estimated arrival on the phone](phone-flight.png) |
| **Read the instruments** | **Inspect the report** |
| ![Phone telemetry](phone-telemetry.png) | ![Phone technical readings](phone-technical.png) |

These examples use simulated data. **Flight** estimates arrival in the phone's time zone. **Overview** can show a photo. Tap the photographer's name for the source page. Opening a live card can trigger [route and photo lookups](info.md#aircraft-photos). Your phone selection is independent of the touchscreen.

### Track a departure or arrival airport

Open **Flight** and tap either airport. Review the airport and tap **Send**. Leave the touchscreen on **Radar** or **Live** and tap **Track airport** within 30 seconds. The tracker checks the current flight and resolves the exact airport code in its directory. If there's no matching code, the tracking location stays as it was. You can also tap the airport directly on the touchscreen. **Cancel** returns to your previous view.

![Requesting an airport change on the phone](phone-request.png)

The tracker continues fetching traffic. Every five seconds the phone reads the latest observations that match the tracker's range and filters. The radar is centered on the tracking location with north up. It shows measured positions. Aircraft disappear when reports become stale or unavailable.

Live closes after ten minutes, five invalid keys, disconnection, a change of local network address or opening setup. The browser removes the temporary key from the address bar and keeps it in memory while the viewer is open. Reloading may require a new scan. Traffic includes the display name and relative positions, which can reveal the tracking location. The phone cannot approve an airport change or access settings through Live.

## Wi-Fi setup

### When the tracker is connected

Open **More → Wi-Fi** and scan the dashboard QR. The tracker keeps its current connection and continues fetching traffic. Change settings, then tap **Save settings**. The tracker applies your changes and returns to Radar. **Cancel** closes the dashboard without saving. An unused link expires after five minutes.

![Dashboard settings on the same Wi-Fi network](phone-lan.png)

### First connection or a different network

If the tracker is offline, **More → Wi-Fi** starts a temporary network. If you're already connected, tap **Change Wi-Fi** to start it.

1. Scan the first QR to join `Flight-XXXX`. You can also use the displayed network name and password. Stay connected if the phone warns about internet access.
2. Scan the dashboard QR that appears after you connect. **Open dashboard** switches to that QR manually. You can also visit [192.168.4.1](http://192.168.4.1/) on the temporary network.
3. Uncheck **Keep saved Wi-Fi** if necessary and enter the new network details. Select **Save and restart**, then return your phone to its usual Wi-Fi.

Only one phone can join the temporary WPA2 network. It has a new password each time. The tracker pauses flight polling in this mode and never sends your saved Wi-Fi password to the browser.

## Settings

### Choose a home airport

| Quick picks | Canadian airports |
| --- | --- |
| ![Tracking location and five airport shortcuts](dashboard.png) | ![Canada filter with YUL, YHU, YMX and YQB](phone-airports.png) |

Open **Tracking location**. Tap **YQB** for Québec City Jean Lesage International, or **Montréal** for local airports. **Canada** narrows the results to Canadian airports. Use **Worldwide** to search the full directory. Enter a city, airport name or code such as `CYQB`. Tap a result to fill in the coordinates and display name. The tracker sends the directory to the phone on first search. Searching works without internet access.

On the touchscreen, **Track airport** remembers the airport after restart. **Home** switches back to the location saved on your phone and keeps it active after restart. Setup always shows Home. Saving a new Home starts tracking there. Changing only units or display settings keeps the last airport. If you're in **DEMO**, choosing an airport on the screen and tapping **Wi-Fi setup** fills in the new airport on the phone.

| Search by ICAO code | Check the location before switching |
| --- | --- |
| ![Search for CYQB on the touchscreen](airport-keys.png) | ![Confirm Jean Lesage on the touchscreen](airport-confirm.png) |

### Save your settings

- Choose **Keep saved Wi-Fi** to edit settings without re-entering credentials. Before a network has been saved, **Stay in demo mode** lets you adjust display and tracking settings alone.
- If the airport is missing, enter your own decimal coordinates. The selected location is sent to [adsb.fi](https://adsb.fi/) during live tracking.
- Under **Radar & flights → Units**, choose **Aviation** (knots and nautical miles), **Metric** (km/h and kilometers) or **Imperial** (mph and miles). This also sets units for the live viewer. [All conversions](../README.md#choose-your-units)
- Change the radar, flight cycling, display, sleep schedule and alert options. Automatic Montréal time handles seasonal time changes. Turn this off to use the fixed UTC offset. The watch field accepts an aircraft type code of up to six letters or digits. Clear it to remove the watch.
- Use **Save settings** on your usual Wi-Fi. The separate setup network offers **Save and restart** for network changes.

### Back up or restore settings

Open **Backup & restore** and tap **Download backup**. This exports the current form, including any unsaved edits, as `flight-tracker.json`. Keep the file private because it contains the tracking coordinates. It includes the Home location and units. Wi-Fi names, passwords, access codes, the last touchscreen airport selection, favorites and sightings are excluded.

Choose the file under **Restore from backup**. The page checks the settings and fills the form only after the entire file passes validation. Review the location, alerts, retention and display before saving. To discard imported changes, cancel on the touchscreen. A restored setup needs a saved or newly entered Wi-Fi network for live tracking.

## Firmware

The first upgrade from v0.1 requires USB. Its single application partition cannot stage an over-the-air update. Install the `jc4827w543c` build with Arduino Maker Workshop using the dual-slot `min_spiffs` layout. This preserves the NVS location but changes the filesystem region. Back up any external filesystem data you need before changing layouts.

Use [USB installation](development.md#install-over-usb) for normal updates. Wireless installation is available only on the temporary setup network. The dashboard on your home Wi-Fi has no firmware controls.

1. Build for the same JC4827W543C profile, using the 4 MB dual-slot layout.
2. Open **Firmware** on the local dashboard. Select `build/build_jc4827w543c/flight-tracker.ino.bin`. Merged flash images, bootloaders and ZIP packages are unsuitable.
3. Confirm you trust the file, then choose **Install firmware**. Unsaved changes on the Settings tab will be lost.
4. Keep the device powered through installation. After the restart, reconnect your phone to the usual Wi-Fi network. To verify the running build, compare the build ID in the 115200 baud serial log with the beginning of the compiled ELF file's SHA-256 hash.

The first half of the progress bar shows transfer into PSRAM. The tracker checks slot capacity, the ESP32-S3 application header, the tracker compatibility marker, segment bounds and the appended SHA-256 digest before writing the inactive slot. These checks detect mistakes and corruption. They do **not** authenticate the publisher. Use a build you trust.

The second half shows installation. Arduino Update verifies the application before switching the boot slot. If a transfer stops, reopen setup and try again. A pending image runs startup checks including the touch controller and framebuffer before confirmation. If the checks fail and a previous valid slot exists, the tracker can return to that image. Keep a known working build for USB recovery if the device does not start.

## Developer checks

Run `node tests/web.mjs` to exercise the embedded JavaScript with a simulated browser form and mock upload responses. The `testWeb()` desktop checks cover option migration, session expiry and lockout, serialization of up to 64 contacts, flight details, filtered contacts, stale scans, slot size, app headers and marker validation. They do not write to a device.

For an optional touch test in headless Chromium, run `node tests/dashboard.cjs` from the repository root with Playwright Core and its matching Chromium installed. You can supply an absolute path to the `playwright-core` module as the first argument. This loads the firmware's HTML with test values, intercepts network requests and verifies the embedded airport directory, a simulated YQB save, English and French setup controls, backup and restore, simulated updates, QR sign-in, connected settings changes, live selection, airport requests, all four pages, swipes, three unit modes, photo credits, expired link rejection, filtering, stale reports and connection loss at widths of 360, 412 and 1024 pixels. These checks use simulated network responses. The test saves screenshots as `out/phone*.png`.

After compiling the tracker, run `python tools/check_ota.py` from the repository root. Pass an optional application file path to check a different build. This compiles the device's C++ preflight checks with a desktop C++17 compiler and verifies the image footer with Python's SHA-256 implementation. The tests use temporary copies for the wrong-chip, truncated and corrupted-footer cases. The original file stays unchanged.

The firmware checks use the documented [Espressif image format](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/advanced-topics/firmware-image-format.html) and [application descriptor](https://docs.espressif.com/projects/esp-idf/en/v6.0.1/esp32s3/api-reference/system/app_image_format.html).
