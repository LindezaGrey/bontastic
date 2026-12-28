<p align="center">
	<img src="Bontastic/web/assets/logo.png" alt="Bontastic" width="420" />
</p>

<h1 align="center">Bontastic</h1>

<p align="center">From mesh to paper — Meshtastic with Proof of Print (PoP).</p>

## Why

Meshtastic has major problems: It is only digital, it is not blockchain compatible and if you want to check for new messages you need a compatible device.

We tackled those problems and created a device that connects to the meshtastic network and prints every message it receives on thermal-paper to preserve it. That way, we have a save, long-term storage for those messages (do not put it in direct sunlight).

Bontastic adds the PoP (Proof of Print) to meshtastic and makes it fully blockchain compatible, each owner of a printer has a ledger of printed messages

In emergency situations it can help to provide real time feedback about what is going on in the mesh without the need for a mobile phone.

## What it is

Bontastic is a small ESP32-based “mesh-to-thermal” gateway:

- Connects to the Meshtastic network
- Receives messages
- Prints them on a thermal printer for an always-on physical log

<p align="center">
	<img src="case/exploded.png" alt="Bontastic" width="720" />
</p>


## Features

- **Meshtastic Integration**: Connects to a Meshtastic node via BLE to receive and print messages.
- **Thermal Printing**: Prints received text messages.
- **Web Configuration**: Configure printer settings (heat, density, font, etc.) via a Web Bluetooth interface.
- **Error Reporting**: Monitors the printer's paper status. If the printer runs out of paper, it broadcasts an "Alert no paper!" notification to the Meshtastic mesh (specifically on the "bontastic" channel if available).

## 3D printer simulator

Run `python3 -m http.server 8246 --bind 127.0.0.1 --directory Bontastic/web` from the project root.
Open [Bontastic](http://127.0.0.1:8246/). The page includes the model, fonts and JavaScript libraries.

- Drag to rotate the printer. Use **Explode** to inspect the parts. Use the play button to repeat the assembly.
- Select the paper for a test print, the housing for settings or the ATOM for mesh configuration.
- Select **Status** to see printer, paper, mesh and Bluetooth data. In simulator mode, you can change the paper and mesh states.
- Each print and feed extends the same strip. **Feed → Cut paper** removes the virtual strip. Open **Feed** again to save the last cut as a PNG. Cut the physical paper by hand.

Use **Connect printer** in Chrome or Edge on localhost or HTTPS for a physical device.
The page reads the device settings on connection. Changes in live mode go directly to the printer.
With updated firmware, **Settings → Mesh → Reconnect mesh** retries Meshtastic using the saved device name and PIN while keeping the browser connected.
The printer scans up to three times for five seconds each. **Status → Activity** shows the scan results. If you see **Target not found**, check the Bluetooth name and make sure the radio is advertising.
Use **Status → Reboot ESP32** to restart the controller. After confirming, wait for it to restart and select **Connect printer** again.
Both commands use the existing open Bluetooth service. Any connected client can send them.
The firmware prints and logs pairing PIN changes. The web log hides these values.
The virtual strip shows jobs from this page. The firmware reports the size of incoming mesh messages without their full text.

The receipt layouts use [Peter’s simulator](https://github.com/peter-neu/bontastic/tree/a8c329bf839000d1d98e70b4efa177e23f6c915e/simulator).
See [web credits and licenses](Bontastic/web/vendor/NOTICE.txt).

## What’s in this repo

- **Firmware** (Arduino/ESP32): main sketch and printer/BLE code
- **Thermal driver**: a lightweight ESC/POS-style driver used by the firmware
- **Web UI**: Three.js printer simulator and Web Bluetooth controls

## Project layout

- Firmware entry point: [Bontastic/Bontastic.ino](Bontastic/Bontastic.ino)
- Printer code: [Bontastic/src/printer/](Bontastic/src/printer/)
- Web UI: [Bontastic/web/index.html](Bontastic/web/index.html)

## Dependencies

- ESP32 Arduino core (Arduino IDE / CLI)
- NimBLE-Arduino: https://github.com/h2zero/NimBLE-Arduino

## Build & flash (high level)

1. Install the ESP32 board support for Arduino.
2. Install NimBLE-Arduino.
3. Open [Bontastic/Bontastic.ino](Bontastic/Bontastic.ino) and select your ESP32 board and port. On the AtomS3, disable **USB CDC On Boot** so the printer can use the hardware UART.
4. Upload the sketch.

## License

See [LICENSE](LICENSE).
