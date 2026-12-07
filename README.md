# Neutron Screen Magic

Control the **XYZ Neutron X Pro** case display (462 × 1920) from Windows. Choose a wallpaper, monitor your PC, display a clock, run an animation or check the weather. Magic connects directly over USB and works without XYZ Nexus.

**[Download the latest portable ZIP](https://github.com/adri72/Neutron-Screen-Magic/releases/latest)** · [Installation](#installation) · [Screenshots](#screenshots) · [Troubleshooting](#troubleshooting)

<p align="center">
  <a href="readme_images/Neutron%20Screen%20Magic%20Screenshots%20-%203-1.jpg"><img src="readme_images/Neutron%20Screen%20Magic%20Screenshots%20-%203-1.jpg" width="480" alt="XYZ Neutron X Pro case with the Chronograph clock on its front display"></a>
</p>

## Installation

### 1. Run the portable app

1. Download the ZIP ending in `-Portable.zip` from [GitHub Releases](https://github.com/adri72/Neutron-Screen-Magic/releases/latest). Extract it into a folder where you can save files.
2. If XYZ Nexus is running, exit it from the Windows notification area so it releases the display.
3. Run `NeutronScreenMagic.exe`. Open **Clock** and select **Apply clock** to test the connection.

Keep the extracted files together. Magic includes `libusb-1.0.dll` for USB communication and a self-contained sensor helper. You can run the app without installing .NET separately.

### 2. Set up the USB driver if the screen doesn't update

**If the clock appears, skip this step.** If the screen still shows the old image, check the USB connection first.

Magic uses Microsoft's **WinUSB** driver to send images to the display. Windows includes WinUSB. [Zadig](https://zadig.akeo.ie/) lets you assign it to the correct USB interface.

1. Exit Magic. Download Zadig and run it as administrator.
2. Choose **Options → List All Devices**.
3. Select **HL-VMAX-USB-Device (Interface 0)**. Confirm that the USB ID is `33C3 0E02` and the interface is `00` (`MI_00`).
4. If the current driver is already **WinUSB**, close Zadig. Otherwise, select **WinUSB** as the target and click **Install Driver** or **Replace Driver**.
5. Reopen Magic and select **Apply clock** again. You can delete Zadig after setup.

> [!IMPORTANT]
> Change only **Interface 0**. If the device name, USB ID or interface differs, stop before installing. Leave **Interface 1** (the serial port) and all other devices untouched.

### 3. Enable hardware sensors (optional)

Skip this step unless you want **Telemetry** or CPU/GPU temperatures on the **Mission Control** clock.

1. Open **Telemetry**. If the button says **Start telemetry**, PawnIO is already installed.
2. If it says **Download PawnIO**, select it to open the [official PawnIO site](https://pawnio.eu/). Download and run the installer. Restart Windows if prompted.
3. Return to **Telemetry**, select **Start telemetry** and approve the Windows administrator prompt for `NeutronTelemetryHelper.exe`.

**PawnIO** is a separate Windows driver that gives the sensor helper access to hardware readings such as CPU temperature and motherboard fan speed. The helper includes **LibreHardwareMonitor**, the library that reads those sensors. The helper runs locally and requires administrator permission each time it starts.

PawnIO stays installed if you delete Magic's folder. To remove it, follow the instructions on the PawnIO site.

### Updating

Exit Magic using **Exit** in the tray menu, then extract the new portable ZIP into the existing folder. Your preferences stay in `settings.ini`. If you move Magic to a different folder, copy that file too.

## Screenshots

Select either image to open it at full size.

<a href="readme_images/Neutron%20Screen%20Magic%20Screenshots%20-%201-1.jpg"><img src="readme_images/Neutron%20Screen%20Magic%20Screenshots%20-%201-1.jpg" width="900" alt="Telemetry, Clock, Weather, Generative and Wallpaper displayed side by side"></a>

*From left to right, Telemetry, Clock, Weather, Generative and Wallpaper with the clock overlay.*

<a href="readme_images/Neutron%20Screen%20Magic%20Screenshots%20-%202-1.jpg"><img src="readme_images/Neutron%20Screen%20Magic%20Screenshots%20-%202-1.jpg" width="900" alt="Windows app showing the Wallpaper, Telemetry, Clock and Generative tabs"></a>

*Desktop controls for Wallpaper, Telemetry, Clock and Generative.*

## Display modes

You can browse tabs while the current mode keeps running. Use the **Apply** or **Start** button to switch the display. **Current Mode** shows what's on the screen. When you exit Magic, the last image stays visible and live updates stop.

### Wallpaper

Select **Browse**, choose an image and click **Apply wallpaper**. **Fill** crops the edges to cover the screen. **Fit** keeps the whole image visible with black bars as needed. **Center** places the image in the middle. **Stretch** scales it to the panel dimensions.

Enable **Show clock and date** to overlay the time. **Auto text color** chooses white or black based on the image behind the text. The **Clock** tab controls the time format, seconds and date visibility.

### Telemetry

Select **Start telemetry** and toggle the cards you want to see. Changes appear immediately. The dashboard shows CPU and GPU readings, memory use, disk activity, network speeds and cooling fans.

In **Options → Telemetry**, set the refresh interval (1–30 seconds), how often fan pages rotate (3–60 seconds) and whether to show fans at 0 RPM. Cooling shows up to four fans per page. A dash means the reading is unavailable.

### Clock

Choose a face and select **Apply clock**. Customize the accent color, 12- or 24-hour format, date and seconds. Choose **Custom** to pick a color or enter RGB values.

| Face | What it shows |
| --- | --- |
| Chronograph | Analog dial, digital time, monthly calendar, day progress and ISO week number |
| Mission Control | Local and secondary time, system uptime, memory use and optional CPU/GPU temperatures |
| Calendar Clock | Large time and date, monthly calendar, week number and progress through the month and year |
| Circles | Rings for hours, minutes and seconds. Hide seconds to show the day of the month in the third ring. |

Mission Control uses a fixed UTC offset for the second clock. Adjust it manually when daylight saving time changes.

### Generative

Choose **Flow Field**, **Liquid Waves**, **Star Tunnel** or **Orbital Geometry** and select **Start animation**. Adjust the palette, speed, density, glow and frame limit during playback. **Randomize** starts a new variation.

Start at 10 FPS. Higher frame limits can increase CPU use and USB traffic.

### Weather

Enter a city, select **Search**, choose the matching location and click **Start weather**. The display shows the city's local time and current conditions. You can toggle the next eight hours and eight-day outlook independently, choose °C or °F and refresh every 15, 30 or 60 minutes.

Weather sends your search text and selected coordinates to Open-Meteo. It requires internet access for new forecasts. If a refresh fails, **OFFLINE / SAVED** identifies the last forecast saved for that location in `weather-cache.json`.

Forecasts by [Open-Meteo](https://open-meteo.com/) under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Location data by GeoNames via Open-Meteo. The free endpoint is for non-commercial use.

## Window and startup

- **Minimize and exit.** By default, **X** minimizes Magic to the notification area. Click the tray icon once to restore it. Choose **Exit** from the tray or window icon menu to quit.
- **Options → General** controls what **X** and Minimize do, startup with Windows, automatic reconnection and restoration of the last active mode.
- **Screenshot** saves the last frame successfully sent to the display as a PNG or JPEG.

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| **Current Mode** shows **None** | Check the display's USB connection. If Windows detects the display but Magic cannot open it, close XYZ Nexus and check the [USB driver](#2-set-up-the-usb-driver-if-the-screen-doesnt-update). |
| Windows cannot find `libusb-1.0.dll` | Extract the complete portable ZIP again. Keep the DLL beside `NeutronScreenMagic.exe`. |
| Sensor readings are missing | Check the [sensor setup](#3-enable-hardware-sensors-optional), restart telemetry and approve the helper prompt. Available readings vary by hardware. |
| CPU fan shows a dash | Check **Cooling**. Magic keeps generic names like **Fan #1** there unless the motherboard identifies a CPU fan. |
| The clock or forecast stopped updating | Keep Magic running in the notification area. Check the internet connection for weather updates. |

## Build from source

Use Linux with Bash, curl, tar, xz, 7-Zip (`7z`) and the .NET 10 SDK. From the repository root, run the following commands.

```sh
bash scripts/fetch-build-deps.sh
bash scripts/build-windows.sh
```

The first script downloads the native dependencies and verifies their SHA-256 checksums. The second cross-compiles the C++20 Windows app and publishes the self-contained C# helper into `out/Portable/`.

Both executables use the root [VERSION](VERSION) file. The [release workflow](.github/workflows/release.yml) runs the renderer and Windows checks, then packages and publishes the ZIP.
