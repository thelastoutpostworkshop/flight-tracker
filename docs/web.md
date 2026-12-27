# Use Flight Tracker on your phone or computer

Bookmark [http://flight-tracker.local/](http://flight-tracker.local/). The same address opens the radar or settings, depending on which screen you choose on the tracker.

1. Join the same trusted Wi-Fi network as the tracker.
2. On the touchscreen, open **More → Live** to share the radar for ten minutes or **More → Wi-Fi** to edit settings for five minutes.
3. Open your bookmark, type the address in your browser or scan the QR code. If the page is already open, reload it.

The dashboard follows the language selected on the tracker. Use **More → Extras → Language** to switch to French or **Plus → Options → Langue** to switch to English.

If the name doesn't work, tap **Use IP address** on the tracker and open the displayed address. Guest Wi-Fi can block communication between devices. For a tracker without a Wi-Fi connection, see [first connection](#first-connection-or-a-different-network).

**Who can connect?** Anyone on the same local network can open the active page without a code. Live shares current flight data and the last hour of passes for this tracking point, including reports collected before sharing and outside your radar filters. Setup lets visitors see and change settings, including your Home coordinates. The tracker never sends your saved Wi-Fi password to the browser. Use a trusted network because local HTTP traffic is unencrypted.

## Live radar

![Phone radar with simulated traffic](phone-live.png)

1. Open **More → Live** on the tracker, then open [http://flight-tracker.local/](http://flight-tracker.local/). Tap **< Radar** on the tracker to keep sharing while using it.
2. Tap an aircraft, a row or **Aircraft details**. Swipe inside the card or tap **Overview**, **Flight**, **Telemetry** or **Technical**. Tap **×** to collapse the card. Filter by callsign, aircraft identifier, registration or type. The list starts with the nearest aircraft.
3. **Close view** clears the radar in that browser tab. Reload the page to reconnect while Live is active. Tap **Stop sharing** on the tracker to end access for everyone.

| Identify the aircraft | Check its route |
| --- | --- |
| ![Phone overview with sample aircraft](phone-overview.png) | ![Possible route and estimated arrival on the phone](phone-flight.png) |
| **Read the instruments** | **Inspect the report** |
| ![Phone telemetry](phone-telemetry.png) | ![Phone technical readings](phone-technical.png) |

These examples use simulated data. **Flight** estimates arrival in the phone's time zone. Opening a live card can trigger [route and photo lookups](info.md#aircraft-photos). Your phone selection is independent of the touchscreen.

When **Overview** shows an aircraft photo, tap it to fill the screen. Tap again to return to the same flight. Tap the photographer's name for the source page.

### Replay a flight on your phone

In **Live**, tap **History**. Choose a time window and **All flights** or **Overhead**. Each time is the closest report, shown in your phone's time zone. Tap a flight and press **Play**. Drag the slider through individual reports or tap **Closest pass**. Use **History** to return to the list and **Live** to return to current traffic.

| Select a pass | Replay its path |
| --- | --- |
| ![History timeline with sample passes](phone-history.png) | ![Recorded path on the phone](phone-replay.png) |

Playback uses points relative to the tracker. The browser receives no saved Home coordinates from the replay endpoints. Restarting the device or changing the tracking coordinates clears its timeline. [More about replay](replay.md)

### Track a departure or arrival airport

Open **Flight** and tap either airport. Review the airport and tap **Send**. Leave the touchscreen on **Radar** or **Live** and tap **Track airport** within 30 seconds. The tracker checks the current flight and resolves the exact airport code in its directory. If there's no matching code, the tracking location stays as it was. You can also tap the airport directly on the touchscreen. **Cancel** returns to your previous view.

![Requesting an airport change on the phone](phone-request.png)

The tracker continues fetching traffic. Every five seconds the phone reads the latest observations that match the tracker's range and filters. The radar is centered on the tracking location with north up. It shows measured positions. Aircraft disappear when reports become stale or unavailable.

Live closes after ten minutes, when the tracker disconnects or changes IP address, or when you open setup. The display name and relative positions can reveal your tracking location. Visitors cannot approve an airport change or access settings through Live.

## Wi-Fi setup

### When the tracker is connected

Open **More → Wi-Fi** on the tracker, then open [http://flight-tracker.local/](http://flight-tracker.local/). The tracker keeps its current connection and continues fetching traffic.

1. Edit your settings and tap **Save settings**. The changes take effect immediately.
2. Keep editing and save again as often as you need. The five-minute timer on the tracker starts when you open setup. Saving doesn't reset it.
3. Tap **Done** on the phone or tracker to return to Radar. If you make another edit, save it to bring back **Done** on the phone. To discard unsaved edits, tap **Done** on the tracker, or **Cancel** before the first save.

Once the timer runs out, the tracker returns to Radar with your last saved settings. To make more changes, open **More → Wi-Fi** again and reload the page.

![Dashboard settings on the same Wi-Fi network](phone-lan.png)

### First connection or a different network

If the tracker is offline, **More → Wi-Fi** starts a temporary network. If you're already connected, tap **Change Wi-Fi** to start it.

1. Scan the first QR to join `Flight-XXXX`. You can also use the displayed network name and password. Stay connected if the phone warns about internet access.
2. Scan the dashboard QR that appears after you connect. **Open dashboard** switches to that QR manually. You can also visit [192.168.4.1](http://192.168.4.1/) on the temporary network.
3. Uncheck **Keep saved Wi-Fi** if necessary and enter the new network details. Select **Save and restart**, then return your phone to its usual Wi-Fi.

Only one phone can join the temporary WPA2 network. It has a new password each time. The tracker pauses flight polling in this mode and never sends your saved Wi-Fi password to the browser.

## Settings

### Choose a home airport

| Tracking location | Airports in the Netherlands |
| --- | --- |
| ![Home location and four airport tabs](dashboard.png) | ![Worldwide filtered to the Netherlands](phone-airports.png) |

Open **Tracking location** to see your saved Home, even if you're currently watching a different airport. Your phone gets the directory from the tracker, so you can search without internet access.

On the tracker, open **More → Airports** and look at the **Home** button along the bottom.

| Home at an airport | Home at custom coordinates |
| --- | --- |
| ![Home button shows Airport YUL](airports.png) | ![Home button shows Coordinates](home-coordinates.png) |
| The airport code and coordinates match a directory entry. | The tracker shows **Coordinates** or your custom display name. |

**If you see an unexpected airport code**, check the latitude and longitude on your phone. An older version could leave an airport code in **Display name** after you entered your own coordinates. If the numbers are correct, change just the name to `HOME` and tap **Save settings**. The factory example for YUL is `45.470600, -73.740800`.

To track flights above your house, enter your latitude and longitude in decimal degrees. Use a minus sign for south or west. Editing the numbers clears the previous airport code. Choose a name or leave it blank for `LOCAL`. The tracker sends the selected coordinates to [adsb.fi](https://adsb.fi/) for live traffic.

- **Worldwide** lets you browse by country or territory. Leave **All countries** selected to search the entire directory by country, city, airport name or code. Try `Amsterdam`, `Schiphol`, `AMS` or `EHAM`.
- **Favorites** shows up to 32 airports in the order you added them. Tap the star beside any result to add or remove it, then **Save settings**. Starring an airport leaves Home unchanged.
- **Recent** shows the last 10 distinct airports you tracked, newest first.
- **Maps** lists 2,070 airports with [offline map coverage](../README.md#offline-maps) at 10 NM.

Search within any tab or selected country. Tap an airport's name to fill in the coordinates and display name, then save to set Home.

On the touchscreen, **Track airport** remembers the airport after restart. **Home** switches back to the location saved on your phone and keeps it active after restart. Setup always shows Home. Saving a new Home starts tracking there. Changing only units or display settings keeps the last airport. If you're in **DEMO**, choosing an airport on the screen and tapping **Wi-Fi setup** fills in the new airport on the phone.

| Search by ICAO code | Check the location before switching |
| --- | --- |
| ![Search for London Heathrow by ICAO code on the touchscreen](airport-keys.png) | ![Confirm London Heathrow on the touchscreen](airport-confirm.png) |

### Save your settings

- Choose **Keep saved Wi-Fi** to edit settings without re-entering credentials. Before a network has been saved, **Stay in demo mode** lets you adjust display and tracking settings alone.
- If the airport is missing, enter your own decimal coordinates. The selected location is sent to [adsb.fi](https://adsb.fi/) during live tracking.
- Under **Radar & flights → Units**, choose **Aviation** (knots and nautical miles), **Metric** (km/h and kilometers) or **Imperial** (mph and miles). This also sets units for the live viewer. [All conversions](../README.md#choose-your-units)
- Under **Sound → Speaker volume**, set the tracker's optional speaker from **0%** (muted) to **100%**. Choose **Intro sound** for Cabin welcome and **Audible alerts** for flight alerts. To hear alerts, also enable **Spotting alerts → Aircraft alerts**.
- **Confirmation sounds** controls the quiet tone for favorites, Watch and airport changes. Saving a new Home location or watched type from the dashboard on your usual Wi-Fi also plays the tone on the tracker.
- Change the radar, flight cycling, display, sleep schedule and alert options. The watch field accepts an aircraft type code of up to six letters or digits. Clear it to remove the watch.
- Use **Save settings** on your usual Wi-Fi. The separate setup network offers **Save and restart** for network changes.

### Choose the tracker’s clock

Open **Display, clock & sleep → Main clock**. Choose **Auto** to follow Radar, **Home** to keep your saved location’s time, or **Fixed UTC offset** for a year-round offset in 15-minute steps. Set the night hours in the same section and save. The live viewer on your phone keeps using your phone’s local time.

![Clock mode and night hours on the phone](phone-clock.png)

Check the last time-server reply or request a new one on the touchscreen under [More → Clock & sync](../README.md#set-the-clock-and-time-zone).

### Back up or restore settings

Open **Backup & restore** and tap **Download backup**. This exports the current form, including unsaved settings, as `flight-tracker.json`. Keep the file private because it contains your Home coordinates. Wi-Fi names, passwords, the last touchscreen airport selection, all favorites, recent airports and sightings are excluded.

Choose the file under **Restore from backup**. The page checks the settings and fills the form only after the entire file passes validation. If an older backup lacks the volume, intro or confirmation controls, the form keeps their current values. Older backups with automatic Montréal time switch to Auto. A saved fixed offset stays fixed. Review the location, clock, alerts, volume, retention and display before saving. To discard unsaved changes, close setup on the touchscreen. A restored setup needs a saved or newly entered Wi-Fi network for live tracking.

## Firmware

Starting with v1.3, use [USB installation](development.md#install-over-usb) for firmware changes. The space formerly reserved for wireless updates now holds additional maps. The dashboard still lets you back up, restore and save settings.

## Developer checks

Run `node tests/web.mjs` to exercise the embedded JavaScript with a simulated browser form. The `testWeb()` desktop checks cover option migration, session expiry, serialization of up to 64 contacts, flight details, filtered contacts and stale scans. They do not write to a device.

For an optional touch test in headless Chromium, run `node tests/dashboard.cjs` from the repository root with Playwright Core and its matching Chromium installed. You can supply an absolute path to the `playwright-core` module as the first argument. The test opens the embedded pages by URL and checks the tracker's English and French language settings, airport browsing, repeated saves, backup and restore, live selection, airport requests, all four flight pages, swipes, units, photo credits, session expiry, filtering, stale reports and connection loss. It uses simulated network responses at widths of 360, 412 and 1,024 pixels and saves screenshots as `out/phone*.png`.
