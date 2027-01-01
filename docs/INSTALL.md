# Flight Tracker setup

## Choose the right board

Check the last letter on the board or in your order. Both models have a 480 × 272 display and look similar. The USB port cannot identify the touch panel.

| Model | Touchscreen | Map controls |
| --- | --- | --- |
| **JC4827W543C** | Capacitive · GT911 | Drag, pinch or tap the range in Full view. |
| **JC4827W543R** | Resistive · XPT2046 | Press with a finger or blunt stylus. Drag to pan and tap the range to zoom. |

The R version still needs testing on a physical panel. If you have an R board, please try the checks below and share your results. Neither build is for the model ending in N.

## Install by USB

1. Back up the current firmware and settings if you need them. Installing replaces the program and partition table.
2. Use a USB data cable and close any serial monitor. In the firmware uploader, select Flight Tracker and the exact model. Leave full flash erase off to keep settings and the spotting log on a compatible Flight Tracker layout.
3. Connect to the board, install and wait for verification. Press RESET if the tracker does not restart. A fresh board starts with sample flights marked **DEMO**.

For manual installation with esptool 5, extract the ZIP and open a terminal in the folder containing the four binaries for **one** variant. Replace `PORT` with the board's serial port.

```sh
esptool --chip esp32s3 --port PORT write-flash 0x0 bootloader.bin 0x8000 partitions.bin 0xe000 boot_app0.bin 0x10000 flight-tracker.bin
```

Always use the matching four files together. Updates use USB. There is a single application slot and no automatic rollback.

## Try it offline

Tap an aircraft or its label to select it. Open **Details** and swipe through the four pages. On **Full**, drag the map and tap **Center** to return to your tracking point. Tap the range in the top right to cycle through 10, 25 and 50 NM.

**R screen misaligned?** Hold the screen while powering on or pressing RESET. When **Touch calibration** appears, lift your finger. Press and release the four corner targets in order, then the center target. Wait for **Calibration saved**. Restart and check the corners. A missed center or a 12-second timeout keeps the previous calibration.

If you report a problem, include your board model, the build ID if available, whether you used a finger or stylus and what happened when tapping, dragging and restarting. Keep passwords, QR codes and home coordinates private.

## Connect for live flights

1. Open **More → Wi-Fi**. Join the temporary Flight network using the first QR code. Open the second QR code or visit http://192.168.4.1/ while connected.
2. Enter the details of a secured 2.4 GHz Wi-Fi network. Choose an airport or enter a tracking location. Tap **Save and restart**. Live requests send the selected coordinates to adsb.fi.
3. Reconnect your phone to the same trusted network. Open **More → Live** on the tracker and visit http://flight-tracker.local/ or scan the dashboard QR code. **More → Wi-Fi** opens settings. The active page uses unencrypted HTTP and anyone on that network can access it without a code.

Use Flight Tracker for personal, noncommercial hobby spotting. Coverage varies. Reports can be delayed or missing. Never use this display for navigation or collision avoidance.

[Full user guide and support](https://github.com/thelastoutpostworkshop/flight-tracker) · [R model checklist](https://github.com/thelastoutpostworkshop/flight-tracker/blob/main/docs/resistive.md)
