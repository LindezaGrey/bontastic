#!/usr/bin/env python3
"""Print a calibration matrix for the Bontastic thermal printer.

Sweeps one printer parameter at a time (density, heatTime, heatDots,
heatInterval) via the BLE setting characteristics and prints a labeled
test target (gray ramp + solid bar + hairlines) for each value through the
raw-print tunnel. Ends by restoring the original settings.

Usage:
  python3 print_calibration.py [-- param ...]
  Defaults to sweeping all four.
"""
import asyncio
import argparse

from bleak import BleakClient, BleakScanner

CHAR = {name: f"5a1a00{idx:02x}-8f19-4a86-9a9e-7b4f7f9b0002" for name, idx in [
    ("heatDots", 2), ("heatTime", 3), ("heatInterval", 4), ("density", 5),
    ("rawPrint", 0x1A),
]}

SWEEPS = {
    "density": list(range(4, 20, 3)),
    "heatTime": [80, 100, 120, 140, 160],
    "heatDots": [7, 9, 11, 13, 15],
    "heatInterval": [20, 40, 60, 80],
}

def test_target():
    """Raster test sheet: solid bar, ramp bands, hairlines. 384 dots wide."""
    W = 384
    height = 96
    img = bytearray(height * (W // 8))
    def px(x, y, v=1):
        if v:
            img[y * (W // 8) + x // 8] |= 128 >> (x % 8)

    band_w = W // 12
    for b in range(12):
        for x in range(b * band_w, (b + 1) * band_w):
            for y in range(0, 32):
                px(x, y, 1 if (x % 12) < (b + 1) else 0)

    for y in range(36, 48):
        for x in range(W):
            px(x, y)

    for x in range(W):
        px(x, 52)
        px(x, 55); px(x, 56)

    for y in range(60, 96):
        px(96, y); px(192, y); px(288, y)
        px(120, y); px(121, y); px(216, y); px(217, y)
    return img, W, height

def gs_v0_slices(img, w, h, rows_per_slice=9):
    wb = w // 8
    for y0 in range(0, h, rows_per_slice):
        rows = min(rows_per_slice, h - y0)
        yield b"\x1d\x76\x30\x00" + bytes([wb & 0xFF, 0, rows & 0xFF, rows >> 8]) + \
              bytes(img[y0 * wb:(y0 + rows) * wb])

async def send_raw(client, data, chunk=480):
    for off in range(0, len(data), chunk):
        await client.write_gatt_char(CHAR["rawPrint"], data[off:off + chunk], response=True)
        await asyncio.sleep(0.03)

async def set_param(client, name, value):
    await client.write_gatt_char(CHAR[name], str(value).encode(), response=True)
    await asyncio.sleep(0.3)

async def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("params", nargs="*", default=list(SWEEPS), help="which params to sweep")
    args = ap.parse_args()

    dev = await BleakScanner.find_device_by_name("Bontastic Printer", timeout=10.0)
    if not dev:
        raise SystemExit("Bontastic Printer not found")
    print(f"connecting to {dev.name} ...")

    async with BleakClient(dev) as client:

        saved = {}
        for name in SWEEPS:
            v = await client.read_gatt_char(CHAR[name])
            saved[name] = int(v.decode())
        print("saved:", saved)

        for param in args.params:
            if param not in SWEEPS:
                raise SystemExit(f"Unknown parameter {param}")
            try:
                for value in SWEEPS[param]:
                    print(f"--- {param}={value}")

                    await send_raw(client, b"==========\n")
                    await send_raw(client, f"{param} = {value}\n".encode())
                    await send_raw(client, b"==========\n\n")
                    await set_param(client, param, value)
                    img, w, h = test_target()
                    for s in gs_v0_slices(img, w, h):
                        await send_raw(client, s)
                    await send_raw(client, b"\n\n\n")
                    await asyncio.sleep(2.5)
            finally:
                await set_param(client, param, saved[param])
                print(f"restored {param} = {saved[param]}")
        await send_raw(client, b"-- calibration done --\n")

if __name__ == "__main__":
    asyncio.run(main())
