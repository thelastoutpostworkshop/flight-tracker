# Spotting history

Live sightings come from [adsb.fi](https://adsb.fi/). Keep the log for personal, noncommercial use under the provider's [terms](https://github.com/adsbfi/opendata#terms).

The log keeps the most recent observation for up to 128 aircraft, ordered by scan and then by distance. A report used for display animation never creates a sighting. Filters and zoom change the display only. Counters include all observations retained by the feed, up to 64 aircraft inside 50 NM of the selected center per scan.

## Reading the numbers

- **Today** counts each aircraft address once per local calendar day, up to 4,096 addresses. The tracker changes days on the next scan. The clock uses the same UTC offset as the display.
- **7 days** includes today and the six previous dates. **30 days** includes today and the previous 29 dates. Each sums daily counts. An aircraft spotted on three dates contributes three to that total. Shorter retention settings limit both windows.
- **Peak** is the largest number of aircraft in a single scan during that period. **Closest** is the smallest reported horizontal distance. **Overhead** counts entries within 2 NM. Leaving the 2.5 NM radius or a gap over 90 seconds allows another pass.
- **Top types and airlines** use the first report of each address on each date. Unknown operators and empty type codes do not contribute to those rankings. Ties are sorted by code. The collection holds up to 512 different type and operator codes combined.
- **Milestones** track the number of different aircraft types in the chosen window. The first milestones are 1, 5, 10, 25 and 50. Counts can fall as dates age out of the window.
- **Watch** assigns one aircraft type. A fresh report for that type after an absence has priority over overhead, favorite and special alerts. The global alert setting, sleep and 15-second cooldown still apply.

Statistics follow the tracker across location changes. The brief movement trail is kept only in memory. Restored sightings retain identification, position, observation time and flight measurements. Restored speeds are rounded to whole knots and distances use horizontal components rounded to 0.01 NM.

## Storage and retention

With saving enabled, the tracker keeps up to **1**, **7** or **30** local dates. In **Session** mode the tracker skips reading sightings into the log at startup and pauses checkpoint writes. The session can keep up to 30 days in memory. Selecting Session preserves earlier checkpoints on flash. Turning saving back on allows the current log to be saved again. Retention settings control displayed history and new saves. They are not a secure erase feature.

The first nonempty live scan creates a checkpoint on an unused journal. Later scans trigger an update about once an hour, with an additional save before a controlled restart. Sudden power loss can lose changes since the last completed checkpoint. Demo data and automated touch tests use isolated memory. Favorites and preferences use separate storage.

The 4 MB `min_spiffs` profile reserves 128 KiB at `0x3D0000`. This firmware uses that partition directly, without mounting a filesystem. Two alternating banks each hold one checkpoint. The writer processes a sector at a time, writes the header last, then rereads and validates the data. On boot the tracker chooses the newest complete checkpoint with a valid checksum. A failed update leaves the previous bank intact.

The tracker claims this partition only when every byte is erased or it already carries the tracker journal marker. If it holds unrelated data or the layout differs, the tracker keeps the log in memory and leaves the partition alone. Do not upload a filesystem image over a journal you want to keep. The on-device journal holds unencrypted aircraft positions, times and identifiers. Treat the flash and any backups as private.

## Tests

`tests/journal.cpp` exercises the same read and write logic against a simulated 128 KiB partition. Tests cover the daily address limit, retention, collection rankings, type watches, counter rollover, interrupted saves at each sector boundary, a damaged checkpoint and refusal to overwrite unknown data. Run the desktop suite with `python tools/test.py`.
