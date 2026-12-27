# Reading the aircraft page

Swipe sideways or tap a tab to switch pages. **Overview** identifies the aircraft. **Flight** estimates its route and closest pass. **Telemetry** shows how it's moving. **Technical** shows information about the aircraft and the last report. A dash means the tracker has no usable value.

## Identification

The tracker matches the first three letters of an airline callsign to an operator. Regional affiliates can fly under their own callsigns even when another airline sold the ticket. Registrations and hex addresses used in place of callsigns have no operator match.

The firmware includes 147 operator codes and 224 aircraft type labels. Some type codes cover several variants. When the model is missing from the local table, the tracker uses the description or type from [adsb.fi](https://adsb.fi/). The silhouettes represent jets, widebodies, propeller aircraft and helicopters. A generic jet shape is the fallback.

The category filter uses known helicopter types, then the operator, then a list of light aircraft and business models. **Cargo** identifies selected freight carriers. **Commercial** covers other recognized airlines. An airline can operate both passenger and cargo flights, so the category is a guess. **General** includes business jets. Unknown contacts and special services appear under **Other**.

**Special** highlights a curated set of types, including water bombers, vintage aircraft, heavy transports and four-engine airliners. Local flight frequency plays no part in the flag. Edit `types` in [AircraftInfo.cpp](../AircraftInfo.cpp) to change this selection.

Reference sources include the [FAA operator code register](https://www.faa.gov/air_traffic/publications/atpubs/cnt_html/chap3_section_2.html), [NAV CANADA designators](https://www.navcanada.ca/en/canadian-icao-designators---indicatifs-oaci-canadien.pdf) and [FAA aircraft type designators](https://www.faa.gov/documentLibrary/media/Order/2023-03-24_Order_JO_7360.1H_Aircraft_Type_Designators_FINAL_SIGNED.pdf).

The build year comes from the flight report when available. The displayed age is the current year minus the build year, so it can differ from the aircraft's exact age by a year. The owner or operator in **Technical** may differ from the airline inferred from the callsign.

## Aircraft photos

On **Overview**, tap the aircraft photo to see it full screen on the tracker or your phone. Tap the image again to return to the flight. To view the photographer's original page, tap **Photo QR** on the enlarged photo and scan the code, or tap the credit on your phone.

When you open a live aircraft, the tracker asks [Planespotters.net](https://www.planespotters.net/photo/api) for a large preview using the aircraft's six-digit address. Your phone loads that preview directly from the provider over the internet. The tracker keeps the photographer's credit and fits the entire image on screen. Depending on the aspect ratio, you may see black bars.

If a large preview is unavailable, the tracker tries the [Airport-Data thumbnail service](https://airport-data.com/api/doc/) using the aircraft address and available registration. These smaller photos may look soft when enlarged. The tracker sends neither photo service your tracking coordinates. A silhouette appears on the touchscreen while waiting or when no usable photo comes back. A photo can show an older paint scheme.

The tracker keeps up to three photo results and twelve route results in RAM for up to 15 minutes, including unsuccessful lookups. The spotting log and settings backups exclude photos and routes. No live photos ship with the firmware. Photographs belong to their respective owners.

## Reading the estimates

Bearing points from your tracking center to the reported aircraft position, clockwise from true north. **Est. closest** shows the horizontal distance at the projected closest point if the aircraft maintains its ground track and speed. The countdown subtracts the age of the position report and the time since the last successful refresh. Predictions require a report no older than 30 seconds and a future closest point within 15 minutes. Aircraft can turn or change speed at any time.

**Overhead** uses a circle of radius 2 NM. The countdown for an upcoming overhead pass ends at the estimated closest point within that circle. Choosing YUL as the tracking center shows passes near the airport. Choose your own coordinates for passes near you.

**Likely YUL arrival** and **Likely YUL departure** use latitude and longitude relative to the airport, even when tracking from a custom center. They require low altitude, a trajectory near the [parallel runway axes](https://ourairports.com/airports/CYUL/runways.html) and a matching descent or climb. Flights turning away from those axes and aircraft missing vertical speed can go unclassified. The estimates do not establish a flight plan or landing clearance.

## Route lookup

For live details, the network worker can send the selected flight's airline-style callsign over verified HTTPS to [ADSBDB](https://www.adsbdb.com/). This lookup sends neither the tracking coordinates nor the aircraft position. It requires no API key. Losing the route service leaves the radar operational.

A route is a possible scheduled airport pair. Callsigns can be reused and the aircraft may have diverted. The tracker prefers three-letter IATA codes and falls back to four-letter ICAO codes. It skips multi-stop matches, mismatched callsigns and pairs that would require a large detour through the observed position. The detour check runs on the board. Some valid flights will have no route.

The line on **Flight** is the direct great-circle path between the airports. The marker is the observed position, so it can sit off the line. Progress divides the distance from the origin to that position by the sum of the distances to both airports. Remaining distance is straight to the destination. The displayed flight number can differ from the radio callsign.

The tracker estimates arrival from remaining distance and current ground speed, allowing for the age of the report. It omits the estimate when the position is at least 30 seconds old, speed is outside 60–800 knots or the track heads 60° or more away from the destination. Turns, holds, changes in speed and time on the ground can all change the result. Check the airline for scheduled arrival information.

The [ADSBDB API documentation](https://github.com/mrjackwills/adsbdb#readme) credits David Taylor and Jim Mason for the route data. The tracker uses these results for temporary display. The project ships no route records and excludes them from the sightings log. See the provider's terms before copying, publishing or compiling a route database.

Airport names, municipalities and country codes come from the same lookup. Long names are shortened to fit the screen. Country flags are offline 24 × 16 approximations from [flag-icons 7.3.2](https://github.com/lipis/flag-icons/tree/v7.3.2) with the MIT notice included in [FlagData.h](../FlagData.h). To regenerate them, run `python tools/flags.py` with Pillow, Node, Playwright Core and Chromium. You can pass the path to the Playwright Core module as the first argument.

## Telemetry and technical readings

- **Track** is the direction of motion over the ground. **Heading** is where the nose points. The touchscreen shows true heading if present, otherwise magnetic heading. The phone has separate fields for both.
- **Ground speed** measures travel over the ground. **IAS** is indicated airspeed and **TAS** is true airspeed. **Mach** compares airspeed to the local speed of sound. Wind can make ground speed and airspeed differ.
- **Altitude** uses the pressure reading when available and falls back to geometric altitude. **Selected** values are targets reported by the aircraft. **Roll** describes the bank angle.
- **HEX** identifies the transmitter. **Squawk** is the four-digit transponder code. **Signal** describes a received radio signal in the public feed, separate from your Wi-Fi signal. **Position age** includes elapsed time since the scan.
- Wind and outside air temperature refer to conditions at the aircraft. **QNH** is the reported altimeter setting. See [unit options](../README.md#choose-your-units).

## Airline artwork

The tracker includes 47 monochrome glyphs from [Simple Icons 15.0.0](https://github.com/simple-icons/simple-icons/tree/15.0.0). Each original vector's source is listed in the [icon metadata](https://github.com/simple-icons/simple-icons/blob/15.0.0/data/simple-icons.json). See the collection's [CC0 dedication](https://github.com/simple-icons/simple-icons/blob/15.0.0/LICENSE.md) and [brand disclaimer](https://github.com/simple-icons/simple-icons/blob/15.0.0/DISCLAIMER.md). Airline names and marks belong to their respective owners and appear for identification. No endorsement is implied.

[tools/airline_icons.py](../tools/airline_icons.py) lists each source slug and airline designator. The script checks the versioned source archive's SHA-256 and converts its glyphs to four-bit coverage masks. To regenerate [AirlineIcons.h](../AirlineIcons.h), run `python tools/airline_icons.py` with PyMuPDF installed. Normal firmware builds use the included tables offline.
