# How the tracker finds local time

The tracker looks up the time zone on the device. Looking up a clock never sends coordinates to a time service. Fetching live aircraft still uses the tracking coordinates described in the [user guide](../README.md).

- **Airport selected** — The tracker has the time zone for 9,262 of the 9,264 airports in its [directory](airfields.md). Union Glacier (UGL) and the North Pole entry (XXX) have no assigned airport zone.
- **Custom coordinates** — An offline world map gives the approximate zone at the center of your location's grid cell. Each cell spans about 0.044 degrees, or 4.9 km north to south. East-to-west widths decrease toward the poles. Near a border, coast or small island, check the displayed zone and offset. A nearby airport or a fixed offset may give a better result.
- **Clock changes** — Automatic offsets include daylight saving transitions, half hours and quarter hours. The clock tables cover UTC dates from 2020 through 2050. Future legislation can change the rules. A fixed offset stays constant throughout the year.

The zone name identifies a region. For example, a Montréal clock can show `America/Toronto`. At sea an `Etc/GMT` name can appear with a reversed sign, such as `Etc/GMT+5` for UTC−05:00. Read the UTC offset to see the time difference.

## Data credits

The [coordinate database](../GeoClockData.h) is available in full under the [Open Data Commons Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/). It uses geographic data from [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) through [Timezone Boundary Builder](https://github.com/evansiroky/timezone-boundary-builder) and [tzfpy](https://github.com/ringsaturn/tzfpy). Zone names and UTC transitions use the [IANA Time Zone Database](https://www.iana.org/time-zones). Both the boundaries and the time rules use version 2026f.

## Rebuilding the tables

The firmware uses the checked-in headers. For a data refresh, start with the [airport data rebuild](airfields.md#rebuild-the-data). In a Python 3.12 environment with the matching airport tables, run the following commands from the project root.

```sh
python -m pip install tzdata==2026.6 tzfpy==2.2.0 numpy==2.5.3
python tools/geo_clock.py
python tools/test.py
```

The generator samples 8,192 × 4,096 cell centers, then compresses each 256 × 128 tile using a small palette and horizontal runs. Airport names use an independent 9-bit index per airport so that a coastal airport's zone takes precedence over the surrounding cell. The clock reuses airport transition schedules wherever they match exactly. Seven extra schedules cover the remaining zones. The new arrays use 196,873 bytes before alignment.
