# Help test Flight Tracker on the JC4827W543R

Use this test build only on the **JC4827W543R** with the XPT2046 resistive screen. Check the model on your board or order. The USB port name cannot tell the R and C versions apart. The **JC4827W543C** uses the separate capacitive build.

You can do the entire touch check in **DEMO** without setting up Wi-Fi. Start with the factory touch settings. A fingertip or a blunt plastic stylus works best. Keep light, steady pressure as you drag and lift between taps.

## Install

If you have the source code, open Flight Tracker in Arduino Maker Workshop, select **jc4827w543r**, compile and upload over USB. If you received a test ZIP, follow its **INSTALL.txt** instead. Flashing replaces the program on your board. Back up anything you need first.

## Check the screen

1. **Start up.** Check that the image is upright and fills the screen. Tap once to skip the intro. Leave the board alone for a minute and watch for unexpected taps.
2. **Try the edges.** Tap the airport name in the top left. Try the tabs and keyboard near the edges. Return to Radar and open **More** in the bottom right. A held press should activate only once.
3. **Pan and zoom.** Open **Full**. Drag the map in both directions and tap **Center**. Tap the range at the upper right three times. You should cycle through 10, 25 and 50 NM and return to your starting range. The R panel reads one contact at a time.
4. **Swipe.** Open **Nearby** and tap the far right of an aircraft row. Swipe left and right through Overview, Flight, Telemetry and Technical. Lifting your finger after a swipe should not open an unrelated button.
5. **Calibrate and restart.** Use the steps below, then restart without touching the screen. Check the corners again. A saved calibration should still apply.

## Calibrate the touch position

1. Hold the screen down while turning the board on or pressing and releasing **RESET**. Keep pressing until **Touch calibration** appears. Lift your finger.
2. Press the center of each target until it fills in, then lift. Follow the targets clockwise from the top left.
3. The fifth target checks the center of the screen. **Calibration saved** means your board will use the new settings after a restart.
4. To cancel, leave the next target untouched for 12 seconds. A timeout, inconsistent corner positions or a missed center check keeps the previous calibration. **Calibrated for this session** means the correction is temporary.

Calibration changes only the touch settings. You can repeat it even if the normal buttons are too far off to use.

## Report back

Include the following details when you send your feedback. A short video showing where you press is helpful. Keep Wi-Fi credentials, QR codes and home coordinates out of your report.

```text
Board model and revision
Build ID (if available)
Finger or stylus
Image orientation and intro tap
Corner accuracy before and after calibration
Calibration message and whether it survived a restart
Drag, range button and aircraft swipes
Missed, repeated or unexpected touches
Steps to reproduce any problem
```

Optional diagnostics are available over USB at **115200 baud**. The periodic tracker line reports `XPT2046=READY` after the driver starts. It changes to `XPT2046=TOUCHED` after a filtered contact in the app. `XPT2046=FAIL` means initialization failed. READY alone cannot confirm the screen is connected. For an alignment problem, include just the build ID and the five `[touch] target` lines from calibration if available.
