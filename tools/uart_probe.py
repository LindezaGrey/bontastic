#!/usr/bin/env python3
"""Sweep UART pin pairs via the firmware UART-probe char (5a1a001e).

Sends ESC/POS status queries (DLE EOT / ESC v) through each candidate pin
pair and reports which one the printer answers on. Requires firmware with
the uartProbe characteristic (5a1a001e).
"""
import asyncio, bleak

UART_PROBE = "5a1a001e-8f19-4a86-9a9e-7b4f7f9b0002"
CMDS = [("ESC v", b"\x1b\x76\x00"), ("DLE EOT 1", b"\x10\x04\x01"), ("DLE EOT 8", b"\x10\x04\x08")]

async def main():
    combos = [(1,2),(2,1),(6,7),(7,6),(16,17),(17,16),(16,15),(15,16),(17,15),(15,17),(0,15),(15,0),(0,17),(17,0),(0,1),(1,0),(3,1),(1,3)]
    dev = await bleak.BleakScanner.find_device_by_name("Bontastic Printer", timeout=10.0)
    if not dev:
        print("Bontastic Printer not found"); return
    async with bleak.BleakClient(dev) as client:
        for rx, tx in combos:
            hit = False
            for name, cmd in CMDS:
                payload = bytes([rx, tx, len(cmd)]) + cmd
                await client.write_gatt_char(UART_PROBE, payload, response=True)
                await asyncio.sleep(0.6)
                data = await client.read_gatt_char(UART_PROBE)
                if data:
                    print(f"rx={rx} tx={tx} {name} -> {data.hex()}  <== PRINTER ANSWERS")
                    hit = True
            if not hit:
                print(f"rx={rx} tx={tx}: no reply")
        print("sweep done")

if __name__ == "__main__":
    asyncio.run(main())
