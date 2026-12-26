# Flight Tracker

See which aircraft just flew over your neighborhood. Flight Tracker shows nearby traffic on the **JC4827W543C touchscreen**, with a live view you can also open on your phone. It uses Wi-Fi and public flight reports from [adsb.fi](https://adsb.fi/). You don't need an API key, a subscription or a separate receiver.

![Full-screen map of Montréal with sample aircraft](docs/map-full.png)

## Find the plane you just heard

1. Tap **Nearby → Overhead**. If an aircraft is within 2 nautical miles of your tracking point, the nearest one appears first.
2. Check the **bearing** to know where to look. North is 0°, east is 90°, south is 180° and west is 270°. Distance is measured horizontally from your tracking point.
3. Tap the aircraft to open **Overview**. Swipe left to **Flight** for its possible route and closest pass. Tap **Locate** to return to that aircraft on the radar.

**Next pass** shows the next aircraft predicted to come within 2 nautical miles over the next 15 minutes. **Nearest** appears when there's no qualifying pass. Estimates assume the plane keeps its current speed and direction. Results follow your range and filters. **Last contact** means the position may be out of date.

## Explore a flight

On **Radar**, tap **Details** or tap the selected plane again. Swipe left or right across the card, or tap a tab. The page stays open as the readings refresh.

| Overview | Flight |
| --- | --- |
| ![Overview with airline, model and registration](docs/detail.png) | ![Sample flight from Montréal to Québec City](docs/flight.png) |
| Identify the airline, model, registration and approximate age. When a photo appears, tap it to see it full screen. Tap again to return to the same flight. | See the possible airport pair, progress, distance remaining and estimated arrival. The gold marker shows the reported position. |
| **Telemetry** | **Technical** |
| ![Reported speeds, headings and altitudes](docs/telemetry.png) | ![Aircraft identification, signal and weather readings](docs/technical.png) |
| Compare ground speed with airspeed, check the climb or descent rate and see the selected altitude and heading. | Check the owner, aircraft address, transponder code, wind, temperature and signal strength. |

**Track a flight's airport** by tapping the departure or arrival airport on **Flight**, then **Track airport**. For example, tap **YQB** on a Montréal–Québec City flight to see traffic near Jean Lesage. **Cancel** takes you back to the flight. The tracker remembers the new airport and keeps your saved Home. The buttons appear when a live flight has a route match.

A dash means the reading is unavailable. The route line connects the airports directly. Arrival time assumes the aircraft keeps its current ground speed and flies directly to the destination. The tracker shows UTC and the phone shows local time. [How to read flight details](docs/info.md)

**Upgrading to v1.3?** Use [USB installation](docs/development.md#install-over-usb). The extra maps use the flash space previously reserved for wireless updates.

## Connect for the first time

A new tracker shows simulated flights marked **DEMO**. Use these flights to try the map, spotting log and flight cards. The clock, live phone radar, photos and route lookups need Wi-Fi. If your tracker already shows **LIVE**, your saved network is working.

1. Open **More → Wi-Fi**. Scan the Wi-Fi QR with your phone to join the temporary `Flight-XXXX` network. Stay connected if your phone warns you there's no internet.
2. Scan the second QR to open the dashboard. Tap **Open dashboard** on the tracker if the first QR is still showing. Enter the name and password of a secured 2.4 GHz Wi-Fi network.
3. Open **Tracking location**. Choose an airport or keep Montréal–Trudeau (YUL), the default. For overhead alerts at home, enter your own latitude and longitude. In Montréal, longitude is negative. The tracker sends the selected coordinates to adsb.fi when it requests flights.
4. Tap **Save and restart**. Reconnect your phone to your usual Wi-Fi. After the clock synchronizes, the tracker checks for flights about every 15 seconds.

## Switch airports

Tap the location in the top-left corner of **Radar** or open **More → Airports**. For Québec City, tap **YQB → Track airport**. The first page also has Montréal–Trudeau (YUL), Saint-Hubert (YHU) and Mirabel (YMX).

| Airport shortcuts | Québec City Jean Lesage International |
| --- | --- |
| ![First four airports in the touchscreen directory](docs/airports.png) | ![Sample flights over the Québec City map](docs/map-yqb.png) |

- **Search city or code** opens the keyboard. Try `QUEBEC`, `JEAN LESAGE`, `YQB` or `CYQB`. Tap the suggested airport or **Results** to see all matches. You can leave out accents.
- **World** switches to **Canada** and back. **Reset** clears both the search and filter. The [offline directory](docs/development.md#airport-directory) includes 9,264 airports in 236 countries and territories, including 484 in Canada. Live flights still need Wi-Fi.
- **Track airport** remembers your choice across restarts. If you select YQB today, the tracker starts at YQB next time. **Home** returns to your saved location and remembers that choice too.
- To change **Home**, use [Tracking location on your phone](docs/web.md#choose-a-home-airport). Changing Home starts the tracker there. Switching airports keeps your clock settings, favorites and spotting totals. Trails start fresh when you move.

## Offline maps

Look for **Map** beside an airport in the search results. Tap the airport to see the widest preset that fits on the full screen. **Offline map** means all three ranges work. **Map at 25 NM** means you can use 25 or 10 NM. **Radar only** means you can still track flights on the compass.

The tracker has **55 built-in maps**. Each covers a region around the airport listed below, including nearby airports. For example, Montréal–Trudeau's map also covers Saint-Hubert and Mirabel. At 10 NM, **943 airports** in the directory have full-screen map coverage. The maps stay on the tracker. Live flights need Wi-Fi.

| Vancouver (YVR) | San Francisco (SFO) | Amsterdam (AMS) |
| --- | --- | --- |
| ![Vancouver with sample flights](docs/map-YVR.png) | ![San Francisco Bay with sample flights](docs/map-SFO.png) | ![Amsterdam Schiphol with sample flights](docs/map-AMS.png) |

### Canada · 18 maps

| Province | Airport and search code |
| --- | --- |
| Québec | Montréal–Trudeau **YUL**, Québec City **YQB**, Saguenay–Bagotville **YBG**, Sept-Îles **YZV**, Rouyn-Noranda **YUY**, Gaspé **YGP** |
| Ontario | Ottawa **YOW**, Toronto Pearson **YYZ** |
| British Columbia | Vancouver **YVR**, Kelowna **YLW** |
| Alberta | Calgary **YYC**, Edmonton **YEG** |
| Saskatchewan | Saskatoon **YXE**, Regina **YQR** |
| Manitoba | Winnipeg **YWG** |
| New Brunswick | Moncton **YQM** |
| Nova Scotia | Halifax **YHZ** |
| Newfoundland and Labrador | St. John's **YYT** |

### United States · 21 maps

| Area | Airport and search code |
| --- | --- |
| Northeast | Boston **BOS**, New York Kennedy **JFK**, Philadelphia **PHL** |
| Washington and Southeast | Washington Dulles **IAD**, Atlanta **ATL**, Charlotte **CLT**, Nashville **BNA**, Orlando **MCO**, Miami **MIA** |
| Midwest | Chicago O'Hare **ORD**, Detroit **DTW**, Minneapolis–St. Paul **MSP** |
| Texas | Dallas–Fort Worth **DFW**, Houston Bush **IAH** |
| Mountain West and Southwest | Denver **DEN**, Salt Lake City **SLC**, Las Vegas **LAS**, Phoenix **PHX** |
| Pacific Coast | Seattle–Tacoma **SEA**, San Francisco **SFO**, Los Angeles **LAX** |

### Europe · 16 maps

| Country | Airport and search code |
| --- | --- |
| Austria | Vienna **VIE** |
| Denmark | Copenhagen **CPH** |
| France | Paris Charles de Gaulle **CDG** |
| Germany | Berlin Brandenburg **BER**, Frankfurt **FRA**, Munich **MUC** |
| Ireland | Dublin **DUB** |
| Italy | Milan Malpensa **MXP**, Rome Fiumicino **FCO** |
| Netherlands | Amsterdam Schiphol **AMS** |
| Portugal | Lisbon **LIS** |
| Spain | Barcelona **BCN**, Madrid **MAD** |
| Switzerland | Zürich **ZRH** |
| Türkiye | Istanbul **IST** |
| United Kingdom | London Heathrow **LHR** |

## Explore the touchscreen

| Tap | What you'll find |
| --- | --- |
| **Radar** | The selected aircraft in gold, live flight details and arrows to switch aircraft. |
| **Nearby** | Flights ordered by distance. Tap a row to locate the aircraft or its right arrow for details. Tap **All** to cycle between aircraft categories. |
| **Spotter** | Recent sightings, matching favorites and a curated selection of distinctive aircraft. |
| **Stats** | Today's totals, 7-day and 30-day summaries, most common airlines and your collection of aircraft types. |
| **More** | Airports, display, filters, units, clock, language, phone views and Wi-Fi setup. Tap **About** for [volume, intro replay and Maker Tools](#about-and-sound). |

### Read the radar

![Radar with sample flights around YUL](docs/radar.png)

- Tap a **plane or its label** to select it. Tap the selected plane, callsign or altitude again to open its flight details.
- Tap **Map** to show the [offline map](#offline-maps) around your airport. The small target is your tracking point. Tap **Radar** to switch back to the compass.
- Tap **Full** to enlarge the map. Put two fingers around the area you want to see. Spread them to zoom in or pinch them together to zoom out. The point between your fingers stays in place until you reach a map edge. Drag with one finger to pan.
- Pinching lets you stop anywhere between 10 and 50 nautical miles. Tap the range button to cycle through **10, 25 and 50 NM**. After a restart the tracker uses the closest preset on the zoom scale.
- Select a plane and tap **Follow** to keep it centered. Tap **Center** to return to the current tracking point. Tap **Fit off** to adjust the range automatically. Tap **Auto off** to cycle through aircraft every 10, 20 or 30 seconds. Cycling pauses while following a plane.
- Teal aircraft are below 10,000 ft, blue aircraft are between 10,000 and 25,000 ft, and violet aircraft are higher. Gray means altitude is unknown. Zoom in to see a gold dotted line projecting one minute of travel when estimated motion is enabled and the selected aircraft has recent speed and heading data.
- **LIVE** shows how long ago the last update arrived. **EST** means the tracker can move aircraft between reports. Estimates stop after 20 seconds. If the feed stops updating, old traffic disappears after 90 seconds.

### Choose your units

Open **More → Spotting → Units** and tap the arrows to switch. On the phone setup page, choose **Radar & flights → Units**. The tracker remembers your choice and the live phone view uses the same units.

| Mode | Altitude | Speed | Distance | Vertical rate | Temperature | Pressure |
| --- | --- | --- | --- | --- | --- | --- |
| Aviation (default) | ft | kt | NM | ft/min | °C | hPa |
| Metric | m | km/h | km | m/s | °C | hPa |
| Imperial | ft | mph | mi | ft/min | °F | inHg |

Changing units keeps your tracking location and the same area in view. For example, the 25 NM preset spans about 29 miles or 46 km from the center.

### Keep a spotting journal

| Today's sightings | Aircraft collection |
| --- | --- |
| ![Spotting statistics](docs/stats.png) | ![Aircraft types collected](docs/types.png) |

Tap **+ Aircraft** or **+ Airline** at the bottom of any flight page to add a favorite. Tap **Watch** to get alerts for the displayed aircraft type. You can watch one type at a time. Under **More → Spotting**, choose an altitude filter or turn on **Visual alerts**. To hear a tone with each alert, open **Speaker** and turn on **Alert sounds**.

In **More → Extras → Keep sightings**, choose **Session**, **1 day** (the default), **7 days** or **30 days**. Choose 30 days to build a monthly history. Shortening the period removes older entries from the log. The 7-day and 30-day views add up daily counts, so a plane seen on three dates counts three times.

The tracker keeps up to 128 recent aircraft while running and saves about once an hour. Check the bottom of **Stats** to see what survives a restart. **Short log** keeps the latest 10 sightings, daily totals and leading types and airlines when the larger storage area is unavailable. **RAM only** or **Session** means the current sightings are temporary. [How the log is saved](docs/journal.md)

### Leave it on your desk

![Ambient clock with nearest aircraft](docs/ambient.png)

Open **More → Extras** for **Ambient**, which displays a clock and the nearest matching aircraft, or **Slideshow**, which cycles through aircraft. Tap anywhere to return. You can also switch to French here. **Plus → Options → Langue** switches back to English.

The clock follows Montréal daylight saving time by default. Set a fixed UTC offset under **More → Clock** for a different time zone. **More → Display** controls brightness, automatic night dimming and sleep. The first tap wakes a sleeping screen.

### Use your phone

Connect your phone to the same trusted Wi-Fi as the tracker. Choose a screen and scan its QR code. The link opens `flight-tracker.local` and signs you in automatically. If your phone can't find that name, tap **Use IP address** and scan the new QR.

- **More → Live** shares the radar for ten minutes. On **Flight**, tap an airport, send it to the tracker and confirm on the touchscreen within 30 seconds. Tap **Stop sharing** on the tracker to end access.
- **More → Wi-Fi** opens settings for five minutes. While you're connected, live tracking continues. **Save settings** applies changes without restarting. Use **Change Wi-Fi** only to pair with another network.

Both links use local HTTP. Keep your screen and QR codes private. [Phone dashboard, network setup and backups](docs/web.md)

## About and sound

Tap **More → About** to check the version, replay the intro or scan the QR code for [Maker Tools](https://thelastoutpostworkshop.github.io/makertools/). You'll find **About** between **Live** and **Wi-Fi**. The shortcut in **Extras** still works.

| Startup | About | Speaker volume |
| --- | --- | --- |
| ![Passenger jet climbing over the airport at dawn](docs/intro.png) | ![The Last Outpost Workshop portrait and Maker Tools QR](docs/about.png) | ![Volume bar with switches for the intro, alerts and confirmations](docs/sound.png) |

**Cabin welcome** is a soft two-note chime that plays through the optional speaker during the three-second startup animation. Tap anywhere to skip it. Wi-Fi connects in the background.

Open **More → About → Volume** or **More → Spotting → Speaker**. The tracker remembers your choices.

- Tap the bar or use **−** and **+** to adjust the volume in 10% steps. The default is **50%**. Set it to **0%** to mute everything.
- **Confirmation sounds** gives you a short, quiet tone when you add or remove a favorite, start or stop watching an aircraft type, or switch airports. It starts on. Turn it off and back on to hear a sample. Swiping, zooming and refreshing the radar stay silent.
- **Intro sound** and **Alert sounds** have their own switches. The intro starts on and flight alerts start silent.
- Tap **Replay intro** to try the new level. You can also [adjust sound from your phone](docs/web.md#save-your-settings).

## If the screen looks empty

- **No aircraft** can mean a quiet area. Increase the range, check the altitude filter and return the category on Nearby to **All**.
- **No map** means your current view extends beyond the offline map. Zoom in or center the view.
- **Wi-Fi offline** means the tracker is trying to reconnect. Open **More → Wi-Fi** if the network or password changed. If the tracker is still connected, select **Change Wi-Fi** and follow the two setup scans.
- **NTP unavailable** means the tracker needs network time. Check that the Wi-Fi network has internet access and allows clock synchronization.

Flight coverage varies. Opening live details can send the callsign to [ADSBDB](https://www.adsbdb.com/) for a route and the aircraft address and registration to [Airport-Data](https://airport-data.com/api/doc/) for a photo. Matches can be missing or outdated. YUL arrival and departure labels are estimates. This is a hobby display for personal, noncommercial use under the [adsb.fi terms](https://github.com/adsbfi/opendata#terms). Do not use it for navigation or collision avoidance.

[Installation and developer guide](docs/development.md) · [Aircraft and route data](docs/info.md) · [Map credits](docs/map.md) · [Font license](FONT-LICENSE.txt)
