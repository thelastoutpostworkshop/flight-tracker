# Spotting history

Live sightings come from [adsb.fi](https://adsb.fi/). Keep the log for personal, noncommercial use under the provider's [terms](https://github.com/adsbfi/opendata#terms).

The log keeps the most recent observation for up to 128 aircraft, ordered by scan and then by distance. A report used for display animation never creates a sighting. Filters and zoom change the display only. Counters include all observations retained by the feed, up to 64 aircraft inside 50 NM of the selected center per scan.

Changing airports keeps one shared journal. The tracker clears old trails and starts checking for overhead passes at the new location. Returning to the location already in use keeps the current trails and pass counts.

## Reading the numbers

- **Today** counts each aircraft address once per local calendar day, up to 4,096 addresses. The tracker changes days on the next scan. In Auto and Home modes the day starts at midnight at your saved Home. You can follow airports across time zones without resetting your daily totals. In Fixed mode the day follows the selected offset. Moving the clock back across midnight keeps the current day’s totals until the calendar catches up. [Clock settings](../README.md#set-the-clock-and-time-zone)
- **7 days** includes today and the six previous dates. **30 days** includes today and the previous 29 dates. Each sums daily counts. An aircraft spotted on three dates contributes three to that total. Shorter retention settings limit both windows.
- **Peak** is the largest number of aircraft in a single scan during that period. **Closest** is the smallest reported horizontal distance. **Overhead** counts entries within 2 NM. Leaving the 2.5 NM radius or a gap over 90 seconds allows another pass.
- **Top types and airlines** use the first report of each address on each date. Unknown operators and empty type codes do not contribute to those rankings. Ties are sorted by code. The collection holds up to 512 different type and operator codes combined.
- **Milestones** track the number of different aircraft types in the chosen window. The first milestones are 1, 5, 10, 25 and 50. Counts can fall as dates age out of the window.
- **Watch** assigns one aircraft type. A fresh report for that type after an absence has priority over overhead, favorite and special alerts. The global alert setting, sleep and 15-second cooldown still apply.

Statistics follow the tracker across location changes. The brief movement trail is kept only in memory. Restored sightings retain identification, position, observation time and flight measurements. Restored speeds are rounded to whole knots and distances use horizontal components rounded to 0.01 NM.

## Collection and achievements

Open **Explore → Collection** to browse the aircraft, types, airlines and places you have seen.

| Choose an aircraft | Review your visits |
| --- | --- |
| ![Collection sorted by recent sightings](collection.png) | ![Example registration and visits](exhibit.png) |

- **Aircraft** uses the most recent 128 records. Tap a registration to see the first and last observation times, visits and nearest horizontal distance. A new visit starts after a gap over 90 seconds or a station change. These extra measurements start with the first report in memory and reset after eviction or reboot. A restored record can show only its last observation until the aircraft returns. Opening a card can trigger an [aircraft photo lookup](info.md#aircraft-photos).
- **Types** and **Airlines** use the saved tally. Tap a row for a chart with the most recent day on the right. A gold 1 means one aircraft-day during your retained period. A single observation here says nothing about how rare that model is worldwide.
- **Places** compares peak traffic, the number of overhead passes and the closest report at the last 12 tracking points used since startup. These counters stay in memory.
- **Explore → Achievements** has 12 goals based on your retained spotting statistics. They include single-scan peaks, overhead passes, different types, operators and aircraft-days. As the window rolls forward or you shorten retention, a goal can become available again.

The [replay timeline](replay.md) runs independently of these counters. Playing a track never adds sightings, achievements or alerts.

## Storage and retention

With saving enabled, the tracker keeps up to **1**, **7** or **30** local dates. In **Session** mode the tracker skips reading sightings into the log at startup and pauses checkpoint writes. The session can keep up to 30 days in memory. Selecting Session preserves earlier checkpoints on flash. Turning saving back on allows the current log to be saved again. Retention settings control displayed history and new saves. They are not a secure erase feature.

The first nonempty live scan creates a checkpoint on an unused journal. Later scans trigger an update about once an hour, with an additional save before a controlled restart. Sudden power loss can lose changes since the last completed checkpoint. Demo data and automated touch tests use isolated memory. Favorites and preferences have separate storage keys.

The 4 MB [USB layout](../partitions.csv) reserves 128 KiB at `0x3D0000`. This firmware uses that partition directly, without mounting a filesystem. Two alternating banks each hold one checkpoint. The writer processes a sector at a time, writes the header last, then rereads and validates the data. On boot the tracker chooses the newest complete checkpoint with a valid checksum. A failed update leaves the previous bank intact.

The tracker claims this partition only when every byte is erased or it already carries the tracker journal marker. Do not upload a filesystem image over a journal you want to keep. The on-device journal holds unencrypted aircraft positions, times and identifiers. Treat the flash and any backups as private.

### Compact NVS storage

If the 128 KiB partition contains unrelated data or the layout differs, the tracker leaves it untouched and tries a smaller checkpoint in the tracker's existing NVS namespace. The startup log reports the active storage mode and how many records were restored. The compact `journal-v1` record uses 2,936 bytes. Each write checks for at least 128 available NVS entries to leave room for settings and favorites. A full NVS partition or an invalid compact record leaves the tracker in RAM mode without erasing anything.

The live log still holds up to 128 aircraft. After a restart, compact storage restores the 10 most recent sightings, daily totals for the selected retention window and daily counts for up to six leading aircraft types and six leading airlines across that window. The other types and airlines leave the collection at restart. Daily overhead totals in the compact checkpoint are capped at 65,535.

Compact storage saves exact duplicate detection for up to 256 addresses on the current date. For busier days, the checkpoint uses an 8,192-bit Bloom filter. After reboot, a new address can match the filter by coincidence and be omitted from the day's counts. Previously recorded addresses still count only once. The filter resets with the local calendar day.

## Tests

`tests/journal.cpp` exercises the checkpoint logic against a simulated 128 KiB partition and an in-memory NVS record. Tests cover the daily address limit, retention, collection rankings, type watches, counter rollover, interrupted saves at each sector boundary, damaged checkpoints, low NVS space, duplicate detection after restart and refusal to overwrite unknown data. Run the desktop suite with `python tools/test.py`.
