NEUTRON SCREEN MAGIC 1.0 — PORTABLE
====================================

Neutron Screen Magic controls the XYZ Neutron X Pro internal USB screen without
XYZ Nexus. It now provides two operating modes:

  Wallpaper            Send a static image with essentially zero idle CPU use.
  Telemetry dashboard  Show live system sensors on a black dashboard.

QUICK START
-----------
1. Extract the complete Portable folder.
2. Fully exit XYZ Nexus.
3. Run NeutronScreenMagic.exe.
4. Choose Wallpaper or Telemetry dashboard.

The display retains its final frame after the application exits.

TELEMETRY MODE
--------------
Telemetry uses the bundled NeutronTelemetryHelper.exe, LibreHardwareMonitor
0.9.6, and the digitally signed PawnIO driver to read available CPU, GPU, fan,
memory, storage, power, and network sensors. PawnIO is not bundled. If it is not
installed, the telemetry action becomes Download PawnIO and opens the official
https://pawnio.eu/ download page. Install it once, then return to the app.
Wallpaper mode does not require PawnIO or administrator permission.

The dashboard has a black background. CPU and GPU fan speeds appear in their
respective cards. The Cooling section automatically lists the remaining fan
sensors three per page as sensor name and current RPM. Additional pages rotate
without changing the rest of the dashboard. Fans at
0 RPM can be included or hidden in Telemetry options. A dash means that the
corresponding sensor is not exposed by the installed hardware.
The helper makes no network connections and writes only a temporary sensor file,
which is removed when telemetry stops. Version 1.0 does not use or extract
the obsolete WinRing0 driver detected by Microsoft Defender.

PAWNIO DRIVER
-------------
PawnIO is installed as the Windows service named PawnIO and is shared by software
that supports this modern hardware-access driver. It remains installed when the
portable folder is removed. Download, update, or remove PawnIO using the official
installer from https://pawnio.eu/. Removing PawnIO disables the low-level CPU
temperature, package power, and motherboard fan readings until it is installed
again. Neutron Screen Magic does not redistribute PawnIO.

WINDOW AND EXIT BEHAVIOR
------------------------
The title-bar X and Alt+F4 minimize the app to the notification area. Click the
notification icon once to restore the window. Choose Exit from that icon's menu
to fully terminate the application and telemetry helper.

The "Minimize to the notification area" option applies only when minimizing the
window. It does not prevent Exit from closing the application.

DISPLAY MODES
-------------
Fill     Scale proportionally and crop excess edges.
Fit      Show the complete image with black bars if required.
Center   Keep native pixel dimensions and center the image.
Stretch  Force the image to the panel's complete dimensions.

OPTIONS
-------
Options are organized into General, Wallpaper, and Telemetry tabs.

Dashboard cards
    The Telemetry page provides switches for CPU, GPU, Memory, Power, Network,
    and Cooling. All cards are shown by default. Changes are remembered and,
    while telemetry is running, the display reflows immediately.

Start with Windows
    Adds or removes a per-user startup entry only when toggled.

Start minimized
    Hides the main window during Windows startup when resident mode is used.

Restore the last active display state at startup
    Restores the last displayed wallpaper or restarts telemetry when launched
    with Windows. Telemetry restoration may show the sensor permission prompt.

Exit after applying
    Applies to Wallpaper mode. Off by default. The panel retains the image.

Minimize to the notification area
    Hides the app in the notification area when the window is minimized.

Reconnect automatically
    Reconnects the display when applicable.

Show cooling fans reporting 0 RPM
    Includes inactive or unconnected fan headers in the Cooling pages.

Dashboard refresh interval
    Controls how often telemetry values and the panel frame are refreshed,
    from 1 to 30 seconds.

Cooling page duration
    Controls how long each pair of additional fan readings remains visible.

SCREENSHOTS AND PAUSE
---------------------
Save screenshot saves the exact 462 x 1920 frame currently being sent to the
panel. PNG is the default; JPEG is also available. The app remembers the last
folder and offers to open it after saving. The same command is available from
the notification-area menu.

Pause telemetry stops dashboard updates while leaving the final frame on the
display. Resume telemetry continues using the existing sensor session.

PORTABILITY
-----------
Preferences are stored in settings.ini beside the EXE. No installer or service
is used. The optional Start with Windows setting is the only feature that writes
to the registry, and disabling it removes that entry.

USB REQUIREMENT
---------------
Interface MI_00 of USB VID 33C3 / PID 0E02 must use WinUSB. Interface MI_01
(USB Serial / COM3) must remain unchanged.

FILES
-----
NeutronScreenMagic.exe      Main native 64-bit Windows application
NeutronTelemetryHelper.exe  Portable LibreHardwareMonitor sensor helper
libusb-1.0.dll              Official libusb Windows runtime
settings.ini                Created beside the EXE after saving preferences
LICENSES\                   Third-party notices and license texts
Source\                     Corresponding application and helper source

