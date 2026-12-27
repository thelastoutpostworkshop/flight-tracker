# Airport arrivals and departures

Open **Explore → Flight board**. Switch between the two tabs or tap the airport clock below the list for weather and runways.

| Arrivals | Departures |
| --- | --- |
| ![Demo arrival with estimated local time](arrivals.png) | ![Demo departure with climb rate](departures.png) |

Choose an airport to see nearby aircraft that look like arrivals or departures. A custom Home location has no airport board, even if its name looks like an airport code. Choose the airport from the directory to use its coordinates and elevation.

The board uses the latest public traffic reports, including aircraft outside the radar’s current zoom and display filters. It can consider at most 64 airborne contacts. Parked and taxiing aircraft, scheduled flights with no position, and aircraft outside the feed do not appear.

**Arrivals** are descending toward the airport. The first row is the earliest estimated pass near the field. Time remaining assumes the aircraft continues on its current track at its current ground speed, adjusted for how old the position report is. It can change quickly when a pilot turns or slows down.

**Departures** are climbing away from the field. The nearest aircraft appears first. The tracker does not know when an aircraft left the ground.

Tap an aircraft for its flight card. A route lookup can help identify the other airport. Only the selected flight needs a lookup. If a known route disagrees with the estimated arrival or departure airport, the tracker withholds that hint.

## Why a flight may be missing

The tracker requires a recent position, track, speed, altitude, vertical rate and known airport elevation. It excludes level flight and high crossings, and checks the direction and closest approach relative to the airport. Within 10 nautical miles it compares the track with the available runway directions. Where headings are missing, it requires a closer approach to the center.

The search limits are 30 nautical miles and 15 minutes ahead for arrivals, and 20 nautical miles for departures. Reports older than 30 seconds drop off the board. Aircraft on a base leg, in a hold or turning after takeoff may disappear. Close airports can be confused with each other. These estimates describe observed traffic only. Check the airport or airline for scheduled times, delays and cancellations.
