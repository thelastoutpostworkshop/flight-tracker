# Reading the aircraft page

## Identification

The tracker matches the first three letters of an airline callsign to an operator. Regional affiliates can fly under their own callsigns even when another airline sold the ticket. Registrations and hex addresses used in place of callsigns have no operator match.

The firmware includes 96 operator codes and 145 aircraft type labels. Some type codes cover several variants. When the model is missing from the local table, the tracker uses the description or type from [adsb.fi](https://adsb.fi/). The silhouettes represent jets, widebodies, propeller aircraft and helicopters. A generic jet shape is the fallback.

**Special** highlights a curated set of types, including water bombers, vintage aircraft, heavy transports and four-engine airliners. Local flight frequency plays no part in the flag. Edit `types` in [AircraftInfo.cpp](../AircraftInfo.cpp) to change this selection.

Reference sources include the [FAA operator code register](https://www.faa.gov/air_traffic/publications/atpubs/cnt_html/chap3_section_2.html), [NAV CANADA designators](https://www.navcanada.ca/en/canadian-icao-designators---indicatifs-oaci-canadien.pdf) and [FAA aircraft type designators](https://www.faa.gov/documentLibrary/media/Order/FAA_Order_JO_7360.1K_Aircraft_Type_Designators.pdf).

## Route lookup

For live details, the network worker can send the selected flight's airline-style callsign over verified HTTPS to [ADSBDB](https://www.adsbdb.com/). This lookup sends neither the tracking coordinates nor the aircraft position. It requires no API key. Losing the route service leaves the radar operational.

A route is a possible scheduled airport pair. Callsigns can be reused and the aircraft may have diverted. The tracker prefers three-letter IATA codes and falls back to four-letter ICAO codes. It skips multi-stop matches, mismatched callsigns and pairs that would require a large detour through the observed position. The detour check runs on the board. Some valid flights will have no route.

The [ADSBDB API documentation](https://github.com/mrjackwills/adsbdb#readme) credits David Taylor and Jim Mason for the route data. The tracker uses these results for temporary display. The project ships no route records and excludes them from the sightings log. See the provider's terms before copying, publishing or compiling a route database.

## Airline artwork

The tracker includes 34 monochrome glyphs from [Simple Icons 15.0.0](https://github.com/simple-icons/simple-icons/tree/15.0.0). Each original vector's source is listed in the [icon metadata](https://github.com/simple-icons/simple-icons/blob/15.0.0/data/simple-icons.json). See the collection's [CC0 dedication](https://github.com/simple-icons/simple-icons/blob/15.0.0/LICENSE.md) and [brand disclaimer](https://github.com/simple-icons/simple-icons/blob/15.0.0/DISCLAIMER.md). Airline names and marks belong to their respective owners and appear for identification. No endorsement is implied.

[tools/airline_icons.py](../tools/airline_icons.py) lists each source slug and airline designator. The script checks the versioned source archive's SHA-256 and converts its glyphs to four-bit coverage masks. To regenerate [AirlineIcons.h](../AirlineIcons.h), run `python tools/airline_icons.py` with PyMuPDF installed. Normal firmware builds use the included tables offline.
