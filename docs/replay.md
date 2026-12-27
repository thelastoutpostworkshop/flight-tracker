# What just flew over?

Open **Spotter → Replay**. If you heard a plane a few minutes ago, choose **15 min**, tap **All flights** to switch to **Overhead**, then look for the time you heard it. Overhead includes passes with a reported position within 2 nautical miles (3.7 km) of your tracking point. When you track an airport, this distance is measured from that airport. Switch back to Home to start recording passes there.

## Read the timeline

![Flight history and time filters on the touchscreen](timeline.png)

Each row shows the time, aircraft, altitude, speed and horizontal distance at the closest **reported** position in the selected window. The newest closest passes appear first. Gold marks overhead passes. Tap **Overhead** to show all flights again, choose **30 min** or **60 min** to look further back, and use **Prev** and **Next** for more results.

The touchscreen uses the tracker's clock. A negative time shows minutes and seconds ago in Demo or while the clock is unavailable. The phone uses its own time zone.

## Replay a pass

![Recorded flight paused on an offline map](replay.png)

Tap a row. A flight with multiple reports starts playing automatically at 10× speed on first use.

- The white target marks your tracking point. North is up. The tracker fits the recorded path onto an offline map where available and uses a compass elsewhere.
- Each dot marks a report. The teal line shows the path already played and blue shows the rest. The gold ring marks the closest recorded position.
- Tap **Pause** or drag the slider to inspect a moment. **Play** resumes. Tap the speed to cycle through 10×, 30×, 60× and 1×.
- Tap **Closest** to pause at the closest recorded position. The gold tick on the slider marks that moment.
- **History** returns to the timeline. Reopen the row to include reports that arrived during playback.

A single report shows a still position. The animation between reports estimates motion and instrument readings. A turn between two reports can bring a plane closer than the displayed minimum.

## Replay on a phone or computer

| History | Recorded path |
| --- | --- |
| ![Timeline in the phone dashboard](phone-history.png) | ![Scrubbing a recorded pass](phone-replay.png) |

Open **More → Live** on the tracker, then choose **History** at [http://flight-tracker.local/](http://flight-tracker.local/) on your local Wi-Fi. Select a window and a flight. Use **Play**, **Closest pass** or the slider to step through the recorded positions on a north-up plot. **Refresh** updates the list. Phone playback is independent of the touchscreen.

## What gets recorded?

The tracker keeps the latest hour in memory for the current tracking point. It starts collecting as soon as aircraft reports arrive. Changing the coordinates or restarting clears this timeline. The separate [spotting journal](journal.md) has its own retention settings.

The tracker normally receives a scan about every 15 seconds, with up to 64 aircraft within 50 NM. The timeline includes reports outside your current zoom and display filters. A gap of more than 90 seconds, an implausible jump, or a return within 2 NM after leaving the 2.5 NM radius starts another track.

A plane can pass between scans. If you cannot find it under **Overhead**, try **All flights**. An internet outage stops new reports. You can still review recent passes on the touchscreen until they age out.
