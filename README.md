# Neutron Screen Magic

Neutron Screen Magic is a portable Windows app for the **XYZ Neutron X Pro** case display (462 × 1920). It connects directly over USB and works without XYZ Nexus Software.

You can use the display to monitor your PC, check the weather, show a clock, run a generative animation or display your own wallpaper with the time and date over it.

**[Download the latest portable ZIP](https://github.com/adri72/Neutron-Screen-Magic/releases/latest)** · [Installation](#installation) · [Screenshots](#screenshots) · [Troubleshooting](#troubleshooting)

<p align="center">
  <a href="readme_images/Neutron%20Screen%20Magic%20Screenshots%20-%203-1.jpg"><img src="readme_images/Neutron%20Screen%20Magic%20Screenshots%20-%203-1.jpg" width="480" alt="XYZ Neutron X Pro case with the Chronograph clock on its front display"></a>
</p>

## Installation

### 1. Run the portable app

1. Download the ZIP ending in `-Portable.zip` from [GitHub Releases](https://github.com/adri72/Neutron-Screen-Magic/releases/latest). Extract it into a folder where you can save files.
2. If XYZ Nexus Software is running, close it from the Windows notification area so Neutron Screen Magic can access the display.
3. Run `NeutronScreenMagic.exe`. Open **Clock** and select **Apply clock** to test the connection.

Keep all the files together. The ZIP includes `libusb-1.0.dll`, which Neutron Screen Magic uses to communicate with the display, and the sensor helper, `NeutronTelemetryHelper.exe`. There's no need to install .NET separately.

### 2. Set up the USB driver if the screen doesn't update

If you see the clock on the case display, your USB connection is working. If you still see the previous image, check the USB connection first.

Windows already includes Microsoft's **WinUSB** driver. You may need to use [Zadig](https://zadig.akeo.ie/) once to assign it to the display.

1. Exit Neutron Screen Magic. Download Zadig and run it as administrator.
2. Choose **Options → List All Devices**.
3. Select **HL-VMAX-USB-Device (Interface 0)**. Confirm that the USB ID is `33C3 0E02` and the interface is `00` (`MI_00`).
4. If the current driver is already **WinUSB**, close Zadig. Otherwise, select **WinUSB** as the target and click **Install Driver** or **Replace Driver**.
5. Reopen Neutron Screen Magic and select **Apply clock** again. You can delete Zadig after setup.

> [!IMPORTANT]
> Change only **Interface 0**. If the device name, USB ID or interface differs, stop before installing. Leave **Interface 1** (the serial port) and all other devices untouched.

### 3. Enable hardware sensors (optional)

If you'd like to use **Telemetry** or show CPU and GPU temperatures on the **Mission Control** clock face, you'll need **PawnIO**.

Open **Telemetry**. If you see **Start telemetry**, PawnIO is already installed. Click it and approve the Windows prompt to run `NeutronTelemetryHelper.exe` as administrator.

If you see **Download PawnIO** instead, click it to open the [PawnIO website](https://pawnio.eu/). Download and run the installer, then restart Windows if prompted. Go back to **Telemetry** and click **Start telemetry**.

PawnIO is a Windows driver that lets the sensor helper read values such as CPU temperature and fan speed. The helper uses **LibreHardwareMonitor**, which comes with Neutron Screen Magic. Windows asks for administrator permission each time the helper starts.

Deleting the Neutron Screen Magic folder leaves PawnIO installed. To remove it, follow the instructions on the PawnIO site.

### Updating

Right-click the Neutron Screen Magic icon in the notification area and select **Exit**. Extract the new ZIP into the same folder to keep your preferences. If you prefer to use a different folder, copy `settings.ini` over as well.

## Screenshots

Select either image to open it at full size.

<a href="readme_images/Neutron%20Screen%20Magic%20Screenshots%20-%201-1.jpg"><img src="readme_images/Neutron%20Screen%20Magic%20Screenshots%20-%201-1.jpg" width="900" alt="Telemetry, Clock, Weather, Generative and Wallpaper displayed side by side"></a>

*From left to right, Telemetry, Clock, Weather, Generative and Wallpaper with the clock overlay.*

<a href="readme_images/Neutron%20Screen%20Magic%20Screenshots%20-%202-1.jpg"><img src="readme_images/Neutron%20Screen%20Magic%20Screenshots%20-%202-1.jpg" width="900" alt="Windows app showing the Wallpaper, Telemetry, Clock and Generative tabs"></a>

*Desktop controls for Wallpaper, Telemetry, Clock and Generative.*

## Display modes

You can switch tabs without interrupting what's on the display. Once you've chosen a mode, click **Apply** or **Start**. The **Current Mode** line tells you what's running, even if you're looking at a different tab.

When you exit Neutron Screen Magic, the last image stays on the display. Keep the app running if you want the clock, sensor readings, animations or weather to keep updating.

### Wallpaper

Select **Browse**, choose an image and click **Apply wallpaper**. **Fill** crops the edges to cover the screen. **Fit** keeps the whole image visible with black bars as needed. **Center** places the image in the middle. **Stretch** scales it to the panel dimensions.

Enable **Show clock and date** to overlay the time. **Auto text color** chooses white or black based on the image behind the text. The **Clock** tab controls the time format, seconds and date visibility.

### Telemetry

Select **Start telemetry** and toggle the cards you want to see. Changes appear immediately. The dashboard shows CPU and GPU readings, memory use, disk activity, network speeds and cooling fans.

In **Options → Telemetry**, set the refresh interval (1–30 seconds), how long each page of fan readings stays on screen (3–60 seconds) and whether to show fans at 0 RPM. Cooling shows up to four fans per page. A dash means the reading is unavailable.

### Clock

Choose a face and select **Apply clock**. Dates and times follow your Windows regional settings. To use a different time format across all modes, change **Windows default** to **12-hour clock** or **24-hour clock**. You can also show the date and seconds. Choose **Custom** to pick a color or enter RGB values.

| Face | What it shows |
| --- | --- |
| Chronograph | Analog dial, digital time, monthly calendar, day progress and ISO week number |
| Mission Control | Local and secondary time, system uptime, memory use and optional CPU/GPU temperatures |
| Calendar Clock | Large time and date, monthly calendar, week number and progress through the month and year |
| Circles | Rings for hours, minutes and seconds. Hide seconds to show the day of the month in the third ring. |

Mission Control uses a fixed UTC offset for the second clock. Adjust it manually when daylight saving time changes.

### Generative

Choose **Flow Field**, **Liquid Waves**, **Star Tunnel** or **Orbital Geometry** and select **Start animation**. Adjust the palette, speed, density, glow and frame limit during playback. **Randomize** starts a new variation.

10 FPS is a good starting point. If you'd like smoother motion, try a higher frame limit. This can increase CPU usage and USB traffic.

### Weather

Enter a city, select **Search**, choose the matching location and click **Start weather**. The display shows the city's local time and current conditions. You can toggle the next eight hours and eight-day outlook independently, choose °C or °F and refresh every 15, 30 or 60 minutes.

When you search for a city, Neutron Screen Magic sends the search text to Open-Meteo. It uses the coordinates of the city you select to retrieve the forecast. If the connection drops, **OFFLINE / SAVED** indicates you're seeing the last forecast saved for that city in `weather-cache.json`.

Forecasts by [Open-Meteo](https://open-meteo.com/) under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Location data by GeoNames via Open-Meteo. The free endpoint is for non-commercial use.

## Window and startup

- **Minimize and exit.** By default, **X** minimizes Neutron Screen Magic to the notification area. Click the tray icon once to restore it. Choose **Exit** from the tray or window icon menu to quit.
- In **Options → General**, you can change how **X** and **Minimize** work, start the app with Windows, reconnect automatically and restore the last mode when you open the app.
- **Screenshot** saves the last frame successfully sent to the display as a PNG or JPEG.

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| **Current Mode** shows **None** | Check the display's USB connection. If Windows detects the display but Neutron Screen Magic cannot open it, close XYZ Nexus Software and check the [USB driver](#2-set-up-the-usb-driver-if-the-screen-doesnt-update). |
| Windows cannot find `libusb-1.0.dll` | Extract the complete portable ZIP again. Keep the DLL beside `NeutronScreenMagic.exe`. |
| Sensor readings are missing | Check the [sensor setup](#3-enable-hardware-sensors-optional), restart telemetry and approve the helper prompt. Available readings vary by hardware. |
| CPU fan shows a dash | Check **Cooling**. If your motherboard reports a generic name such as **Fan #1**, you'll find it there. |
| The clock or forecast stopped updating | Keep Neutron Screen Magic running in the notification area. Check the internet connection for weather updates. |

## Build from source

Use Linux with Bash, curl, tar, xz, 7-Zip (`7z`) and the .NET 10 SDK. From the repository root, run the following commands.

```sh
bash scripts/fetch-build-deps.sh
bash scripts/build-windows.sh
```

The first script downloads the native dependencies and verifies their SHA-256 checksums. The second cross-compiles the C++20 Windows app and publishes the self-contained C# helper into `out/Portable/`.

Both executables use the root [VERSION](VERSION) file. To publish a release, the maintainer updates `VERSION` and runs [Build and release portable app](https://github.com/adri72/Neutron-Screen-Magic/actions/workflows/release.yml) manually on `main`. The ZIP is published only after the checks pass.

## Contributing

Fork the repository and open a pull request against `main`. See the [contribution guide](CONTRIBUTING.md) for testing and submission details.

## License

Neutron Screen Magic is available under the [MIT License](LICENSE). Third-party components retain their own licenses.

## Third-party software and licenses

- [artinchip-linux by hevnsnt](https://github.com/hevnsnt/artinchip-linux) — USB authentication and JPEG transfer
- [libusb](https://github.com/libusb/libusb/tree/v1.0.27) — USB communication
- [LibTomMath](https://github.com/libtom/libtommath/tree/v1.3.0) — Large integer calculations
- [stb](https://github.com/nothings/stb) — Image loading, resizing and saving
- [LibreHardwareMonitor](https://github.com/LibreHardwareMonitor/LibreHardwareMonitor/tree/v0.9.6) — Hardware sensor readings
- [.NET](https://github.com/dotnet/runtime) — Runtime for the telemetry helper
- [PawnIO](https://pawnio.eu/) — Optional sensor driver, installed separately
- [Zadig](https://zadig.akeo.ie/) — WinUSB setup tool, downloaded separately

You’ll find the [license texts](LICENSES/) in the repository and the notices for bundled components at the end of the portable README.txt.
