#!/usr/bin/env python3
"""Drive the flexible LED car matrix (BLE "LED_BLE_...", iPIXEL Color protocol) from the PC.

Frames are [len_lo, len_hi, cmd_lo, cmd_hi, data...] written to fa02; replies come on fa03.
Commands used: info 0x8001, power 0x0107, brightness 0x8004, DIY mode 0x0104, pixel 0x0105.
No image upload, no OTA, no AE00 service. Dry run unless --send.

  ledmatrix_ipixel.py info|on|off|brightness N|pixel|pattern  [--send] [--addr ADDR]
"""
import argparse
import asyncio
import datetime

WRITE = "0000fa02-0000-1000-8000-00805f9b34fb"
NOTIFY = "0000fa03-0000-1000-8000-00805f9b34fb"
W, H = 64, 20  # device type 0x85 in the info reply = 64x20 (per the iPIXEL protocol notes)


def cmd(code: int, *data: int) -> bytes:
    return (5 + len(data) - 1).to_bytes(2, "little") + code.to_bytes(2, "little") + bytes(data)


def pixel(x, y, r, g, b) -> bytes:
    # colours are NOT understood yet on this panel: white (255,255,255) is reliable, others are not
    # (see docs/hardware/led-matrix-ble.md). Bytes go out as given.
    return cmd(0x0105, r, g, b, 255, x, y)


def info() -> bytes:
    t = datetime.datetime.now()
    return cmd(0x8001, t.hour, t.minute, t.second, 0)


def diy(on: bool) -> bytes:
    return cmd(0x0104, 1 if on else 0)


def pattern() -> list:
    """Border and a diagonal, all white (the only colour known to render right)."""
    out = []
    for x in range(W):
        out += [pixel(x, 0, 255, 255, 255), pixel(x, H - 1, 255, 255, 255)]
    for y in range(H):
        out += [pixel(0, y, 255, 255, 255), pixel(W - 1, y, 255, 255, 255), pixel(y * 3, y, 255, 255, 255)]
    return out


def png_frames(png: bytes, slot: int = 0) -> list:
    """One PNG upload (cmd 0x0002, CRC32), in 244-byte BLE chunks. Same layout as pypixelcolor's send_image.
    Windows over 12 KB would need a per-window ACK; a 64x20 PNG is far below that."""
    import zlib
    body = bytes([0x02, 0x00, 0x00]) + len(png).to_bytes(4, "little") + (zlib.crc32(png) & 0xFFFFFFFF).to_bytes(4, "little")         + bytes([0x00, slot]) + png
    msg = (2 + len(body)).to_bytes(2, "little") + body
    return [msg[i:i + 244] for i in range(0, len(msg), 244)]


def bars_png() -> bytes:
    """Test image: red, green, blue, white bars (verified on the panel)."""
    import io
    from PIL import Image
    im = Image.new("RGB", (W, H), (0, 0, 0))
    for i, c in enumerate([(255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 255, 255)]):
        im.paste(c, (i * 16, 2, i * 16 + 15, H - 2))
    out = io.BytesIO()
    im.save(out, format="PNG")
    return out.getvalue()


def plan(action: str, n: int) -> list:
    if action == "info":
        return [info()]
    if action == "on":
        return [cmd(0x0107, 1)]
    if action == "off":
        return [cmd(0x0107, 0)]
    if action == "brightness":
        return [cmd(0x8004, max(1, min(100, n)))]
    if action == "bars":
        return png_frames(bars_png())
    if action == "pixel":
        return [diy(True), pixel(0, 0, 255, 0, 0)]
    return [diy(True)] + pattern()


async def send(addr: str, frames: list) -> None:
    from bleak import BleakClient
    got = []
    async with BleakClient(addr, timeout=15) as c:
        await c.start_notify(NOTIFY, lambda s, d: got.append(d.hex()))
        for f in frames:
            await c.write_gatt_char(WRITE, f, response=False)
            await asyncio.sleep(0.05)
        await asyncio.sleep(2)
    print("replies:", got)


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("action", choices=["info", "on", "off", "brightness", "pixel", "pattern", "bars"])
    p.add_argument("n", nargs="?", type=int, default=50)
    p.add_argument("--addr", default="82:08:82:BD:8F:E1")
    p.add_argument("--send", action="store_true")
    a = p.parse_args()
    fr = plan(a.action, a.n)
    print(len(fr), "frames, first:", fr[0].hex())
    if a.send:
        asyncio.run(send(a.addr, fr))
