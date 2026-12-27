# Runways and airport time

Choose a tracking airport and open **Explore**. The airport information page has **Weather** and **Runways** tabs. A saved Home with custom coordinates has no associated field. Choose an airport on the touchscreen to use these views without replacing Home.

The time beside the airport code is the local time at that field. The [main clock](../README.md#set-the-clock-and-time-zone) follows that airport in Auto mode. Choosing Home or Fixed for the main clock leaves the airport page on airport time. The gold rising sun and blue setting sun show approximate local sunrise and sunset. A dash means the corresponding time is unavailable, including dates when the sun stays above or below the horizon.

## Read the weather

**Explore → Airport → Weather** requests the current METAR from the [NOAA Aviation Weather Center](https://aviationweather.gov/data/api/) using the selected four-letter airport code. The weather request omits saved Home coordinates. Reports are fetched only while the airport screen is open and the tracker is connected. The result is normally reused for 15 minutes. A missing report, an offline tracker or a service error leaves the local runway and clock tables available.

The report header shows the station, flight category, sky and weather codes when available, and observation age. Check the units next to each reading. Wind is the direction it comes from relative to true north. **VRB** means variable. A plus sign after visibility is a lower bound. Sunrise and sunset use an approximate [solar calculation](https://gml.noaa.gov/grad/solcalc/) for the airport coordinates and date.

## Read the runway page

The tracker lists up to three runway pairs per page, longest first. **Prev** and **Next** show the rest.

- **06L / 24R** identifies two ends of the same runway. The small north-up diagram shows the runway axis and marks the direction of travel from the first end.
- **True course** gives that first end’s bearing relative to true north. Runway numbers alone can differ from the true bearing. A dash means there is no reliable bearing in the offline table.
- **Length** uses feet in Aviation and Imperial modes or metres in Metric. It describes the full published surface. The header also shows airport elevation above mean sea level when available.
- **Into wind** estimates which end would have a headwind using the reported wind and the runway bearing. For example, wind from the southwest tends to favor the 24 end of a northeast–southwest runway. The tracker does not know which runway is active or available.

The estimate requires a matching airport weather report no more than 90 minutes old, a known runway bearing and a steady direction with at least 3 knots of wind along the runway. Variable or nearly crosswise wind, a missing report or an unsuccessful refresh leaves this column blank or marked with dashes. A displayed weather report can survive a failed refresh. Check the age in the METAR row.

For aircraft spotting only. Do not use these estimates for navigation or flight operations.

## Coverage and sources

The firmware includes 10,421 runway pairs at 7,751 airports, 8,638 known true bearings and 8,928 airport elevations. Offline data uses the [OurAirports public-domain data](https://ourairports.com/data/) from [December 27, 2026](https://github.com/davidmegginson/ourairports-data/tree/6dfdbfb11daf271248891a6f43faa57bbe4d512d). The generator matches the installed airport directory by ICAO or IATA code, country and nearby coordinates. It keeps named pairs with published lengths of at least 500 feet, excludes closed surfaces, marked water surfaces and helipads, and uses the [runway data fields](https://ourairports.com/help/data-dictionary.html) for true bearings. When the bearing is missing, it tries the reverse end or computes a bearing from both endpoints if their separation agrees with the published length. Runway closures and renumberings can occur between data updates.

The clock table covers 9,262 of the 9,264 directory entries. It uses UTC offsets and daylight saving transitions from the [IANA time zone database](https://www.iana.org/time-zones), version 2026f, for UTC dates from 2020 through 2050. Union Glacier (UGL) and the North Pole entry (XXX) have no airport clock assignment. Time is unavailable outside the table or before synchronization. Border locations and future daylight saving changes can produce differences from official local time.

The airport clock database in `AirfieldClocks.h` is available under the [Open Data Commons Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/). It uses geographic data from [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) via [Timezone Boundary Builder](https://github.com/evansiroky/timezone-boundary-builder) and [tzfpy](https://github.com/ringsaturn/tzfpy). The generated database is included in full. The runway and elevation table is separate.

## Rebuild the data

The checked-in headers require no Python packages or downloads to run. To regenerate after updating `AirportData.h`, use a Python 3.12 environment and run the following from the repository root.

```sh
python -m pip install tzdata==2026.6 tzfpy==2.2.0 numpy==2.5.3
python tools/airfield.py
python tools/geo_clock.py
python tools/test.py
```

The generator verifies the pinned CSV files by SHA-256 before using them and caches them under `out/airfield/`. To refresh the runway source, update `REV` and both `HASHES` in the generator and clear the corresponding cached CSV files. Refresh both time zone packages when updating the clock data. The airfield tables use 147,064 bytes of flash. Rebuild the [world time zone grid](zones.md) after the airfield tables so the zone references match. Directory checksums are verified at compile time to prevent displaying runway or clock data against the wrong index.
