#!/usr/bin/env python3
"""End-to-end test: send a small ESC/POS job via the raw-print BLE tunnel."""
import asyncio, sys
import bleak

SERVICE = "5a1a0001-8f19-4a86-9a9e-7b4f7f9b0002"
RAW_PRINT = "5a1a001a-8f19-4a86-9a9e-7b4f7f9b0002"
LOG = "5a1a0017-8f19-4a86-9a9e-7b4f7f9b0002"

async def main():
    print("scanning...")
    dev = await bleak.BleakScanner.find_device_by_name("Bontastic Printer", timeout=10.0)
    if not dev:
        # fallback: scan for the service UUID
        dev = await bleak.BleakScanner.find_device_by_filter(
            lambda d, ad: any(str(u).lower().startswith("5a1a0001") for u in ad.service_uuids),
            timeout=10.0)
    if not dev:
        print("FAIL: Bontastic not found"); sys.exit(1)
    print("found:", dev.address, dev.name)

    logs = []
    def on_log(_, data: bytearray):
        logs.append(data.decode("utf-8", "replace").strip("\0"))
        print("[log]", data.decode("utf-8", "replace").strip("\0"))

    async with bleak.BleakClient(dev) as client:
        try:
            await client.start_notify(LOG, on_log)
        except Exception as e:
            print("(no log notify: %s)" % e)

        # keep the log streaming alive (firmware enables logging on connect)
        # -- emulate what the web UI does
        job = (b"\x1b\x40"                      # ESC @ init
               b"\x1b\x21\x00"                  # font A, normal
               b"Raw tunnel test - OK\n"
               b"\x1dV\x30\x00" b"\x30\x00" b"\x0c\x00"  # GS v 0 raster 48x12: test pattern
               b"\x00" * 24
               + bytes([0b11111111] * 24) + b"\x00" * 24
               + b"\x00" * 48 + bytes([0b10000001] * 48)
               + b"\x00" * 48 * 8
               + b"\x1b!\x00"
               b"(raster pattern above)\n"
               b"\x1bJ\x40")                    # feed ~8mm
        print(f"writing {len(job)} bytes to raw-print...")
        for off in range(0, len(job), 480):
            await client.write_gatt_char(RAW_PRINT, job[off:off+480], response=True)
            await asyncio.sleep(0.03)
        print("job sent")
        await asyncio.sleep(2)
        print("log tail:", logs[-3:] if logs else "(none)")
    print("done")

asyncio.run(main())
