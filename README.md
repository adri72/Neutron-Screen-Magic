# Neutron Screen Magic 1.4.2

Portable native Windows app for the XYZ Neutron X Pro (462 × 1920).

## Downloads

Windows packages belong in [GitHub Releases](https://github.com/adri72/Neutron-Screen-Magic/releases). The 1.4.2 sources are current here; uploading the release asset is still pending. No private chat download links are used.


Portable Windows utility for the XYZ Neutron X Pro USB display (462 x 1920).
XYZ Nexus is not required. Four modes are available: Wallpaper, Telemetry,
Clock and Generative. The display retains its last image after the app exits.

## Quick Start

1. Extract the complete ZIP to a writable folder.
2. Exit XYZ Nexus if it is installed and running.
3. Run NeutronScreenMagic.exe.
4. Select a mode and use its main action button.

To retain preferences when updating, exit the old app and copy settings.ini
from its folder into this one. Preferences are stored beside the executable.

## One-Time Display Driver Setup

The image-transfer interface must use Microsoft's WinUSB driver. If it already
works with Magic, no driver change is needed.

1. Download Zadig from https://zadig.akeo.ie/ and run it as Administrator.
2. Select Options > List All Devices.
3. Select HL-VMAX-USB-Device (Interface 0).
4. Verify VID 33C3, PID 0E02, interface 00 (MI_00), and target driver WinUSB.
5. Select Install Driver or Replace Driver, then reopen Magic.

Leave Interface 1 / MI_01 (USB serial / COM port) unchanged. Do not change
drivers for other devices. Keep libusb-1.0.dll beside NeutronScreenMagic.exe.

## Wallpaper

Choose an image, a layout, and Apply wallpaper:
  Fill     Preserve proportions and crop excess edges.
  Fit      Preserve the complete image with black bars if required.
  Center   Keep native image dimensions and center it.
  Stretch  Scale to the full panel dimensions.

Enable Show clock and date to overlay the time at the same position as the
telemetry clock. Auto text color samples the image behind the text. White and
Black overrides are available, with a contrasting shadow for readability.
The overlay uses the time format, date visibility and seconds settings from
Clock mode. Enable the overlay and select Apply wallpaper to start it.

Static wallpapers can remain on the panel after Exit. The clock overlay needs
Magic to stay running; exiting leaves the last displayed time on screen.
Exit after applying applies to static wallpapers, not live wallpaper clocks.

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
Wallpaper, Clock and Generative modes do not need PawnIO or the sensor helper.
PawnIO is not bundled. It remains installed when Magic's folder is removed.
Use the official PawnIO installer or removal instructions to uninstall it.
Magic does not use WinRing0 or create NeutronTelemetryHelper.sys.

Pause telemetry holds the final dashboard frame. Resume continues the sensor
session. Telemetry requests administrator permission and writes a temporary
local snapshot that is removed when it stops. The helper sends no network data.

## Clock

Select Clock, choose a design and Apply clock:
  Monumental digital  Large stacked hours and minutes.
  Analog instrument   Tick-mark dial and clock hands.
  Word clock          Time written in oversized words.
  Orbital             Stacked circular progress displays.

Choose an accent, 12/24-hour format, date visibility and optional seconds.
Design changes update the running clock. Without seconds, a new frame is sent
once per minute. The app must remain running for the clock to advance.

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

The Windows application is native C++20. The telemetry helper uses .NET 8 and
LibreHardwareMonitor 0.9.6. Native rendering needs neither PawnIO nor .NET.

On Linux with Bash, supply llvm-mingw (UCRT x64), libusb 1.0.27, LibTomMath
1.3.0 and stb headers (`stb_image.h`, legacy `stb_image_resize.h`,
`stb_image_write.h`). Install .NET 8 SDK to publish the telemetry helper.
Set `LLVM_MINGW_ROOT`, `LIBUSB_ROOT`, `LIBTOMMATH_ROOT` and `STB_ROOT` to their
extracted directories, or put them under `.deps` as named in
`scripts/build-windows.sh`. Run `bash scripts/build-windows.sh`.
The checked-in icon is used directly. Runtime output is `out/Portable`;
source and license folders are not copied into runtime output. Full third-party
license texts are consolidated in `THIRD-PARTY-NOTICES.txt`.

Renderer checks: `g++ -std=c++17 -O2 src/tests/flow_test.cpp -o flow_test && ./flow_test`.
They exercise all four designs, deterministic frames, animation, randomization,
live switching and density/glow bounds. The 1.4.2 Windows executable was
cross-compiled; display transfer and Windows UI still require hardware testing.
The telemetry helper binary is unchanged from the preceding build.
