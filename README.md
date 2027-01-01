# Flight Tracker

[![Buy Me a Coffee](https://img.shields.io/badge/Buy_Me_a_Coffee-FFDD00?logo=buymeacoffee&logoColor=black)](https://www.buymeacoffee.com/thelastoutpostworkshop) [![Donate via PayPal](https://img.shields.io/badge/Donate_via_PayPal-003087?logo=paypal&logoColor=white)](https://www.paypal.com/donate/?hosted_button_id=GF3QFYJ2BX9SA)

See which aircraft just flew over your neighborhood. Flight Tracker shows nearby traffic on the **JC4827W543C and JC4827W543R touchscreens**, with a live view you can also open on your phone. It uses Wi-Fi and public flight reports from [adsb.fi](https://adsb.fi/). You don't need an API key, a subscription or a separate receiver.

**[Install Flight Tracker in your browser](https://thelastoutpostworkshop.github.io/firmware/)** · [Installation steps](#install-over-usb) · [Wi-Fi setup](#connect-for-the-first-time)

![Full-screen map of Montréal with sample aircraft](docs/map-full.png)

## Find the plane you just heard

1. Tap **Nearby → Overhead**. If an aircraft is within 2 nautical miles of your tracking point, the nearest one appears first.
2. Check the **bearing** to know where to look. North is 0°, east is 90°, south is 180° and west is 270°. Distance is measured horizontally from your tracking point.
3. Tap the aircraft to open **Overview**. Swipe left to **Flight** for its possible route and closest pass. Tap **Locate** to return to that aircraft on the radar.

If the screen says **Next pass**, **Nearest** or **Last contact**, see [How Nearby works](#how-nearby-works).

### Already gone? Replay the pass

Open **Spotter → Replay**. Choose **15**, **30** or **60 min** and tap **All flights** to show only **Overhead** passes. Find the time you heard the aircraft, then tap the row. Drag the slider, change the playback speed or tap **Closest** to see where it came nearest to your tracking point.

| Recent passes | Replay on the map |
| --- | --- |
| ![Flight timeline with sample aircraft](docs/timeline.png) | ![A pass paused halfway through playback](docs/replay.png) |

The timeline records up to an hour in memory, starting when reports arrive. A single report gives you a still position. Changing the tracking coordinates or restarting clears the timeline. Your saved spotting journal is separate. On the phone, open **Live → History**. [How replay works](docs/replay.md)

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

## Install over USB

Use the same steps for a first installation or an update. Uploading replaces the current firmware and may overwrite saved data. Back up anything you want to keep first.

1. Connect the board to your computer with a USB **data** cable. Close any serial monitor using the board.
2. Open the [firmware catalog](https://thelastoutpostworkshop.github.io/firmware/) in **Chrome or Edge**. Search for **Flight Tracker** and click **View firmware**.
3. Under **Choose your board**, match the last letter of the model on your board or order. Choose **JC4827W543C** for capacitive touch or **JC4827W543R** for resistive touch.
4. Check the confirmation box, click **Upload firmware** and select the board’s serial port. Keep the tab open and the board connected until the upload finishes.
5. If the tracker doesn't restart automatically, press **RESET**. On a fresh board you'll see **DEMO** flights. [Connect to Wi-Fi](#connect-for-the-first-time) for live traffic.

## Choose your touchscreen

Both models show the same flight data, offline maps and phone dashboard. The USB port cannot tell you which touchscreen you have.

| Board | Touchscreen | How to use the screen |
| --- | --- | --- |
| **JC4827W543C** | Capacitive (GT911) | Tap, drag or swipe. You can also pinch to zoom. |
| **JC4827W543R** | Resistive (XPT2046) | Press with a finger or blunt stylus. Tap the range in the top right of **Full** to zoom. |

**Testing the R model?** Physical testing is still needed. If a tap lands in the wrong place, hold the screen while powering on or resetting. Release when **Touch calibration** appears. Press and release each of the four corner targets, then the center. [Calibration and tester checklist](docs/resistive.md)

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
| Browse the 2,070 airports with [offline map coverage](#offline-maps) at 10 NM. | Browse 9,264 airports in 236 countries and territories. Tap **A–Z** to jump to a letter, then tap a country to [browse its airports by city](docs/airport-country.png). |

Search by country, city, airport name or code. You can leave out accents. **Results** shows all matches within the current tab or country. Switching tabs clears the touchscreen search. **Reset** returns to the full [offline directory](docs/development.md#airport-directory).

The tracker remembers your airport, favorites and recent list across restarts. **Track airport** changes the area you watch and keeps your saved **Home**. Tap **Home** to return there. Switching airports starts fresh trails and keeps your clock settings and spotting totals.

### What does Home mean?

**Home** is your saved starting point. The tracker starts with **Airport YUL** as an example. It has no automatic way to locate your house. If you see **Coordinates**, Home is a custom point.

To set your own Home, open **More → Wi-Fi** on the tracker and choose **Tracking location** at [http://flight-tracker.local/](http://flight-tracker.local/). Check both coordinates, enter a display name such as `HOME`, then tap **Save settings → Done**. Selecting an airport in this form and saving replaces Home. [How to check or change Home](docs/web.md#choose-a-home-airport)

## Offline maps

The tracker has **200 built-in maps**. Nearby airfields share those maps, so **2,070 airports in 116 countries and territories** have coverage at 10 NM. No key or map download is needed. Live aircraft still need Wi-Fi.

Open **More → Airports → Maps** and search for a city or airport code. Tap a result to see the widest available range. For example, Tokyo Haneda (**HND**) has all three ranges. Nearby Narita (**NRT**) shares the Tokyo map at 10 and 25 NM.

| Sydney (SYD) | Dubai (DXB) | São Paulo (GRU) |
| --- | --- | --- |
| ![Sydney and the Pacific coast](docs/map-SYD.png) | ![Dubai and its coastal islands](docs/map-DXB.png) | ![São Paulo and nearby airfields](docs/map-GRU.png) |
| **Vancouver (YVR)** | **Amsterdam (AMS)** | **Singapore (SIN)** |
| ![Vancouver with sample flights](docs/map-YVR.png) | ![Amsterdam Schiphol with sample flights](docs/map-AMS.png) | ![Singapore and the nearby islands](docs/map-SIN.png) |

| Widest map range shown when you select an airport | Ranges you can use | Airports |
| --- | --- | ---: |
| **Offline map** | 10, 25 and 50 NM | 411 |
| **Map at 25 NM** | 10 and 25 NM | 896 |
| **Map at 10 NM** | 10 NM | 763 |

The table uses nautical miles. The tracker shows the equivalent distances in your [chosen units](#choose-your-units). If a map disappears when you zoom out, zoom in again to return to the covered area. **Radar only** means you can still track flights on the compass.

### Find a map by region

Expand a region to see its map centers. For the full list of airports sharing those maps, use **Maps** on the tracker or phone. [How coverage works](docs/map.md)

<details>
<summary>North America, including Central America and the Caribbean (60 maps)</summary>

| Country or territory | Map centers and airport codes |
| --- | --- |
| Bahamas | Nassau **NAS** |
| Barbados | Bridgetown **BGI** |
| Canada | Calgary **YYC**, Edmonton **YEG**, Gaspé **YGP**<br>Halifax **YHZ**, Kelowna **YLW**, Moncton **YQM**<br>Montréal–Trudeau **YUL**, Ottawa **YOW**, Québec City **YQB**<br>Regina **YQR**, Rouyn-Noranda **YUY**, Saguenay–Bagotville **YBG**<br>Saskatoon **YXE**, Sept-Îles **YZV**, St. John's **YYT**<br>Toronto Pearson **YYZ**, Vancouver **YVR**, Winnipeg **YWG** |
| Costa Rica | San José **SJO** |
| Cuba | Havana **HAV** |
| Dominican Republic | Punta Cana **PUJ** |
| El Salvador | San Salvador **SAL** |
| Guatemala | Guatemala City **GUA** |
| Jamaica | Montego Bay **MBJ** |
| Mexico | Cancún **CUN**, Guadalajara **GDL**, Mexico City **MEX**<br>Monterrey **MTY**, Puerto Vallarta **PVR** |
| Panama | Panama City Tocumen **PTY** |
| Puerto Rico | San Juan **SJU** |
| United States | Anchorage **ANC**, Atlanta **ATL**, Austin **AUS**<br>Boston **BOS**, Charlotte **CLT**, Chicago O'Hare **ORD**<br>Dallas–Fort Worth **DFW**, Denver **DEN**, Detroit **DTW**<br>Houston Bush **IAH**, Las Vegas **LAS**, Los Angeles **LAX**<br>Miami **MIA**, Minneapolis–St. Paul **MSP**, Nashville **BNA**<br>New Orleans **MSY**, New York Kennedy **JFK**, Orlando **MCO**<br>Philadelphia **PHL**, Phoenix **PHX**, Portland (Oregon) **PDX**<br>Raleigh–Durham **RDU**, Salt Lake City **SLC**, San Francisco **SFO**<br>Seattle–Tacoma **SEA**, St. Louis **STL**, Washington Dulles **IAD** |

</details>

<details>
<summary>South America (13 maps)</summary>

| Country or territory | Map centers and airport codes |
| --- | --- |
| Argentina | Buenos Aires Ezeiza **EZE** |
| Brazil | Belo Horizonte **CNF**, Brasília **BSB**, Fortaleza **FOR**<br>Porto Alegre **POA**, Rio de Janeiro Galeão **GIG**, São Paulo Guarulhos **GRU** |
| Chile | Santiago **SCL** |
| Colombia | Bogotá **BOG**, Medellín **MDE** |
| Ecuador | Quito **UIO** |
| Peru | Lima **LIM** |
| Uruguay | Montevideo Carrasco **MVD** |

</details>

<details>
<summary>Europe (39 maps)</summary>

| Country or territory | Map centers and airport codes |
| --- | --- |
| Austria | Vienna **VIE** |
| Belgium | Brussels **BRU** |
| Czechia | Prague **PRG** |
| Denmark | Copenhagen **CPH** |
| Finland | Helsinki **HEL** |
| France | Nice **NCE**, Paris Charles de Gaulle **CDG** |
| Germany | Berlin Brandenburg **BER**, Frankfurt **FRA**, Munich **MUC** |
| Greece | Athens **ATH** |
| Hungary | Budapest **BUD** |
| Iceland | Reykjavík–Keflavík **KEF** |
| Ireland | Dublin **DUB** |
| Italy | Milan Malpensa **MXP**, Rome Fiumicino **FCO**, Venice Marco Polo **VCE** |
| Latvia | Riga **RIX** |
| Netherlands | Amsterdam Schiphol **AMS** |
| Norway | Oslo Gardermoen **OSL** |
| Poland | Kraków **KRK**, Warsaw Chopin **WAW** |
| Portugal | Lisbon **LIS**, Porto **OPO** |
| Romania | Bucharest Otopeni **OTP** |
| Russia | Moscow Sheremetyevo **SVO**, St. Petersburg Pulkovo **LED** |
| Serbia | Belgrade **BEG** |
| Spain | Barcelona **BCN**, Madrid **MAD**, Málaga **AGP**<br>Palma de Mallorca **PMI** |
| Sweden | Stockholm Arlanda **ARN** |
| Switzerland | Geneva **GVA**, Zürich **ZRH** |
| Türkiye | Istanbul **IST** |
| United Kingdom | Edinburgh **EDI**, London Heathrow **LHR**, Manchester **MAN** |

</details>

<details>
<summary>Africa (18 maps)</summary>

| Country or territory | Map centers and airport codes |
| --- | --- |
| Algeria | Algiers **ALG** |
| Côte d’Ivoire | Abidjan **ABJ** |
| Egypt | Cairo **CAI**, Hurghada **HRG** |
| Ethiopia | Addis Ababa **ADD** |
| Ghana | Accra **ACC** |
| Kenya | Nairobi **NBO** |
| Mauritius | Plaine Magnien **MRU** |
| Morocco | Casablanca **CMN**, Marrakesh **RAK** |
| Nigeria | Lagos **LOS** |
| Senegal | Dakar **DSS** |
| South Africa | Cape Town **CPT**, Johannesburg **JNB** |
| Spain (Canary Islands) | Gran Canaria **LPA** |
| Tanzania | Dar es Salaam **DAR** |
| Tunisia | Tunis **TUN** |
| Uganda | Entebbe **EBB** |

</details>

<details>
<summary>Asia, including the Middle East (57 maps)</summary>

| Country or territory | Map centers and airport codes |
| --- | --- |
| Azerbaijan | Baku **GYD** |
| Bangladesh | Dhaka **DAC** |
| China | Beijing Capital **PEK**, Chengdu Shuangliu **CTU**, Chongqing **CKG**<br>Guangzhou Baiyun **CAN**, Shanghai Pudong **PVG**, Ürümqi **URC**<br>Wuhan **WUH**, Xi'an Xianyang **XIY** |
| Cyprus | Larnaca **LCA** |
| Georgia | Tbilisi **TBS** |
| Hong Kong | Hong Kong **HKG** |
| India | Ahmedabad **AMD**, Bengaluru **BLR**, Chennai **MAA**<br>Hyderabad **HYD**, Kochi **COK**, Kolkata **CCU**<br>Mumbai **BOM**, New Delhi **DEL** |
| Indonesia | Denpasar (Bali) **DPS**, Jakarta Soekarno–Hatta **CGK** |
| Iran | Tehran Imam Khomeini **IKA** |
| Israel | Tel Aviv Ben Gurion **TLV** |
| Japan | Fukuoka **FUK**, Naha (Okinawa) **OKA**, Osaka Kansai **KIX**<br>Sapporo New Chitose **CTS**, Tokyo Haneda **HND** |
| Kazakhstan | Almaty **ALA** |
| Kuwait | Kuwait City **KWI** |
| Malaysia | Kuala Lumpur **KUL**, Penang **PEN** |
| Nepal | Kathmandu **KTM** |
| Oman | Muscat **MCT** |
| Pakistan | Islamabad **ISB**, Karachi **KHI** |
| Philippines | Cebu **CEB**, Manila **MNL** |
| Qatar | Doha **DOH** |
| Saudi Arabia | Jeddah **JED**, Riyadh **RUH** |
| Singapore | Singapore Changi **SIN** |
| South Korea | Busan Gimhae **PUS**, Seoul Incheon **ICN** |
| Sri Lanka | Colombo **CMB** |
| Taiwan | Taipei Taoyuan **TPE** |
| Thailand | Bangkok Suvarnabhumi **BKK**, Chiang Mai **CNX**, Phuket **HKT** |
| Türkiye | Antalya **AYT** |
| United Arab Emirates | Dubai **DXB** |
| Uzbekistan | Tashkent **TAS** |
| Vietnam | Da Nang **DAD**, Hanoi **HAN**, Ho Chi Minh City **SGN** |

</details>

<details>
<summary>Oceania (13 maps)</summary>

| Country or territory | Map centers and airport codes |
| --- | --- |
| Australia | Adelaide **ADL**, Brisbane **BNE**, Cairns **CNS**<br>Darwin **DRW**, Melbourne **MEL**, Perth **PER**<br>Sydney Kingsford Smith **SYD** |
| French Polynesia | Papeete (Tahiti) **PPT** |
| Guam | Hagåtña **GUM** |
| New Zealand | Auckland **AKL**, Christchurch **CHC**, Wellington **WLG** |
| United States (Hawaii) | Honolulu **HNL** |

</details>

## Explore the touchscreen

| Tap | What you'll find |
| --- | --- |
| **Radar** | The selected aircraft in gold, live flight details and arrows to switch aircraft. |
| [**Nearby**](#how-nearby-works) | Browse flights by distance or tap **Overhead** to find the next close pass. |
| **Spotter** | Recent sightings, matching favorites and a curated selection of distinctive aircraft. |
| **Explore** | Flight replay, arrivals and departures, airport conditions, your collection, achievements and statistics. |
| **More** | Airports, display, filters, units, [clock and time zone](#set-the-clock-and-time-zone), language, phone views and Wi-Fi setup. Tap **About** for [volume, intro replay and Maker Tools](#about-and-sound). |

### Explore an airport

![Explore menu showing the six main activities](docs/explore.png)

Select an airport using the location at the top left of Radar. If you're tracking your own coordinates, **Explore → Flight board** offers an airport shortcut. Choosing one here keeps your saved Home.

| Arrivals | Departures |
| --- | --- |
| ![Estimated arrivals in demonstration mode](docs/arrivals.png) | ![Estimated departures in demonstration mode](docs/departures.png) |

**Flight board** looks for nearby aircraft descending toward the field or climbing away. Tap a row for the aircraft and possible route. Arrivals show an approximate local time near the airport. Departures show the rate of climb. Only observed airborne traffic appears, so a flight can be missing even when an airline lists it. [How estimates work](docs/movements.md)

| Weather and local time | Runways |
| --- | --- |
| ![Sample airport weather with sunrise and sunset](docs/weather.png) | ![Runway lengths, bearings and wind estimates](docs/runways.png) |

Open **Explore → Airport** for local time, sunrise, sunset and the latest available airport weather observation (METAR). Check its age before using it. **Runways** shows runway pairs, lengths and true bearings. **Into wind** suggests which end would have a headwind. Only the airport can confirm the runway in use.

The offline directory includes 10,421 runway pairs at 7,751 airports and local clocks at 9,262 airports. The airport page always shows the airport’s time, even when you keep your [main clock](#set-the-clock-and-time-zone) on Home time. Weather requires Wi-Fi and a reporting station. [Coverage, weather and data credits](docs/airfields.md)

### Read the radar

![Radar with sample flights around YUL](docs/radar.png)

- Tap a **plane or its label** to select it. Tap the selected plane, callsign or altitude again to open its flight details.
- Tap **Map** to show the [offline map](#offline-maps) around your airport. The small target is your tracking point. Tap **Radar** to switch back to the compass.
- Tap **Full** to enlarge the map. Drag with one finger to pan. On either model, tap the range button to cycle through **10, 25 and 50 NM**.
- On the **C** model, spread two fingers to zoom in or pinch them together to zoom out. You can stop anywhere between 10 and 50 NM. The point between your fingers stays in place until you reach a map edge. After a restart the tracker uses the closest preset.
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

### Build your collection

| Aircraft collection | Achievements |
| --- | --- |
| ![Browsing recent aircraft registrations](docs/collection.png) | ![Spotting goals and progress](docs/awards.png) |

In **Explore → Collection**, select an aircraft for its registration, visits, closest distance and photo when available. Tap a photo to enlarge it. Select **Types** or **Airlines** for daily counts. A gold 1 marks a single aircraft-day in your retained history. **Places** compares the busiest scan, overhead passes and closest approach at each of your last 12 tracking points since startup.

Open **Explore → Achievements** for 12 goals, including your first overhead pass and spotting 50 aircraft types. Progress follows the dates you keep. A goal can reopen as older days drop out. **Explore → Statistics** shows totals and personal records.

### Keep a spotting journal

| Today's sightings | Aircraft collection |
| --- | --- |
| ![Spotting statistics](docs/stats.png) | ![Aircraft types collected](docs/types.png) |

Tap **+ Aircraft** or **+ Airline** at the bottom of any flight page to add a favorite. Tap **Watch** to get alerts for the displayed aircraft type. You can watch one type at a time. Under **More → Spotting**, choose an altitude filter or turn on **Visual alerts**. To hear a tone with each alert, open **Speaker** and turn on **Alert sounds**.

In **More → Extras → Keep sightings**, choose **Session**, **1 day** (the default), **7 days** or **30 days**. Choose 30 days to build a monthly history. Shortening the period removes older entries from the log. The 7-day and 30-day views add up daily counts, so a plane seen on three dates counts three times.

The tracker keeps up to 128 recent aircraft while running and saves about once an hour. Check the bottom of **Explore → Statistics** to see what survives a restart. **Short log** keeps the latest 10 sightings, daily totals and leading types and airlines when the larger storage area is unavailable. **RAM only** or **Session** means the current sightings are temporary. [How the log is saved](docs/journal.md)

### Leave it on your desk

![Ambient clock with nearest aircraft](docs/ambient.png)

Open **More → Extras** for **Ambient**, which displays a clock and the nearest matching aircraft, or **Slideshow**, which cycles through aircraft. Tap anywhere to return. You can also switch to French here. **Plus → Options → Langue** switches back to English.

**More → Display** controls brightness, automatic night dimming and sleep. The first tap wakes a sleeping screen.

### Set the clock and time zone

Open **More → Clock & sync** to see the date, local time, UTC offset and last successful sync since startup. The tracker gets the time over Wi-Fi anywhere it can reach an internet time server. It calculates local time on the device from the location you choose.

| Clock & sync | Time zone |
| --- | --- |
| ![Montréal time with the last sync and the next expected sync](docs/clock.png) | ![London selected on Radar with Montréal saved as Home](docs/clock-zones.png) |

Tap **Time zone** to choose what the main clock shows.

- **Auto** follows the airport or coordinates on Radar. Switch from Montréal to London and the clock switches to London time. This is the default.
- **Home** keeps your saved location’s time while you explore. Set your own [Home coordinates](#what-does-home-mean) first if the tracker still shows YUL.
- **Fixed UTC offset** stays the same all year. Tap the hour and 15-minute buttons to adjust it between UTC−12:00 and UTC+14:00.

**Auto** and **Home** adjust for daylight saving time. A region name such as `America/Toronto` is normal for Montréal. A **~** marks a zone estimated from coordinates. Check the offset near a border or coast. [How the offline lookup works](docs/zones.md)

**Night hours** sets the start and end of night for dimming, automatic theme and night sleep. Those settings, Ambient and touchscreen replay use the main clock. Daily spotting totals follow Home in Auto and Home modes, so changing airports won’t reset your day. Fixed mode uses your chosen offset.

The tracker syncs when Wi-Fi connects and normally every three hours. Tap **Sync now** for a fresh check. If Wi-Fi drops, the clock keeps running until restart and syncs again when the connection returns. After a restart the clock needs a new reply before it can show the time or load live flights.

### Use your phone

Connect your phone or computer to the same trusted Wi-Fi as the tracker. Choose **More → Live** or **More → Wi-Fi** on the touchscreen, then open [http://flight-tracker.local/](http://flight-tracker.local/). You can bookmark that address or scan the QR code. Both pages use the language selected on the tracker.

If the name doesn't work, tap **Use IP address** on the tracker and open the address it shows.

- **More → Live** shares the radar for ten minutes. **History** also shares up to the last hour of passes at this location, including aircraft outside the current filters and reports recorded before sharing started. On **Flight**, tap an airport, send it to the tracker and confirm on the touchscreen within 30 seconds. Tap **Stop sharing** on the tracker to end access.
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
- **NTP unavailable** or **No NTP reply** means a time server hasn’t answered. Check internet access and whether your Wi-Fi allows NTP (UDP port 123). **More → Clock & sync** shows the retry countdown. Tap **Sync now** to try again sooner.

Flight coverage varies. Opening **Explore → Airport** sends the airport code to the [NOAA Aviation Weather Center](https://aviationweather.gov/data/api/) for a weather report. Opening an aircraft in Collection can request a photo. Opening live details can send the callsign to [ADSBDB](https://www.adsbdb.com/) for a route and the aircraft address to [Planespotters.net](https://www.planespotters.net/photo/api) for a larger preview. If needed, the tracker asks [Airport-Data](https://airport-data.com/api/doc/) for a smaller photo using the aircraft address and available registration. [Photo sources and privacy](docs/info.md#aircraft-photos)

Matches can be missing or outdated. Arrivals, departures and wind estimates are for spotting only. This is a hobby display for personal, noncommercial use under the [adsb.fi terms](https://github.com/adsbfi/opendata#terms). Do not use it for navigation or collision avoidance.

[Manual USB installation](docs/INSTALL.md) · [Developer guide](docs/development.md) · [Aircraft and route data](docs/info.md) · [Map credits](docs/map.md) · [Font license](FONT-LICENSE.txt)
