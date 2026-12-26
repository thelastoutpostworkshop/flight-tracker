# Local dashboard and wireless updates

Open Wi-Fi setup on the touchscreen. Join the displayed `Flight-XXXX` network on your phone, stay connected when asked, then open **http://192.168.4.1/**. The dashboard is served by the tracker and works offline. A single device can connect at a time.

The setup session pauses flight tracking. The tracker issues a fresh WPA2 password for each session and checks the local host and a session token before accepting changes. The site uses HTTP on that temporary network. Keep the displayed password private. The saved Wi-Fi password is never sent back to the browser. Closing setup switches off the access point.

## Settings

![The phone setup page with a saved network](dashboard.png)

- Choose **Keep saved Wi-Fi** to edit settings without re-entering credentials. Before a network has been saved, **Stay in demo mode** lets you adjust display and tracking settings alone.
- Use an airport shortcut or enter your own decimal coordinates. The selected location is sent to [adsb.fi](https://adsb.fi/) during live tracking.
- Change the radar, flight cycling, display, sleep schedule and alert options. Set the local UTC offset for the night schedule and adjust it when daylight saving time changes.
- **Save and restart** stores the settings in the device's local preferences. Existing network settings from v0.1 use the same storage format. Display settings use a separate record.

## Firmware

The first upgrade from v0.1 requires USB. Its single application partition cannot stage an over-the-air update. Install the `jc4827w543c` build with Arduino Maker Workshop using the dual-slot `min_spiffs` layout. This preserves the NVS location but changes the filesystem region. Back up any external filesystem data you need before changing layouts.

Subsequent updates can use the dashboard.

1. Build for the same JC4827W543C profile, using the 4 MB dual-slot layout.
2. Open **Firmware** on the local dashboard. Select `build/build_jc4827w543c/flight-tracker.ino.bin`. Merged flash images, bootloaders and ZIP packages are unsuitable.
3. Confirm you trust the file, then choose **Install firmware**. Unsaved changes on the Settings tab will be lost.
4. Keep the device powered through installation. After the restart, reconnect your phone to the usual Wi-Fi network. To verify the running build, compare the build ID in the 115200 baud serial log with the beginning of the compiled ELF file's SHA-256 hash.

The first half of the progress bar shows transfer into PSRAM. The tracker checks slot capacity, the ESP32-S3 application header, the tracker compatibility marker, segment bounds and the appended SHA-256 digest before writing the inactive slot. These checks detect mistakes and corruption. They do **not** authenticate the publisher. Use a build you trust.

The second half shows installation. Arduino Update verifies the application before switching the boot slot. If a transfer stops, reopen setup and try again. For an application that fails to start, recover over USB with a known working build.

## Developer checks

Run `node tests/web.mjs` to exercise the embedded JavaScript with a simulated browser form and mock upload responses. The `testWeb()` desktop checks cover option bounds, slot size, app headers and marker validation. They do not write to a device.

For an optional touch test in headless Chromium, run `node tests/dashboard.cjs` from the repository root with Playwright Core and its matching Chromium installed. You can supply an absolute path to the `playwright-core` module as the first argument. This loads the firmware's HTML with test values, intercepts network requests and verifies the form and update controls at widths of 360, 412 and 1024 pixels. The phone screenshot is saved to `out/phone.png`.

After compiling the tracker, run `python tools/check_ota.py` from the repository root. Pass an optional application file path to check a different build. This compiles the device's C++ preflight checks with a desktop C++17 compiler and verifies the image footer with Python's SHA-256 implementation. The tests use temporary copies for the wrong-chip, truncated and corrupted-footer cases. The original file stays unchanged.

The firmware checks use the documented [Espressif image format](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/advanced-topics/firmware-image-format.html) and [application descriptor](https://docs.espressif.com/projects/esp-idf/en/v6.0.1/esp32s3/api-reference/system/app_image_format.html).
