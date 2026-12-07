# Neutron Screen Magic

Portable native Windows app for the XYZ Neutron X Pro Display.

## Downloads

Download the portable ZIP from [GitHub Releases](https://github.com/adri72/Neutron-Screen-Magic/releases).


Portable Windows utility for the XYZ Neutron X Pro USB display (462 x 1920).
XYZ Nexus Software is not required. Five modes are available: Wallpaper, Telemetry,
Clock, Generative and Weather. The display retains its last image after the app exits.

<p align="center">
  <a href="readme_images/Neutron%20Screen%20Magic%20Screenshots%20-%203-1.jpg"><img src="readme_images/Neutron%20Screen%20Magic%20Screenshots%20-%203-1.jpg" width="480" alt="XYZ Neutron X Pro case with the Chronograph clock on its front display"></a>
</p>

## Quick Start

1. Extract the complete ZIP to a writable folder.
2. Exit XYZ Nexus if it is installed and running.
3. Run NeutronScreenMagic.exe.
4. Select a mode and use its main action button.

Updating: Exit Neutron Screen Magic and extract the new ZIP into the existing application folder. Your preferences will be preserved automatically. If moving to a different folder, copy settings.ini to retain your preferences.

## Screenshots

Select an image to view it at full size.

### Display modes

<a href="readme_images/Neutron%20Screen%20Magic%20Screenshots%20-%201-1.jpg"><img src="readme_images/Neutron%20Screen%20Magic%20Screenshots%20-%201-1.jpg" width="900" alt="Telemetry, Clock, Weather, Generative and Wallpaper displayed side by side"></a>

*From left to right, Telemetry, Clock, Weather, Generative and Wallpaper with the clock overlay.*

### Desktop controls

<a href="readme_images/Neutron%20Screen%20Magic%20Screenshots%20-%202-1.jpg"><img src="readme_images/Neutron%20Screen%20Magic%20Screenshots%20-%202-1.jpg" width="900" alt="Windows app showing the Wallpaper, Telemetry, Clock and Generative tabs"></a>

*Choose an image, toggle sensor cards, customize a clock face or adjust animation settings.*

## One-Time Display Driver Setup

Neutron Screen Magic communicates directly with the XYZ Neutron X Pro display using Microsoft's WinUSB driver. Windows includes this driver, but you may need to associate it with the display using a free utility called Zadig.

If Neutron Screen Magic already works with your display, you can skip this section.
1. Download Zadig and run it as Administrator.
2. Select Options → List All Devices.
3. Select HL-VMAX-USB-Device (Interface 0) from the device dropdown.
4. Confirm that the USB ID reads 33C3 0E02.
5. Select WinUSB as the target driver.
6. Click Install Driver or Replace Driver and wait for completion.
7. Launch Neutron Screen Magic.
   
Important: Only change the driver for Interface 0. Leave Interface 1 (USB serial/COM port) and all other USB devices untouched.

You can delete Zadig once the installation is complete.

## Wallpaper

Choose an image, a layout, and Apply wallpaper:
  Fill     Preserve proportions and crop excess edges.
  Fit      Preserve the complete image with black bars if required.
  Center   Keep native image dimensions and center it.
  Stretch  Scale to the full panel dimensions.

Auto text color samples the image behind the text. White and
Black overrides are available, with a contrasting shadow for readability.
The overlay uses the time format, date visibility and seconds settings from
Clock mode. Enable the overlay and select Apply wallpaper to start it.

## Telemetry

Select Telemetry, then Start telemetry. The black dashboard shows available
CPU/GPU temperature, load, fan speed and power; memory; disk activity; network
rates; and additional cooling fans. Individual card switches update the live
display and are remembered. Fan readings already shown in CPU/GPU cards are
excluded from Cooling. Cooling fits up to four fans per rotating page.

Options > Telemetry controls the refresh interval (1-30 seconds), cooling page
duration (3-60 seconds), and whether fans reporting 0 RPM are shown. A dash
means a reading is unavailable. Sensors depend on hardware and library support.

Telemetry uses NeutronTelemetryHelper.exe with LibreHardwareMonitor 0.9.6.
Low-level CPU and motherboard sensors require the independently installed
PawnIO driver. If missing, Download PawnIO opens https://pawnio.eu/.
Install from the official site, approve its administrator prompt, and restart
Windows only if requested. Then return to Magic and start telemetry.

WinUSB transfers images to the display; PawnIO enables hardware sensor access.
Wallpaper, Clock (without optional sensors), Generative and Weather do not need PawnIO or the sensor helper.
PawnIO is not bundled. It remains installed when Magic's folder is removed.
Use the official PawnIO installer or removal instructions to uninstall it.
Magic does not use WinRing0 or create NeutronTelemetryHelper.sys.

Pause telemetry holds the final dashboard frame. Resume continues the sensor
session. Telemetry requests administrator permission and writes a temporary
local snapshot that is removed when it stops. The helper sends no network data.

## Clock

Select Clock, choose a design and Apply clock:
  Chronograph     Analog instrument dial, large digital time, month calendar,
                  day-progress bar, ISO week number and day-of-year.
  Mission Control Large time, second time, system uptime, memory use, day/year
                  progress and optional CPU/GPU temperatures.
  Calendar Clock  Large time and date, full month calendar with today marked,
                  ISO week number, day-of-year and month/year progress.
  Circles         Three equal-size progress rings, larger values, thicker
                  strokes and a large two-line date at the top.

Choose an accent, 12/24-hour format, date visibility and optional seconds.
Circles shows hours, minutes and seconds. With seconds off, the third ring
shows the day-of-month and its progress through the current month.
The date switch controls the top date heading; calendar content remains visible.

Mission Control's second time uses a selectable fixed UTC offset (-12 to +14).
It is a 24-hour display, labeled with the offset. Fixed offsets do not adjust
for daylight saving time. Change the offset when needed.

The CPU / GPU sensors switch applies to Mission Control only and is off by
default. When enabled, it uses the same PawnIO installation and elevated sensor
helper as Telemetry. Windows requests administrator permission. Missing sensor
readings display a dash; other clock information continues working. Enable
PawnIO through Telemetry's Download PawnIO action if it is missing. Switching
to another clock face, disabling sensors, or stopping the clock closes the helper.

Design and setting changes update the running clock. Mission Control updates
system information every three seconds. Other clock faces send a frame once
per minute with seconds hidden, or once per second with seconds visible.
The app must remain running for any clock to advance.

## Generative Animation

Select Generative, choose a design, then Start animation. All four designs
render in native C++ without an embedded browser or additional runtime:
  Flow Field        Glowing particles following evolving currents.
  Liquid Waves      Luminous, flowing bands and interference ripples.
  Star Tunnel       A perspective star flight with glowing trails.
  Orbital Geometry  Rotating elliptical rings and orbiting points of light.

Change designs during playback; the new scene starts immediately. The selected
design and other controls are remembered and restored with the last active mode.

Live controls:
  Palette      Neon, Ocean, Ember, Silver
  Speed        Slow, Normal, Fast
  Density      Light, Balanced, Rich (particles or scene complexity)
  Glow         Fine, Soft, Luminous, Bloom
  Frame limit  5, 10, 15, 20, 30 FPS
  Randomize    Reset with a fresh scene seed

Settings apply while running and are saved. Palette changes blend into the
existing trails. Speed and density changes do not restart playback.

Start with 10 FPS. The status line shows the achieved frame rate. Higher FPS,
density and glow use more CPU and USB bandwidth. Rendering and USB transfer
determine the actual frame rate; frames are not queued.

Stop animation holds the final image. Selecting another mode tab does not
stop playback; applying another mode replaces it. Exit stops the animation
and leaves its final frame visible.

## Window, Startup And Screenshots

X and Alt+F4 hide the app in the notification area. A single click on the tray
icon restores the window. Exit in the window icon menu or tray menu terminates
the app and its active worker. The normal Minimize command follows the
Minimize to the notification area preference.

Options > General includes Start with Windows, Start minimized, Restore the
last active display state, and automatic reconnection. The startup toggle
creates/removes a per-user Windows startup entry. Restoring telemetry may
request administrator permission. Other live modes need Magic to keep running.

Save screenshot writes the most recently transmitted 462 x 1920 frame as PNG
or JPEG, remembers the chosen folder, and offers to open it after saving.

## Files And Troubleshooting

NeutronScreenMagic.exe      Main application
NeutronTelemetryHelper.exe  Telemetry sensor helper
libusb-1.0.dll              USB runtime
README.txt                 This combined guide
THIRD-PARTY-NOTICES.txt     Third-party attribution and full license texts
settings.ini               Created when settings are saved

If the display cannot be opened, check the MI_00 WinUSB binding, close XYZ
Nexus, and check the USB connection. If low-level CPU/fan sensors are missing,
check PawnIO installation and restart telemetry. Hardware support varies.

Source is distributed separately; it is not needed to run the application.
Version 1.4.2 adds three native designs to the existing Flow Field renderer.

## Build from source

The Windows application is native C++20. The telemetry helper uses .NET 10 and
LibreHardwareMonitor 0.9.6. Native rendering needs neither PawnIO nor .NET.

On Linux with Bash, 7-Zip, and the .NET 10 SDK, run:

```sh
bash scripts/fetch-build-deps.sh
bash scripts/build-windows.sh
```

The first command fetches pinned native dependencies and checks their SHA-256 hashes. The second builds both executables into `out/Portable`. For an offline build, supply the extracted dependencies through `LLVM_MINGW_ROOT`, `LIBUSB_ROOT`, `LIBTOMMATH_ROOT`, and `STB_ROOT` and use an existing NuGet cache.

Edit the root `VERSION` file to change the product version. The desktop title, Windows version resources, helper assembly metadata and release filename derive from it. Settings, mode transitions, options and telemetry live in separate source files under `src/`. The helper separates process lifetime, sensor identification and Windows performance counters.

Animation checks: `g++ -std=c++17 -O2 src/tests/flow_test.cpp -o flow_test && ./flow_test`.

Clock layout checks: `g++ -std=c++17 -O2 src/tests/clock_test.cpp -o clock_test && ./clock_test`. Covers leap years, ISO week transitions, month lengths, and scene bounds across all faces and display options.

UI updates in 1.4.4: General options includes X minimizes (enabled by default). X follows the existing minimize-to-notification-area preference; disable X minimizes to exit with X. Explicit Exit always quits. Clock accents include Custom: use Color… to open the full Windows color picker, with a spectrum, brightness slider and manual Red/Green/Blue values. The custom color is remembered and updates a running clock.

UI update in 1.4.5: Options opens once, centered over the main window and constrained to its monitor work area. Clicking Options again brings the existing window forward and preserves unsaved edits.


WEATHER
Select Weather (after Generative). Type a city name, optionally followed by
its country, and click Search. Choose the correct city from the results,
then click Start weather. Search results show region/country to distinguish
cities with the same name. No location is selected or detected automatically.

The black dashboard shows the selected city's clock/date, model-based current
conditions, feels-like temperature, humidity, wind, and today's high/low.
Next 8 hours shows temperature, condition icons and precipitation probability;
the 8-day outlook includes today and seven following days. The two forecast
sections can be hidden independently, including while Weather is running.
Choose Celsius/Fahrenheit and refresh every 15, 30 or 60 minutes. The clock
uses the 12/24-hour preference from Clock mode. Wind is displayed in km/h.

Weather uses HTTPS requests to api.open-meteo.com and city searches to
geocoding-api.open-meteo.com. It sends the search text or selected coordinates;
it does not request device location access. No API key, PawnIO or elevation
is needed. Windows proxy settings are used. City, units, refresh interval,
section switches and the last active mode are remembered beside the app.
The screen refreshes its clock once a minute; forecasts refresh separately.
Switching tabs keeps the currently running display mode active. Start weather
replaces the previous display mode; Stop weather retains its final frame.

The latest successful forecast is saved in weather-cache.json beside the app.
On a connection failure, the saved forecast for the same coordinates remains
visible, marked OFFLINE / SAVED with its last successful update time. Expired
hourly/day entries are omitted rather than presented as future forecasts.
If no saved forecast exists, an unavailable message is shown. Failed refreshes
retry after one minute. The cache can be deleted while Magic is closed.

Weather data: https://open-meteo.com/ (CC BY 4.0).
Location search data: GeoNames via Open-Meteo.
The free Open-Meteo endpoint is for non-commercial use; commercial deployments
must arrange a suitable API plan/backend. Service availability and forecasts
are supplied by Open-Meteo. This build uses its free non-commercial endpoint.

LATER
Trusted publisher signing for both executables remains planned. This build is
unsigned. A trusted certificate/signing account is needed before signing.

UI update in 1.4.7: Screenshot is beside Options in the header. Tab captions and the technical footer are removed. Normal status reads Current Mode: Wallpaper / Telemetry / Clock (design) / Generative (animation) / Weather (location). The display is checked at startup and every five seconds; while disconnected, status reads Current Mode: None. Progress and error messages remain available when connected.

UI update in 1.4.8: Telemetry and Weather now use a centered weekday, day/month/year, then time header matching Clock mode. Weather keeps its selected city below the time. The desktop subtitle reads XYZ Neutron X Pro Display Control.

Version 1.4.9 restores the saved mode on ordinary launches as well as at sign-in. A second launch restores the existing window. CPU fan speed requires an explicitly CPU-labelled sensor. Other motherboard fans keep their reported names in Cooling. A helper that exits or stops publishing fresh data produces unavailable readings. Weather uses the forecast city’s time-zone rules for each hourly label.
