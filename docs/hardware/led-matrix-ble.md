# Flexible car LED matrix (BLE "LED_BLE_")

First hands-on pass, 2026-12-06, from the PC. The matrix is driven over BLE, so there is no USB data link.

## Identity

- The USB cable is power only: no new USB device or COM port on the PC.
- BLE name `LED_BLE_82BD8FE1`, address `82:08:82:BD:8F:E1`. It is an **iPIXEL Color** panel.
- GATT: `0xFA00` with `fa02` (write) and `fa03` (notify), used for everything. `0xAE00` (`ae01`/`ae02`) is the JieLi chip's
  service (OTA / auth); do not write to it.
- Info reply `0b000180 85 1d13 00000100`: device type `0x85` = **64 x 20**. Confirmed by eye: a diagonal written from (0,0)
  with step x = 3*y ended 7 pixels short of the right edge, and x = 0 is the left side.
- Model and seller unknown (box lost).

## Protocol used (iPIXEL, documented in cagcoach/ha-ipixel-color's protocol doc and the projects it cites)

Frame: `[len_lo, len_hi, cmd_lo, cmd_hi, data...]`, `len` = total frame size, to `fa02`; replies on `fa03`.

| Command | Frame | Seen |
|---|---|---|
| Info (also sets the clock) | `08 00 01 80 hh mm ss 00` | reply with the type byte |
| Power off / on | `05 00 07 01 00` / `... 01` | screen went dark 4 s and back |
| Brightness 1-100 | `05 00 04 80 nn` | not checked |
| DIY mode on | `05 00 04 01 01` | needed before pixels |
| Pixel | `0a 00 05 01 c1 c2 c3 ff x y` | white pixels and lines OK |

Not used: image/GIF upload (`0x0002`/`0x0003`, with a CRC32 header), program mode, anything on `0xAE00`.

## What did not work (so nobody repeats it)

- CoolLED1248 frames (`01 ... 03`) from a teardown gist: the panel ignored them. The first notes (PR #140, #141) said this
  family; they were wrong. `tools/ledmatrix_send.py` is removed.
- Those frames were also written once to `ae01` (JieLi service). No effect was seen.

## Colours: use PNG upload

Per-pixel colour does not work: bytes `ff 00 00`, `00 ff 00`, `00 00 ff` in an 8x8 block showed blue, pink and cyan, and a
black block showed blue again. White pixels are fine. **A PNG upload gives the right colours**: a 64x20 image with red, green,
blue and white bars showed exactly those colours (confirmed by eye). Frame, as in pypixelcolor's `send_image`:
`[len(2) = 2 + body] [02 00] [00] [png size(4 LE)] [crc32 of png(4 LE)] [00] [slot] [png bytes]`, written to `fa02` in 244-byte
chunks; the panel answers `05 00 02 00 03` on `fa03`. slot 0 = show without saving to a memory slot. A 64x20 PNG is a few
hundred bytes. Windows over 12 KB would need a per-window ACK; not needed here.

## Tools

- `tools/ledmatrix_scan.py`: 10 s BLE scan (needs `pip install bleak`). `tools/ledmatrix_gatt.py`: lists services, writes nothing.
- `tools/ledmatrix_ipixel.py info|on|off|brightness N|pixel|pattern|bars [--send]`: dry run unless `--send`. `pattern` is a white
  border and diagonal (pixel commands); `bars` uploads the colour test PNG (needs Pillow).
- To leave DIY mode: `off`, then `on`, or cut the panel's power.

## Proposal for the car deck

1. Use the black deck (ESP32-S3) as a BLE client of `fa02`. It renders a 64x20 RGB frame (a bar for RPM or fuel, a pulse, a
   warning icon), encodes it as PNG (a flat-colour image is a few hundred bytes) and uploads it with the frame above, a few
   times per second at most. Needs a PNG encoder on the deck; if that is too heavy, send only pre-made PNGs from flash.
2. Reuse the car-leds BLE code path from the yellow deck (ELK/MELK) as the pattern for connect and reconnect.
3. Gauges can use green, amber and red from the first version.
