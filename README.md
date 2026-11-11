# Neutron Screen Magic 0.4

Neutron Screen Magic is a small, portable Windows application that sends a static image directly to the **XYZ Neutron X Pro** internal USB display. It does not require XYZ Nexus to remain open, does not run a hardware-monitoring engine, and uses essentially 0% CPU while idle.

The display remembers its last frame, so the image remains visible after the application exits or releases the USB connection.

> [!IMPORTANT]
> This build is for the display controller identified as **USB VID `33C3`, PID `0E02`**. It has been tested with the XYZ Neutron X Pro. Do not change the driver of other devices just because their names look similar.

## Download and run

1. Download [`NeutronScreenMagic-0.4-Portable.zip`](dist/NeutronScreenMagic-0.4-Portable.zip).
2. Extract the complete ZIP to a writable folder. Keep `NeutronScreenMagic.exe` and `libusb-1.0.dll` together.
3. Fully exit XYZ Nexus so that it is not holding the display interface.
4. Run `NeutronScreenMagic.exe`.
5. Browse for an image, choose a display mode, and select **Apply to screen**.

Windows may show a Microsoft Defender SmartScreen warning because this independently built executable is not code-signed. Review the source and build it yourself if preferred. The SHA-256 of the packaged 0.4 ZIP is:

```text
b37d509a55a3dc8ed2521d2c2d938d9482b2054bebdd1adf0cc393ec5b1f23f4
```

## One-time WinUSB driver setup

Neutron Screen Magic talks to the panel through [libusb](https://libusb.info/). On Windows, the display's image-transfer interface must therefore be bound to Microsoft's built-in **WinUSB** driver.

The simplest setup tool is [Zadig](https://zadig.akeo.ie/), a signed utility from the libwdi/libusb project. Zadig does not guess the application protocol. It lists the USB interfaces Windows reports, lets you choose one, and installs a compatible driver package for that exact interface. Neutron Screen Magic then uses libusb over WinUSB.

1. Close XYZ Nexus and Neutron Screen Magic.
2. Download Zadig from its [official website](https://zadig.akeo.ie/) and run it as Administrator.
3. In Zadig, choose **Options → List All Devices**.
4. Select **`HL-VMAX-USB-Device (Interface 0)`**.
5. Verify all three fields before continuing:

   | Field | Required value |
   |---|---|
   | Vendor ID | `33C3` |
   | Product ID | `0E02` |
   | Interface | `00` |
   | Target driver | `WinUSB` |

6. Select **Install Driver** or **Replace Driver**, then wait for Zadig to finish.
7. Reopen Neutron Screen Magic and apply an image.

### Leave Interface 1 alone

The device is composite and exposes two distinct interfaces. Only the image interface should be changed:

| Interface | USB identity | Purpose | Driver |
|---|---|---|---|
| **Interface 0 / MI_00** | `33C3:0E02:00` | Image transfer | **WinUSB** |
| Interface 1 / MI_01 | `33C3:0E02:01` | USB serial / COM port | Leave as `usbser` |

Do **not** replace the driver for Interface 1 or the COM port. If the app cannot open the display, recheck Interface 0 in Zadig and make sure XYZ Nexus is fully closed.

To return to the vendor configuration later, use Device Manager to update or roll back the driver for the same Interface 0 device, or reinstall the official XYZ software/driver package. Do not remove drivers for unrelated USB devices.

## How the device and driver were identified

The working configuration was established by matching several independent pieces of evidence:

- Windows Device Manager and `pnputil /enum-devices /connected /deviceids` exposed the controller's hardware IDs, composite interfaces, and the `MI_00`/`MI_01` split.
- The installed XYZ Nexus components identified an ArtInChip USB-display implementation and libusb-based transport.
- The open-source [ArtInChip Linux SDK](https://github.com/ArtInChip/artinchip-linux) documented the matching USB display protocol and authentication flow under the MIT license.
- [libusb](https://github.com/libusb/libusb) provided portable user-mode USB access. Its Windows documentation recommends WinUSB as a supported backend.
- [Zadig/libwdi](https://github.com/pbatard/libwdi) installed the WinUSB binding for **only MI_00**. The successful driver change did not modify the serial interface.

WinUSB is only the transport layer. Neutron Screen Magic implements the controller's authentication, image preparation, JPEG encoding, packet framing, and transfer sequence itself.

## Display modes

- **Fill (crop):** preserves proportions and crops the excess edges.
- **Fit:** preserves the complete image and adds black bars when needed.
- **Center:** keeps native pixel dimensions and centers the image.
- **Stretch:** scales the image to the panel's full dimensions.

## Options and portability

- **Start with Windows** adds a per-user startup entry. Turning it off removes that entry.
- **Start minimized** hides the main window when launched at Windows startup.
- **Apply the last image automatically at startup** resends the remembered image.
- **Exit after applying** is **off by default**. When enabled, the app closes after the panel accepts the image; the panel retains the final frame.
- **Close to the notification area** applies while resident mode is enabled.
- **Reconnect automatically** retries if the display disconnects while the app is resident.

Preferences and the selected image path are stored in `settings.ini` beside the executable. There is no installer, service, telemetry, network connection, or continuous rendering loop. The optional startup toggle is the only feature that writes to the registry.

## Troubleshooting

**“Could not open VID 33C3 / PID 0E02”**

- Confirm that Zadig shows WinUSB on `HL-VMAX-USB-Device (Interface 0)` with interface value `00`.
- Fully exit XYZ Nexus, including any tray process, then reconnect the display or restart Neutron Screen Magic.
- Keep `libusb-1.0.dll` beside the EXE.
- If the display is missing from Windows entirely, reconnect its internal USB cable or power-cycle the computer.

**The image stays after the app closes**

That is expected. The controller retains the last frame. Apply another image to replace it.

**The serial/COM device stopped working**

Check whether WinUSB was accidentally installed on Interface 1. Restore the vendor/`usbser` driver on MI_01; WinUSB belongs only on MI_00.

## Building from source

The checked-in binary was built as a native 64-bit Windows application with LLVM-MinGW. The build also uses:

- [libusb](https://github.com/libusb/libusb)
- [LibTomMath](https://github.com/libtom/libtommath)
- [stb](https://github.com/nothings/stb) image, resize, and JPEG helpers
- ImageMagick's `magick` or `convert` command to create the multi-resolution Windows icon

Place the dependencies in `.deps/` as described by [`scripts/build-windows.sh`](scripts/build-windows.sh), or override their paths with environment variables, then run the script from a Bash-compatible shell:

```bash
./scripts/build-windows.sh
```

The result is written to `out/Portable/`. Third-party notices are retained in [`LICENSES`](LICENSES), and protocol-derived portions are attributed in [`NOTICE.txt`](NOTICE.txt).

## Scope

This is an independent compatibility project and is not affiliated with XYZ. It has intentionally been kept specific to the tested `33C3:0E02` controller; support for similarly named displays should not be assumed without confirming their hardware IDs and protocol.

