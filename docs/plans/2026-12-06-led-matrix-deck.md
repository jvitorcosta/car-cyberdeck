# Plan: the flexible LED matrix on a car deck

Status: plan, nothing built on a deck yet. Written 2026-12-06 after the PC-side tests (PRs #142-#144,
`docs/hardware/led-matrix-ble.md`, `tools/ledmatrix_*.py`). Owner: João.

## Goal

A deck drives the 64x20 matrix in the car: first the Spotify now-playing panel the PC already draws (cover, scrolling
"title - artist", progress bar, the song's music-mode colour), then gauges (RPM, fuel, a warning) and patterns João designs.

## What is settled (from the PC tests, all seen by João on the panel)

- BLE name `LED_BLE_82BD8FE1`, iPIXEL protocol, write `fa02`, notify `fa03`, 64x20. USB is power only. Never touch `0xAE00`
  (the Bluetooth chip's update service).
- Colour needs an image: a PNG upload (cmd `0x0002`) gives correct colours; per-pixel commands do not. A frame is
  `[len(2)] 02 00 00 [size(4)] [crc32(4)] 00 slot [png]` written in 244-byte chunks, ack `05 00 02 00 03`.
- A 64x20 frame is small: a flat-colour PNG is a few hundred bytes. An uncompressed PNG (stored deflate blocks) is
  64*20*3 + ~20 B of rows = 3.9 KB, 16 BLE writes: fine at 2 frames/s and it needs no compressor, only CRC32 and Adler32.
- The deck's own music mode (`util/black/songmood`) already decides the colour: nothing to port on the deck.

## Which board drives it

| Option | For | Against |
|---|---|---|
| A. Pokédeck (JC4827W543, S3, 8 MB PSRAM) | It is taking the music over, so it has the track, the cover and the colour; most memory; BLE is unused today | New BLE stack on a deck that holds WiFi + Spotify TLS; heap must be proven |
| B. Black deck (S3) | Has OBD data for gauges | Its one NimBLE connection is the Vgate adapter; tight internal heap; being replaced by A for music |
| C. A spare plain ESP32, like the OBD deck | Zero risk to any deck; the repo already has this pattern (ledpanel, obddeck) | One more board in the car, and it needs the frames over WiFi (HTTP) from a deck |

Recommendation: **prove it on C first (phase 1), ship on A.** C isolates the BLE and PNG work from the decks'
heap problems; once frames flow, moving the same code to the Pokédeck is a build flag and a task, and the heap check
(`yellow-heap-guard` style) happens there with real numbers. B only if gauges need it and A cannot reach OBD data.

## Phases (each ends in a PR and a "done when" João can see)

0. **Decide** the board (above) and where the matrix sits in the car and how it is powered (5 V from a USB port that stays on
   with the ignition; check the draw: no figure known yet). Done: João picks A/B/C.
1. **Bench env `ledmatrix_probe`** on a spare ESP32 (NimBLE central, one connection): scan for `LED_BLE_`, connect, write the
   known-good bars PNG as a constant, print the ack. No WiFi, no deck code. Done: the bars show on the panel from the ESP32;
   reconnect after unplugging the matrix's power works.
2. **Frame code, host-tested** (`util/ledmatrix/`, pure): stored-deflate PNG encoder (CRC32, Adler32), the iPIXEL frame
   builder and chunker, the 64x20 canvas with a 3x5 and an 11 px text path. Tests compare against bytes the PC script
   produced (golden files from `tools/ledmatrix_ipixel.py bars`). Done: `pio test -e native` green, and the ESP32 sends the encoder's
   PNG (not a constant) and the panel shows it.
3. **Now playing** from the deck's own state: cover (20x20 from the art buffer), title and artist scrolling with the
   deck's glyph handling (the PC used Tahoma; the deck needs its own font data, VT323 or a small bitmap face, with PT accents),
   progress bar with the partly lit leading pixel, colour from `songmood::choose`. Done: João watches a playlist and the
   panel follows track changes, pause and resume within 2 s, no restarts in an hour.
4. **Gauges**: RPM bar and fuel level from OBD data, a warning icon. Needs the OBD source (board B, or the OBD deck over
   HTTP). Done: values on the panel in the car; the matrix never blocks or slows the OBD link.
5. **Car test** (João): brightness at night and in sun, power-up order with the ignition, a dropped link recovering, heat.

## Rules for every phase

- Read-only toward the car: the matrix is a display. It never writes to the OBD adapter and never to `0xAE00`.
- The panel being absent must not cost anything: connect rounds 5 s apart doubling to 60 s (like `leds-link`), one task, no
  waiting in the UI path.
- Frames are sent only when the picture changed, at most 2 per second, one write in flight.
- Both S3 boards stay on native USB: flashing is manual and João names the env and port. The reviewers
  (`esp32-reviewer`, and `obd2-reviewer` for phase 4) run on every firmware diff.
- Heap budget first on A: measure free internal heap with WiFi up, Spotify TLS and NimBLE connected, before writing UI.

## Open questions for João

1. Board: A, B or C for the first build? (Recommendation: C to prove, then A.)
2. How is the matrix powered in the car, and does it stay on with the ignition off? (Decides the reconnect behaviour and
   whether the deck sends `off`.)
3. The gauge you want first: RPM bar, fuel, or a warning icon?
4. Brightness: fixed, by clock like the lights, or from the matrix's own brightness command?

## Risks

- BLE on the Pokédeck could cost heap that Spotify's TLS needs: caught in phase 0/3 by measuring, with C as the fallback.
- The panel keeps DIY/last image across a power cut: a deck that starts must send a frame (or `on`) first.
- Colours on the matrix differ from the LED strips' (white is `FFFFFF` here); the swatches may need a matrix-specific table.
- Wide scrolling needs 2 fps of PNG uploads: if the panel stutters, fall back to longer pauses between steps.
