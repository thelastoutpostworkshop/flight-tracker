# Flight Tracker

See which aircraft just flew over your neighborhood. Flight Tracker shows nearby traffic on the **JC4827W543C touchscreen**, with a live view you can also open on your phone. It uses Wi-Fi and public flight reports from [adsb.fi](https://adsb.fi/). You don't need an API key, a subscription or a separate receiver.

![Full-screen map of Montréal with sample aircraft](docs/map-full.png)

## Find the plane you just heard

1. Tap **Nearby → Overhead**. If an aircraft is within 2 nautical miles of your tracking point, the nearest one appears first.
2. Check the **bearing** to know where to look. North is 0°, east is 90°, south is 180° and west is 270°. Distance is measured horizontally from your tracking point.
3. Tap the aircraft for its registration, airline and model. Tap **Route & pass details** to see its possible route and how close it may come. Choose **Locate** to return to that aircraft on the radar.

| Next predicted pass | Aircraft details |
| --- | --- |
| ![Next predicted pass](docs/overhead.png) | ![Air Canada aircraft card](docs/detail.png) |

**Next pass** shows the next aircraft predicted to come within 2 nautical miles over the next 15 minutes. **Nearest** appears when there's no qualifying pass. Estimates assume the plane keeps its current speed and direction. Results follow your range and filters. **Last contact** means the position may be out of date.

## Connect for the first time

A new tracker shows simulated flights marked **DEMO**. Use these flights to try the map, spotting log and flight cards. The clock, live phone radar and route lookups need Wi-Fi. If your tracker already shows **LIVE**, your saved network is working.

1. Open **More → Wi-Fi**. Join the temporary `Flight-XXXX` network on your phone using the password shown on the touchscreen. Stay connected if your phone warns that the network has no internet.
2. Open [192.168.4.1](http://192.168.4.1/) in your phone browser. Enter the name and password of a secured 2.4 GHz Wi-Fi network. To change networks, uncheck **Keep saved Wi-Fi** first.
3. Open **Tracking location**. Choose an airport or keep Montréal–Trudeau (YUL), the default. For overhead alerts at home, enter your own latitude and longitude. In Montréal, longitude is negative. The tracker sends the selected coordinates to adsb.fi when it requests flights.
4. Tap **Save and restart**. Reconnect your phone to your usual Wi-Fi. After the clock synchronizes, the tracker checks for flights about every 15 seconds.

## Switch airports

Tap the location in the top-left corner of **Radar** or open **More → Airports**. For Québec City, tap **YQB → Track airport**. The first page also has Montréal–Trudeau (YUL), Saint-Hubert (YHU) and Mirabel (YMX).

| Airport shortcuts | Québec City Jean Lesage International |
| --- | --- |
| ![First four airports in the touchscreen directory](docs/airports.png) | ![Sample flights over the Québec City map](docs/map-yqb.png) |

- **Search city or code** opens the keyboard. Try `QUEBEC`, `JEAN LESAGE`, `YQB` or `CYQB`. Tap the suggested airport or **Results** to see all matches. You can leave out accents.
- **World** switches to **Canada** and back. **Reset** clears both the search and filter. The [offline directory](docs/development.md#airport-directory) includes 9,264 airports in 236 countries and territories, including 484 in Canada. Live flights still need Wi-Fi.
- **Home** returns to your saved location. Restarting does the same. Switching airports keeps your clock settings, favorites and spotting totals. Trails start fresh when you move to a different location.
- To keep an airport after restarting, open **More → Wi-Fi**, join the setup network and choose it under **Tracking location** on your phone. Leave **Keep saved Wi-Fi** checked and tap **Save and restart**. [Phone setup guide](docs/web.md#choose-a-home-airport)

## Explore the touchscreen

| Tap | What you'll find |
| --- | --- |
| **Radar** | The selected aircraft in gold, live flight details and arrows to switch aircraft. |
| **Nearby** | Flights ordered by distance. Tap a row to locate the aircraft or its right arrow for details. Tap **All** to cycle between aircraft categories. |
| **Spotter** | Recent sightings, matching favorites and a curated selection of distinctive aircraft. |
| **Stats** | Today's totals, 7-day and 30-day summaries, most common airlines and your collection of aircraft types. |
| **More** | Airports, display, filters, units, clock, language, phone views and Wi-Fi setup. |

### Read the radar

![Radar with sample flights around YUL](docs/radar.png)

- Tap **Map** to show the area around Montréal, Québec City, Toronto Pearson, London Heathrow or New York JFK. Other areas use the compass. The small target is your tracking point.
- Tap **Full** to enlarge the map. Put two fingers around the area you want to see. Spread them to zoom in or pinch them together to zoom out. The point between your fingers stays in place until you reach a map edge. Drag with one finger to pan.
- Pinching lets you stop anywhere between 10 and 50 nautical miles. Tap the range button to cycle through **10, 25 and 50 NM**. After a restart the tracker uses the closest preset on the zoom scale.
- Select a plane and tap **Follow** to keep it centered. Tap **Center** to return to the current tracking point. Tap **Fit off** to adjust the range automatically. Tap **Auto off** to cycle through aircraft every 10, 20 or 30 seconds. Cycling pauses while following a plane.
- Teal aircraft are below 10,000 ft, blue aircraft are between 10,000 and 25,000 ft, and violet aircraft are higher. Gray means altitude is unknown. Zoom in to see a gold dotted line projecting one minute of travel when estimated motion is enabled and the selected aircraft has recent speed and heading data.
- **LIVE** shows how long ago the last update arrived. **EST** means the tracker can move aircraft between reports. Estimates stop after 20 seconds. If the feed stops updating, old traffic disappears after 90 seconds.

### Keep a spotting journal

| Today's sightings | Aircraft collection |
| --- | --- |
| ![Spotting statistics](docs/stats.png) | ![Aircraft types collected](docs/types.png) |

Tap **+ Favorite aircraft** or **+ Favorite airline** on a flight card. To watch a model, tap **Route & pass details → Watch**. You can watch one type at a time. Under **More → Spotting**, turn on alerts, choose altitude filters or switch to metric units. Sound requires an optional speaker and starts off.

In **More → Extras → Keep sightings**, choose **Session**, **1 day** (the default), **7 days** or **30 days**. Choose 30 days to build a monthly history. Shortening the period removes older entries from the log. The 7-day and 30-day views add up daily counts, so a plane seen on three dates counts three times.

The tracker keeps up to 128 recent aircraft while running and saves about once an hour. Check the bottom of **Stats** to see what survives a restart. **Short log** keeps the latest 10 sightings, daily totals and leading types and airlines when the larger storage area is unavailable. **RAM only** or **Session** means the current sightings are temporary. [How the log is saved](docs/journal.md)

### Leave it on your desk

![Ambient clock with nearest aircraft](docs/ambient.png)

Open **More → Extras** for **Ambient**, which displays a clock and the nearest matching aircraft, or **Slideshow**, which cycles through aircraft. Tap anywhere to return. You can also switch to French here. **Plus → Options → Langue** switches back to English.

The clock follows Montréal daylight saving time by default. Set a fixed UTC offset under **More → Clock** for a different time zone. **More → Display** controls brightness, automatic night dimming and sleep. The first tap wakes a sleeping screen.

### Use your phone

- **More → Live** opens a read-only radar for ten minutes on your home Wi-Fi. On your phone, open the displayed address and enter the eight-digit code. Tap **< Radar** to keep sharing while using the tracker, or **Stop sharing** to close access. Use a trusted network because the connection uses HTTP.
- **More → Wi-Fi** pauses tracking and opens a temporary network for changing settings, backing them up or installing an update. Keep backups private. They include your tracking coordinates and omit Wi-Fi credentials, favorites and sightings.

[Phone radar, backups and wireless updates](docs/web.md)

## If the screen looks empty

- **No aircraft** can mean a quiet area. Increase the range, check the altitude filter and return the category on Nearby to **All**.
- **No map** means your current view extends beyond the offline map. Zoom in or center the view.
- **Wi-Fi offline** means the tracker is trying to reconnect. Use **More → Wi-Fi** if your network or password changed.
- **NTP unavailable** means the tracker needs network time. Check that the Wi-Fi network has internet access and allows clock synchronization.

Flight coverage varies. Route matches from [ADSBDB](https://www.adsbdb.com/) can be missing or outdated. YUL arrival and departure labels are estimates. This is a hobby display for personal, noncommercial use under the [adsb.fi terms](https://github.com/adsbfi/opendata#terms). Do not use it for navigation or collision avoidance.

[Installation and developer guide](docs/development.md) · [Aircraft and route data](docs/info.md) · [Map credits](docs/map.md) · [Font license](FONT-LICENSE.txt)
