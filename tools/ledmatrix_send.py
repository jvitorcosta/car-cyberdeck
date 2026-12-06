#!/usr/bin/env python3
"""Send one safe control frame to the flexible LED car matrix (BLE "LED_BLE_...").

Framing (CoolLED1248 family): 01 | 2-byte length | cmd | data | 03, where 01/02/03 inside the body
are escaped as 02 (b+4). Only on/off/brightness are sent here; pixel upload is not implemented
because it needs the panel's matrix id and size (see docs/hardware/led-matrix-ble.md).
Dry run by default. Usage: ledmatrix_send.py on|off|brightness N [--send] [--addr ADDR]
"""
import argparse
import asyncio

WRITE = "0000fa02-0000-1000-8000-00805f9b34fb"


def frame(cmd: int, data: bytes) -> bytes:
    body = bytes([cmd]) + data
    body = len(body).to_bytes(2, "big") + body
    out = bytearray([0x01])
    for b in body:
        out += bytes([0x02, b + 4]) if b in (1, 2, 3) else bytes([b])
    return bytes(out) + b"\x03"


def build(action: str, n: int) -> bytes:
    if action == "on":
        return frame(0x09, bytes([0x01]))
    if action == "off":
        return frame(0x09, bytes([0x00]))
    return frame(0x08, bytes([max(10, min(255, n))]))


async def send(addr: str, data: bytes) -> None:
    from bleak import BleakClient
    async with BleakClient(addr, timeout=15) as c:
        await c.write_gatt_char(WRITE, data, response=False)


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("action", choices=["on", "off", "brightness"])
    p.add_argument("n", nargs="?", type=int, default=128)
    p.add_argument("--addr", default="82:08:82:BD:8F:E1")
    p.add_argument("--send", action="store_true")
    a = p.parse_args()
    d = build(a.action, a.n)
    print(d.hex())
    if a.send:
        asyncio.run(send(a.addr, d))
