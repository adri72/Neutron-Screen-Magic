# Neutron Screen Magic 1.3

Neutron Screen Magic is a portable Windows application for the **XYZ Neutron X Pro** internal USB display. It communicates directly with the panel, without requiring XYZ Nexus to remain open, and offers two operating modes:

- **Wallpaper:** sends a static image to the 462 × 1920 panel. The display retains the final frame and the app can exit with essentially zero ongoing CPU or memory use.
- **Telemetry dashboard:** renders a black live dashboard with available CPU, GPU, memory, storage, network, power, and fan sensors.

> [!IMPORTANT]
> This build is for the controller identified as USB VID `33C3`, PID `0E02`. It has been tested with the XYZ Neutron X Pro. Do not change the driver of another device merely because its name looks similar.

## Download and quick start

1. Download the portable ZIP from [GitHub Releases](https://github.com/adri72/Neutron-Screen-Magic/releases) when available. Version 1.3 has been committed; its release asset is pending publication.
2. Extract the **complete** ZIP to a writable folder.
3. Fully exit XYZ Nexus, including its notification-area process.
4. Run `NeutronScreenMagic.exe`.
5. Select **Wallpaper** or **Telemetry dashboard**.

Keep the executable, helper, and `libusb-1.0.dll` together. Preferences are written to `settings.ini` beside the app.

Windows may show a SmartScreen warning because Neutron Screen Magic is independently built and is not code-signed. The SHA-256 of the tested 1.3 ZIP is:

```text
604efb344fe9a033219c611a87bce39f03c72810b3534cee2493ef73bdc16c45
```

## Telemetry and PawnIO

Telemetry mode uses the bundled `NeutronTelemetryHelper.exe` and [LibreHardwareMonitor 0.9.6](https://github.com/LibreHardwareMonitor/LibreHardwareMonitor) to discover the sensors exposed by the computer. Some measurements—especially CPU temperature, CPU package power, and motherboard fan headers—require safe low-level hardware access. For those measurements, LibreHardwareMonitor 0.9.6 uses **PawnIO**.

### What PawnIO does

PawnIO is a digitally signed Windows hardware-access driver. It provides a controlled bridge between the user-mode sensor library and hardware interfaces that ordinary applications cannot read directly. Neutron Screen Magic does not use PawnIO to control fans, change voltages, alter firmware settings, or send data over the network; it uses it only to read sensor values made available through LibreHardwareMonitor.

PawnIO and WinUSB serve different purposes:

| Component | Purpose |
|---|---|
| **WinUSB** on interface MI_00 | Sends completed images from Neutron Screen Magic to the USB display |
| **PawnIO** | Allows LibreHardwareMonitor to read low-level PC sensor telemetry |

Wallpaper mode requires WinUSB but **does not require PawnIO or administrator permission**.

### Installing PawnIO

Neutron Screen Magic checks whether PawnIO is installed. If it is missing, the telemetry action is labeled **Download PawnIO** and opens the official [PawnIO download page](https://pawnio.eu/):

1. Select **Download PawnIO**.
2. Download and run the installer from the official website.
3. Approve the Windows administrator/UAC prompt.
4. Restart Windows only if the installer requests it.
5. Return to Neutron Screen Magic and start the telemetry dashboard.

PawnIO is not bundled with Neutron Screen Magic and is not stored in this repository. It is installed independently as the Windows service `PawnIO`, so deleting the portable app folder does not remove it.

### Removing PawnIO

Use PawnIO's official installer or removal instructions. Removing PawnIO disables the low-level CPU temperature, CPU package power, and motherboard fan readings until it is installed again; GPU and operating-system counters may still remain available.

Version 1.3 does **not** install or extract WinRing0 and does not create `NeutronTelemetryHelper.sys`. Earlier experimental telemetry builds used the older driver path and should be replaced.

### What telemetry mode shows

- CPU and GPU temperatures and load, when exposed
- CPU and GPU fan speeds and package power in their corresponding cards
- Memory use and disk activity
- Network download and upload rates
- Additional detected cooling fans, up to four per rotating page

The Cooling section automatically excludes the fan readings already used by the CPU and GPU cards. Each cooling row shows the fan label, hardware name, and aligned speed with its RPM unit. CPU/GPU fan and power values use the same font size as temperature and load. Memory and Network cards have compact heights, leaving space for four cooling fans with all cards enabled. Options control whether 0-RPM fans are shown, the 1–30 second dashboard refresh interval, and the fan-page duration. A dash means the required sensor is not exposed or not currently available; it is different from a measured value of zero.

The Telemetry page has persistent switches for CPU, GPU, Memory, Network, and Cooling. All are enabled by default. Turning a switch off removes that card and reflows the remaining dashboard immediately while telemetry is active.

The dashboard title, clock, and full localized date are centered. The clock and date use larger white type for improved readability on the narrow panel.

The helper makes no network connections. It writes a temporary local sensor snapshot beside the application while telemetry is running and removes it when telemetry stops.

## Wallpaper mode

Choose an image and one of four layout modes:

- **Fill:** preserves proportions and crops excess edges.
- **Fit:** preserves the complete image and adds black bars if needed.
- **Center:** keeps native pixel dimensions and centers the image.
- **Stretch:** scales the image to the complete panel dimensions.

The screen retains its last frame after the app exits. This is normal and lets a static wallpaper remain visible with no resident process.

## One-time WinUSB setup

Neutron Screen Magic sends frames through [libusb](https://libusb.info/). The display's image-transfer interface must therefore use Microsoft's built-in **WinUSB** driver.

The simplest setup tool is [Zadig](https://zadig.akeo.ie/), a signed utility from the libwdi/libusb project. Zadig lists the USB interfaces reported by Windows and installs a compatible driver package for the exact interface selected.

1. Close XYZ Nexus and Neutron Screen Magic.
2. Download Zadig from its official website and run it as Administrator.
3. Select **Options → List All Devices**.
4. Select **`HL-VMAX-USB-Device (Interface 0)`**.
5. Verify the following values before proceeding:

   | Field | Required value |
   |---|---|
   | Vendor ID | `33C3` |
   | Product ID | `0E02` |
   | Interface | `00` |
   | Target driver | `WinUSB` |

6. Select **Install Driver** or **Replace Driver** and wait for completion.
7. Reopen Neutron Screen Magic.

### Leave Interface 1 unchanged

The device is composite and exposes two separate interfaces:

| Interface | USB identity | Purpose | Required driver |
|---|---|---|---|
| **Interface 0 / MI_00** | `33C3:0E02:00` | Image transfer | **WinUSB** |
| Interface 1 / MI_01 | `33C3:0E02:01` | USB serial / COM port | Leave as `usbser` |

Do not replace the driver for Interface 1. If the serial/COM device stops working, restore the vendor/`usbser` driver on MI_01.

## How the display interface was identified

The working configuration was established by matching several independent pieces of evidence:

- Windows Device Manager and `pnputil /enum-devices /connected /deviceids` exposed the hardware IDs, composite interfaces, and MI_00/MI_01 split.
- Installed XYZ Nexus components identified an ArtInChip USB-display implementation and libusb-based transport.
- The open-source [ArtInChip Linux SDK](https://github.com/ArtInChip/artinchip-linux) documented the matching display protocol and authentication flow.
- [libusb](https://github.com/libusb/libusb) supplied portable user-mode USB access, with WinUSB as its Windows backend.
- [Zadig/libwdi](https://github.com/pbatard/libwdi) installed WinUSB for MI_00 only.

WinUSB is only the transport layer. Neutron Screen Magic implements the controller authentication, image preparation, JPEG encoding, packet framing, and transfer sequence.

## Options, state restoration, and screenshots

Options are grouped into **General**, **Wallpaper**, and **Telemetry** tabs. They include Windows startup, start minimized, last-mode restoration, exit after applying a wallpaper, minimize to the notification area, automatic display reconnection, 0-RPM fan visibility, dashboard refresh rate, and cooling-page duration.

The app remembers whether Wallpaper or Telemetry was last active and can restore that state at startup. Restoring telemetry can trigger the administrator permission prompt required by its sensor helper.

**Save screenshot** writes the exact 462 × 1920 dashboard or wallpaper frame currently sent to the panel. PNG and JPEG are supported. **Pause telemetry** leaves the current frame visible while suspending dashboard updates.

The title-bar X and Alt+F4 minimize the app to the notification area. A single click on its icon restores the window. Select **Exit** from the window icon menu or notification-area icon menu to fully terminate the main application and sensor helper.

## Troubleshooting

**“Could not open VID 33C3 / PID 0E02”**

- Confirm that Zadig shows WinUSB on Interface 0 with interface value `00`.
- Fully exit XYZ Nexus, reconnect the display, and reopen Neutron Screen Magic.
- Keep `libusb-1.0.dll` beside the executable.

**CPU temperature, CPU power, or motherboard fans are missing**

- Confirm PawnIO is installed, then restart telemetry.
- Restart Windows if the PawnIO installer requested it.
- A particular sensor can only be shown if the motherboard, controller, and LibreHardwareMonitor expose it.
- Do not add Defender exclusions. Version 1.3 uses the current signed PawnIO path instead of WinRing0.

**The image remains after the app exits**

This is expected. The display controller retains its final frame. Apply another wallpaper or start telemetry to replace it.

## Building from source

The main app is a native 64-bit Windows application built with LLVM-MinGW. The sensor helper is a self-contained .NET application using LibreHardwareMonitor 0.9.6.

Main dependencies include:

- [libusb](https://github.com/libusb/libusb)
- [LibTomMath](https://github.com/libtom/libtommath)
- [stb](https://github.com/nothings/stb)
- [LibreHardwareMonitor](https://github.com/LibreHardwareMonitor/LibreHardwareMonitor)
- [PawnIO](https://pawnio.eu/)

Place the native dependencies under `.deps/` or override their paths with the environment variables accepted by [`scripts/build-windows.sh`](scripts/build-windows.sh), then run:

```bash
./scripts/build-windows.sh
```

The helper project is in [`telemetry-helper`](telemetry-helper). Third-party notices and licenses are retained under [`LICENSES`](LICENSES) and in [`NOTICE.txt`](NOTICE.txt).

## Scope

This is an independent compatibility project and is not affiliated with XYZ. Support is intentionally limited to the tested `33C3:0E02` controller unless another device's hardware IDs and protocol are independently confirmed.
