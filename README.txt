NEUTRON SCREEN MAGIC 0.8 — PORTABLE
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
memory, storage, power, and network sensors. The first telemetry launch offers
to install PawnIO once using the included official setup utility. Windows asks
for administrator permission for the installation and sensor helper. Wallpaper
mode does not require PawnIO or administrator permission.

The dashboard has a black background. CPU and GPU fan speeds appear in their
respective cards. The Cooling section automatically lists the remaining fan
sensors in pairs, using the same large typography as the other measurements.
Additional pairs rotate without changing the rest of the dashboard. Fans at
0 RPM can be included or hidden in Telemetry options. A dash means that the
corresponding sensor is not exposed by the installed hardware.
The helper makes no network connections and writes only a temporary sensor file,
which is removed when telemetry stops. Version 0.8 no longer uses or extracts
the obsolete WinRing0 driver detected by Microsoft Defender.

PAWNIO DRIVER
-------------
PawnIO is installed as the Windows service named PawnIO and is shared by software
that supports this modern hardware-access driver. It remains installed when the
portable folder is removed. To remove it, run the included PawnIO_setup.exe as
Administrator and choose its uninstall operation. Removing PawnIO disables the
low-level CPU temperature, package power, and motherboard fan readings until it
is installed again.

The included PawnIO_setup.exe is the official signed installer distributed with
LibreHardwareMonitor 0.9.6. Its SHA-256 is:

  a3a46226c5e2824f4cdd42be0eecbabfc672c86f7889710f5ab1e6ad385b47a0

WINDOW AND EXIT BEHAVIOR
------------------------
The title-bar icon menu now shows Exit instead of Close. Choosing Exit, pressing
Alt+F4, or selecting Exit from the notification-area menu fully terminates the
application and telemetry helper.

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
    Controls how often telemetry values and the panel frame are refreshed.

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
PawnIO_setup.exe             Official signed PawnIO installer/uninstaller
libusb-1.0.dll              Official libusb Windows runtime
settings.ini                Created beside the EXE after saving preferences
LICENSES\                   Third-party notices and license texts
Source\                     Corresponding application and helper source

