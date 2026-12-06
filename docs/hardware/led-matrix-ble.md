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
