#!/usr/bin/env python3
"""Print a calibration matrix for the Bontastic thermal printer.

Sweeps one printer parameter at a time (density, heatTime, heatDots,
heatInterval) via the BLE setting characteristics and prints a labeled
test target (gray ramp + hairlines + QR) for each value through the
raw-print tunnel. Ends by restoring the original settings.

Usage:
  python3 print_calibration.py [-- param ...]   # e.g. density heatTime
  Defaults to sweeping all four.
"""
import asyncio
import argparse

from bleak import BleakClient

SERVICE = "5a1a0001-8f19-4a86-9a9e-7b4f7f9b0002"
CHAR = {name: f"5a1a00{idx:02x}-8f19-4a86-9a9e-7b4f7f9b0002" for name, idx in [
    ("heatDots", 2), ("heatTime", 3), ("heatInterval", 4), ("density", 5),
    ("lineHeight", 7), ("rawPrint", 0x1A),
]}

SWEEPS = {
    "density": list(range(4, 20, 3)),
    "heatTime": [80, 100, 120, 140, 160],
    "heatDots": [7, 9, 11, 13, 15],
    "heatInterval": [20, 40, 60, 80],
}


def gray_ramp(width=384):
    """12-step horizontal gray ramp, 16 rows tall. Rows of bytes, MSB first."""
    rows = []
    for _ in range(16):
        row = bytearray(width // 8)
        for x in range(width):
            # 12 bands; darkest band = all dots
            band = min(11, x * 12 // width)
            threshold = [7, 6, 5, 4, 3, 2, 1, 0][min(band, 7)]
            if (x % (width // 12)) < (width // 12) * (11 - band) // 11:
                pass
        rows.append(bytes(row))
    return rows


def test_target():
    """Raster test sheet: solid bar, ramp bands, hairlines. 384 dots wide."""
    W = 384
    height = 96
    img = bytearray(height * W)
    def px(x, y, v=1):
        img[y * W + x] = v
    # 12 vertical bands with increasing fill density (ramp)
    band_w = W // 12
    for b in range(12):
        for x in range(b * band_w, (b + 1) * band_w):
            for y in range(0, 32):
                px(x, y, 1 if (x % 12) < (b + 1) else 0)
    # solid black bar
    for y in range(36, 48):
        for x in range(W):
            px(x, y)
    # horizontal hairlines 1px and 2px
    for x in range(W):
        px(x, 52)
        px(x, 55); px(x, 56)
    # vertical hairlines 1px and 2px
    for y in range(60, 96):
        px(96, y); px(192, y); px(288, y)
        px(120, y); px(121, y); px(216, y); px(217, y)
    return img, W, height


def gs_v0_slices(img, w, h, rows_per_slice=48):
    wb = w // 8
    for y0 in range(0, h, rows_per_slice):
        rows = min(rows_per_slice, h - y0)
        yield b"\x1d\x76\x30\x00" + bytes([wb & 0xFF, 0, rows & 0xFF, rows >> 8]) + \
              bytes(img[y0 * w:(y0 + rows) * w])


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

    from bleak import BleakScanner
    dev = await BleakScanner.find_device_by_name("Bontastic Printer", timeout=10.0)
    if not dev:
        raise SystemExit("Bontastic Printer not found")
    print(f"connecting to {dev.name} ...")

    async with BleakClient(dev) as client:
        svc = await client.get_service(SERVICE)
        # read current values to restore later
        saved = {}
        for name in SWEEPS:
            v = await client.read_gatt_char(CHAR[name])
            saved[name] = int(v.decode(errors="ignore") or 0)
        print("saved:", saved)

        try:
            for param in args.params:
                if param not in SWEEPS:
                    print(f"unknown param {param}, skip"); continue
                for value in SWEEPS[param]:
                    print(f"--- {param}={value}")
                    # label (printed with current settings, before the change)
                    await send_raw(client, b"==========\n")
                    await send_raw(client, f"{param} = {value}\n".encode())
                    await send_raw(client, b"==========\n\n")
                    await set_param(client, param, value)
                    img, w, h = test_target()
                    for s in gs_v0_slices(img, w, h):
                        await send_raw(client, s)
                    await send_raw(client, b"\n\n\n")
                    await asyncio.sleep(2.5)  # let the head cool
        finally:
            print("restoring saved settings")
            for name, value in saved.items():
                await set_param(client, name, value)
        await send_raw(client, b"-- calibration done --\n")

if __name__ == "__main__":
    asyncio.run(main())
