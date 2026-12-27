# Flight Tracker

See which aircraft just flew over your neighborhood. Flight Tracker shows nearby traffic on the **JC4827W543C touchscreen**, with a live view you can also open on your phone. It uses Wi-Fi and public flight reports from [adsb.fi](https://adsb.fi/). You don't need an API key, a subscription or a separate receiver.

![Full-screen map of Montréal with sample aircraft](docs/map-full.png)

## Find the plane you just heard

1. Tap **Nearby → Overhead**. If an aircraft is within 2 nautical miles of your tracking point, the nearest one appears first.
2. Check the **bearing** to know where to look. North is 0°, east is 90°, south is 180° and west is 270°. Distance is measured horizontally from your tracking point.
3. Tap the aircraft to open **Overview**. Swipe left to **Flight** for its possible route and closest pass. Tap **Locate** to return to that aircraft on the radar.

If the screen says **Next pass**, **Nearest** or **Last contact**, see [How Nearby works](#how-nearby-works).

## Explore a flight

On **Radar**, tap **Details** or tap the selected plane again. Swipe left or right across the card, or tap a tab. The page stays open as the readings refresh.

| Overview | Flight |
| --- | --- |
| ![Overview with airline, model and registration](docs/detail.png) | ![Sample flight from Montréal to Québec City](docs/flight.png) |
| Identify the airline, model, registration and approximate age. Tap the photo to see it full screen. Tap **Photo QR** to open the photographer's page on your phone, or tap the image again to return to the flight. | See the possible airport pair, progress, distance remaining and estimated arrival. The gold marker shows the reported position. |
| **Telemetry** | **Technical** |
| ![Reported speeds, headings and altitudes](docs/telemetry.png) | ![Aircraft identification, signal and weather readings](docs/technical.png) |
| Compare ground speed with airspeed, check the climb or descent rate and see the selected altitude and heading. | Check the owner, aircraft address, transponder code, wind, temperature and signal strength. |

**Track a flight's airport** by tapping the departure or arrival airport on **Flight**, then **Track airport**. For example, tap **YQB** on a Montréal–Québec City flight to see traffic near Jean Lesage. **Cancel** takes you back to the flight. The tracker remembers the new airport and keeps your saved Home. The buttons appear when a live flight has a route match.

A dash means the reading is unavailable. The route line connects the airports directly. Arrival time assumes the aircraft keeps its current ground speed and flies directly to the destination. The tracker shows UTC and the phone shows local time. [How to read flight details](docs/info.md)

**Upgrading to v1.3?** Use [USB installation](docs/development.md#install-over-usb). The extra maps use the flash space previously reserved for wireless updates.

## Connect for the first time

A new tracker shows simulated flights marked **DEMO**. Use these flights to try the map, spotting log and flight cards. The clock, live phone radar, photos and route lookups need Wi-Fi. If your tracker already shows **LIVE**, your saved network is working.

1. Open **More → Wi-Fi**. Scan the Wi-Fi QR with your phone to join the temporary `Flight-XXXX` network. Stay connected if your phone warns you there's no internet.
2. Open [http://192.168.4.1/](http://192.168.4.1/) or scan the second QR on the tracker. Enter the name and password of a secured 2.4 GHz Wi-Fi network.
3. Open **Tracking location**. Choose an airport or keep Montréal–Trudeau (YUL), the default. For overhead alerts at home, enter your own latitude and longitude. In Montréal, longitude is negative. The tracker sends the selected coordinates to adsb.fi when it requests flights.
4. Tap **Save and restart**. Reconnect your phone to your usual Wi-Fi. After the clock synchronizes, the tracker checks for flights about every 15 seconds.

## Switch airports

Tap the location at the top left of **Radar** or open **More → Airports**. To track London Heathrow, open **Worldwide**, tap the search field and type `LHR` or `EGLL`. Tap the suggested airport, then **Track airport**.

| Favorites | Recent |
| --- | --- |
| ![Starred airports](docs/airport-favorites.png) | ![Recently tracked airports](docs/airport-recent.png) |
| Tap the star on a row or on the airport's confirmation screen to add or remove it. Save up to 32 airports in the order you add them. | Return to the last 10 airports you tracked, newest first. Revisiting an airport moves it to the top. |
| **Maps** | **Worldwide** |
| ![Airports with offline maps](docs/airport-maps.png) | ![Countries and territories in alphabetical order](docs/airports.png) |
| Browse the 943 airports with [offline map coverage](#offline-maps) at 10 NM. | Browse 9,264 airports in 236 countries and territories. Tap **A–Z** to jump to a letter, then tap a country to [browse its airports by city](docs/airport-country.png). |

Search by country, city, airport name or code. You can leave out accents. **Results** shows all matches within the current tab or country. Switching tabs clears the touchscreen search. **Reset** returns to the full [offline directory](docs/development.md#airport-directory).

The tracker remembers your airport, favorites and recent list across restarts. **Track airport** changes the area you watch and keeps your saved **Home**. Tap **Home** to return there. Switching airports starts fresh trails and keeps your clock settings and spotting totals.

### What does Home mean?

**Home** is your saved starting point. The tracker starts with **Airport YUL** as an example. It has no automatic way to locate your house. If you see **Coordinates**, Home is a custom point.

To set your own Home, open **More → Wi-Fi** on the tracker and choose **Tracking location** at [http://flight-tracker.local/](http://flight-tracker.local/). Check both coordinates, enter a display name such as `HOME`, then tap **Save settings → Done**. Selecting an airport in this form and saving replaces Home. [How to check or change Home](docs/web.md#choose-a-home-airport)

## Offline maps

Look for **Map** beside an airport in the search results. Tap the airport to see the widest preset that fits on the full screen. **Offline map** means all three ranges work. **Map at 25 NM** means you can use 25 or 10 NM. **Radar only** means you can still track flights on the compass.

The **55 built-in maps** cover the airports below and nearby airfields. The maps stay on the tracker. Live flights need Wi-Fi.

| Vancouver (YVR) | San Francisco (SFO) | Amsterdam (AMS) |
| --- | --- | --- |
| ![Vancouver with sample flights](docs/map-YVR.png) | ![San Francisco Bay with sample flights](docs/map-SFO.png) | ![Amsterdam Schiphol with sample flights](docs/map-AMS.png) |

| Country | Map centers and airport codes |
| --- | --- |
| Austria | Vienna **VIE** |
| Canada | Calgary **YYC**, Edmonton **YEG**, Gaspé **YGP**<br>Halifax **YHZ**, Kelowna **YLW**, Moncton **YQM**<br>Montréal–Trudeau **YUL**, Ottawa **YOW**, Québec City **YQB**<br>Regina **YQR**, Rouyn-Noranda **YUY**, Saguenay–Bagotville **YBG**<br>Saskatoon **YXE**, Sept-Îles **YZV**, St. John's **YYT**<br>Toronto Pearson **YYZ**, Vancouver **YVR**, Winnipeg **YWG** |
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
| United States | Atlanta **ATL**, Boston **BOS**, Charlotte **CLT**<br>Chicago O'Hare **ORD**, Dallas–Fort Worth **DFW**, Denver **DEN**<br>Detroit **DTW**, Houston Bush **IAH**, Las Vegas **LAS**<br>Los Angeles **LAX**, Miami **MIA**, Minneapolis–St. Paul **MSP**<br>Nashville **BNA**, New York Kennedy **JFK**, Orlando **MCO**<br>Philadelphia **PHL**, Phoenix **PHX**, Salt Lake City **SLC**<br>San Francisco **SFO**, Seattle–Tacoma **SEA**, Washington Dulles **IAD** |

## Explore the touchscreen

| Tap | What you'll find |
| --- | --- |
| **Radar** | The selected aircraft in gold, live flight details and arrows to switch aircraft. |
| [**Nearby**](#how-nearby-works) | Browse flights by distance or tap **Overhead** to find the next close pass. |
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

### How Nearby works

Tap **Nearby** to see aircraft in order of horizontal distance from your tracking point, closest first. If you're tracking an airport, distances are measured from that airport. To see what's flying over your home, enter your coordinates under [Tracking location](docs/web.md#choose-a-home-airport) on your phone.

| Nearby | Overhead |
| --- | --- |
| ![Nearby lists four sample flights with ACA418 closest at 10.0 NM](docs/flights.png) | ![Overhead predicts TSC621 will pass within 1.7 NM in 2 minutes and 27 seconds](docs/overhead.png) |

In this example, **ACA418** is closest now. Tap **Overhead** and you'll see **TSC621** because it's the next aircraft expected to pass within 2 nautical miles (3.7 km) of your tracking point.

- Tap a row to locate the aircraft on **Radar**, or tap its right arrow to open [flight details](#explore-a-flight).
- Use **Prev** and **Next** to browse four aircraft at a time. The tracker keeps up to 64 of the closest aircraft and excludes those reported on the ground.
- Tap **All** to cycle through **Commercial**, **Cargo**, **General**, **Helicopter** and **Other**. Both views use your radar range, altitude filter and aircraft category.

| Overhead status | What it means |
| --- | --- |
| **Overhead** | The nearest matching aircraft is within 2 NM of your tracking point. |
| **Next pass** | This is the next aircraft expected to come within 2 NM in the next 15 minutes. |
| **Nearest** | No pass within 2 NM is predicted in the next 15 minutes, so you see the closest aircraft. |
| **Last contact** | The feed is interrupted or the position is at least 30 seconds old. The aircraft may have moved. |

Pass estimates assume the aircraft keeps its current speed and direction. If you see **No matching aircraft**, try a wider radar range or clear your filters.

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

Connect your phone or computer to the same trusted Wi-Fi as the tracker. Choose **More → Live** or **More → Wi-Fi** on the touchscreen, then open [http://flight-tracker.local/](http://flight-tracker.local/). You can bookmark that address or scan the QR code. Both pages use the language selected on the tracker.

If the name doesn't work, tap **Use IP address** on the tracker and open the address it shows.

- **More → Live** shares the radar for ten minutes. On **Flight**, tap an airport, send it to the tracker and confirm on the touchscreen within 30 seconds. Tap **Stop sharing** on the tracker to end access.
- **More → Wi-Fi** opens settings for five minutes. On your usual Wi-Fi, tap **Save settings** as often as you need while the timer runs. Each save takes effect immediately and live tracking continues. Tap **Done** on the phone or tracker to return to Radar. Use **Change Wi-Fi** to pair with another network.

**Use a trusted network.** Anyone on the same local network can see the radar while Live is open or view and change settings, including Home, while setup is open. The dashboard never shows your saved Wi-Fi password. [Phone dashboard, network setup and backups](docs/web.md)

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

Flight coverage varies. Opening live details can send the callsign to [ADSBDB](https://www.adsbdb.com/) for a route and the aircraft address to [Planespotters.net](https://www.planespotters.net/photo/api) for a larger preview. If needed, the tracker asks [Airport-Data](https://airport-data.com/api/doc/) for a smaller photo using the aircraft address and available registration. [Photo sources and privacy](docs/info.md#aircraft-photos)

Matches can be missing or outdated. YUL arrival and departure labels are estimates. This is a hobby display for personal, noncommercial use under the [adsb.fi terms](https://github.com/adsbfi/opendata#terms). Do not use it for navigation or collision avoidance.

[Installation and developer guide](docs/development.md) · [Aircraft and route data](docs/info.md) · [Map credits](docs/map.md) · [Font license](FONT-LICENSE.txt)
