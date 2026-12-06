# Flexible car LED matrix (BLE "LED_BLE_")

First hands-on pass, 2026-12-06. Read-only: nothing was written to the panel.

## Identity

- The USB cable is power only. The PC sees no new USB device and no COM port for it.
- It shows up over BLE as `LED_BLE_82BD8FE1`, address `82:08:82:BD:8F:E1`, manufacturer data id 0x5254.
- GATT (read-only listing):
  - `0xFA00`: `fa02` write / write-no-response, `fa03` notify
  - `0xAE00`: `ae01` write-no-response, `ae02` notify
- Model and seller unknown (box lost). It is the generic "programmable LED car sign, flexible, Bluetooth app" kind.

## Docs found

Nothing official. The closest is a teardown gist (gabonator, 2022) of a 16x64/16x96 sign with an AT32F421 MCU. It lists a few
frames, `01 ... 03` with no length or checksum shown: brightness `01 02 06 08 xx 03`, speed `01 00 02 06 07 xx 03`,
mirror `... 06 0c xx 03`, power `... 06 09 ...`. Its UUIDs are not stated, so it may not be the same protocol. The gist says
its panel was damaged by back-powering the data lines. It points to the Android app `com.jtkj.led1248` as the full protocol
source. The pixel upload command is not documented anywhere I found.

## Test

- `tools/ledmatrix_scan.py`: 10 s passive BLE scan (needs `pip install bleak`).
- `tools/ledmatrix_gatt.py`: connects and lists services. Writes nothing.
- No pixel or pattern test was written or run. The upload format is unknown and a wrong frame to an unknown MCU is a risk
  with no benefit, so the brief's rule (only if the protocol is known and low risk) stopped it.

## Proposal for the car deck

1. Learn the protocol from the phone app: enable Android "Bluetooth HCI snoop log", draw one pixel and one pattern in the app,
   then read the writes to `fa02`/`ae01` in Wireshark. This is passive and safe.
2. Replay the first captured frame from the PC with bleak, then a pattern.
3. Then drive it from the black deck (ESP32-S3, BLE client) as another status display, like the LED panel in `car-leds-ble`.

## Update: protocol found (same day)

The panel speaks the CoolLED1248 family protocol. Source: the LED FaceShields teardown README (git.team23.org/CrimsonClyde/led-faceshields),
which decompiled the Android app. The app is `com.jtkj.led1248`, "CoolLED1248"; no APK was needed.

- Frame: `01` + 2-byte length + cmd + data + `03`; bytes 01/02/03 inside are escaped as `02 (b+4)`.
- cmd: 05 icon, 06 mode, 07 speed, 08 brightness, 09 power (data 01 on, 00 off), 03 draw, 04 animation, 0a begin transfer.
- Draw/animation upload: header with the panel's matrix id and size, then 1 bit per colour, three blocks (R, G, B), 2 bytes per
  column (0x8000 is the top pixel), split in blocks with an XOR checksum. The README itself calls the header unclear. The matrix
  id comes in a boot message from the panel (power-cycle it with a notify subscription on `fa03` to read it).
- The README's panels use a different BLE module; our UUIDs (FA00/fa02) are assumed to carry the same serial stream. The power
  frame was written to `fa02` and the panel answered nothing on `fa03`/`ae02`, so whether it works is only visible by eye.

`tools/ledmatrix_send.py` builds on/off/brightness frames (dry run unless `--send`). Pixel upload is not implemented: matrix id and
size are unknown and the format is only partly documented.

Next: João watches the panel while `python tools/ledmatrix_send.py brightness 20 --send`, then `... brightness 255 --send`;
then power-cycle the panel while listening on `fa03` to capture the matrix id.
