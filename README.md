<p align="center">
	<img src="Bontastic/web/assets/logo.png" alt="Bontastic" width="420" />
</p>

<h1 align="center">Bontastic</h1>

<p align="center">From mesh to paper — Meshtastic and MeshCore with Proof of Print (PoP).</p>

## Why

Meshtastic has major problems: It is only digital, it is not blockchain compatible and if you want to check for new messages you need a compatible device.

We tackled those problems and created a device that connects to the meshtastic network and prints every message it receives on thermal-paper to preserve it. That way, we have a save, long-term storage for those messages (do not put it in direct sunlight).

Bontastic adds the PoP (Proof of Print) to meshtastic and makes it fully blockchain compatible, each owner of a printer has a ledger of printed messages

In emergency situations it can help to provide real time feedback about what is going on in the mesh without the need for a mobile phone.

## What it is

Bontastic is a small ESP32-based “mesh-to-thermal” gateway:

- Connects to a Meshtastic or MeshCore node over Bluetooth LE
- Receives messages
- Prints them on a thermal printer for an always-on physical log

<p align="center">
	<img src="case/exploded.png" alt="Bontastic" width="720" />
</p>


## Features

- **Mesh links** use separate saved device names and PINs for Meshtastic and MeshCore. The MeshCore client uses the [companion protocol](https://github.com/meshcore-dev/MeshCore/blob/main/docs/companion_protocol.md) and remembers the last 32 message fingerprints across radio reconnects.
- **Compact receipts** show the sender, time and channel or direct-message label on one line.
- **Web Bluetooth controls** configure heat, density, text, mounting direction, GPIO pins and timed QR printouts.
- **Paper monitoring** pauses timed QR jobs and sends “Alert no paper!” over the active link. The printer prefers the bontastic channel and falls back to channel 0.

## 3D printer simulator

Run `python3 -m http.server 8246 --bind 127.0.0.1 --directory Bontastic/web` from the project root.
Open [Bontastic](http://127.0.0.1:8246/). The page includes the model, fonts and JavaScript libraries.

- Drag to rotate the printer. Use **Explode** to inspect the parts. Use the play button to repeat the assembly.
- Select the paper for a test print, the housing for settings or the ATOM for mesh configuration.
- Select **Status** to see printer, paper, mesh and Bluetooth data. In simulator mode, you can change the paper and mesh states.
- Each print and feed extends the same strip. **Feed → Cut paper** removes the virtual strip. Open **Feed** again to save the last cut as a PNG. Cut the physical paper by hand.

Use **Connect printer** in Chrome or Edge on localhost or HTTPS for a physical device.
The page reads the device settings on connection. Changes in live mode go directly to the printer.
Controls depend on the firmware. After upgrading, reload the page and reconnect the printer. Older Meshtastic-only firmware still supports its original settings.

### Mesh and printer controls

- **Settings → Mesh** lets you scan for nearby radios, enter the device name and pairing PIN, and switch protocols without rebooting. Enter MeshCore credentials before selecting the protocol. A blank MeshCore name selects the first Nordic UART advertisement, which may belong to another device. Use a specific name in busy locations.
- **Reconnect mesh** scans up to three times for five seconds each without dropping the browser link. Check **Status → Activity** for scan counts and pairing errors. Lost links retry automatically after 15, 30 and then 60 seconds. **Disconnect mesh** pauses retries. **No mesh link** also disables the link on subsequent boots.
- **Timed QR** uses a saved interval in minutes and up to 199 bytes of content. Set the interval to zero to disable it. The first timed sheet is due after one interval.
- **Settings → Pins** controls the 180° mount rotation and tests the configured UART pins. Mount rotation defaults to on. The existing upside-down text option also enables rotation.
- **Settings → Heat → Calibration sweep** prints labeled density or heating samples and restores the original value after completion or cancellation. Keep Bluetooth connected until restoration finishes. If the link drops, check the last setting before printing again.
- While connected, the 3D roll also shows incoming Meshtastic and MeshCore messages, timed QR prints and printed settings. **Status → Activity** shows “Live paper connected” when the firmware supports it. The roll only receives new prints during the connection. Pairing PINs are masked on the virtual paper.
- **Feed → Print virtual receipt** sends a snapshot of the current strip as raster data and adds the printed copy to the roll.
- **Status** lets you flush the printer buffer or reboot the ESP32. Confirm the reboot and select **Connect printer** again when the device restarts.

The Bluetooth service is open. Connected clients can subscribe to printed messages including direct messages, read settings, print raw data, probe UART pins and reboot the device. Pairing PIN changes print on paper and appear in BLE logs. The web log masks the values.

### Bluetooth tools

Install `bleak` in a Python environment and disconnect the browser before running the standalone tools. Review the pin pairs in the probe script against your board wiring first.

- `python3 tools/raw_test.py` prints a small ESC/POS test.
- `python3 tools/uart_probe.py` tests candidate RX/TX pairs and reports printer replies.
- `python3 tools/print_calibration.py density` runs one sweep. Omit the parameter to test all four settings.

The mesh clients, print layouts, tools and 40C3 artwork incorporate Peter’s [PR #5](https://github.com/LindezaGrey/bontastic/pull/5) and [PR #6](https://github.com/LindezaGrey/bontastic/pull/6).
See [web credits and licenses](Bontastic/web/vendor/NOTICE.txt).

## What’s in this repo

- **Firmware** (Arduino/ESP32): main sketch and printer/BLE code
- **Thermal driver**: a lightweight ESC/POS-style driver used by the firmware
- **Web UI**: Three.js printer simulator and Web Bluetooth controls

## Project layout

- Firmware entry point: [Bontastic/Bontastic.ino](Bontastic/Bontastic.ino)
- Mesh clients: [Bontastic/src/mesh/](Bontastic/src/mesh/)
- Printer code: [Bontastic/src/printer/](Bontastic/src/printer/)
- Web UI: [Bontastic/web/index.html](Bontastic/web/index.html)

## Dependencies

- ESP32 Arduino core (Arduino IDE / CLI)
- NimBLE-Arduino: https://github.com/h2zero/NimBLE-Arduino

## Build & flash (high level)

1. Install the ESP32 board support for Arduino.
2. Install NimBLE-Arduino.
3. Open [Bontastic/Bontastic.ino](Bontastic/Bontastic.ino) and select your ESP32 board and port. The printer uses UART2 at 9600 baud. The default RX/TX pins are 1/2 on the AtomS3 and 16/17 on the generic ESP32. Saved pin settings take precedence.
4. Upload the sketch.

## License

See [LICENSE](LICENSE).
