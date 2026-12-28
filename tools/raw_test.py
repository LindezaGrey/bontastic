#!/usr/bin/env python3
"""End-to-end test: send a small ESC/POS job via the raw-print BLE tunnel."""
import asyncio
import bleak

SERVICE = "5a1a0001-8f19-4a86-9a9e-7b4f7f9b0002"
RAW_PRINT = "5a1a001a-8f19-4a86-9a9e-7b4f7f9b0002"
LOG = "5a1a0017-8f19-4a86-9a9e-7b4f7f9b0002"

async def main():
    print("scanning...")
    dev = await bleak.BleakScanner.find_device_by_name("Bontastic Printer", timeout=10.0)
    if not dev:
        dev = await bleak.BleakScanner.find_device_by_filter(
            lambda d, ad: SERVICE in ad.service_uuids,
            timeout=10.0)
    if not dev:
        raise SystemExit("Bontastic not found")
    print("found:", dev.address, dev.name)

    logs = []
    def on_log(_, data: bytearray):
        event = data.decode("utf-8", "replace").strip("\0")
        if "PIN" not in event:
            logs.append(event)
            print("[log]", event)

    async with bleak.BleakClient(dev) as client:
        try:
            await client.start_notify(LOG, on_log)
        except Exception as e:
            print("(no log notify: %s)" % e)

        pattern = bytes([0xff] * 48 + [0] * 48 + [0x81] * 48)
        job = (b"Raw tunnel test - OK\n"
               b"\x1dv0\x00\x30\x00\x03\x00" + pattern +
               b"\n(raster pattern above)\n\x1bJ\x40")
        print(f"writing {len(job)} bytes to raw-print...")
        for off in range(0, len(job), 480):
            await client.write_gatt_char(RAW_PRINT, job[off:off+480], response=True)
            await asyncio.sleep(0.03)
        print("job sent")
        await asyncio.sleep(2)
        print("log tail:", logs[-3:] if logs else "(none)")
    print("done")

if __name__ == "__main__":
    asyncio.run(main())
