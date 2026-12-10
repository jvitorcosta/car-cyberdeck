# Plan: LED matrix phase 1, prove it on a loose ESP32, then the Pokédeck

Status: plan, nothing built or flashed. Written 2026-12-10. Owner: João. Follows
`2026-12-06-led-matrix-deck.md` (phases 0-1); decision taken: **board C first (a loose ESP32), then board A (Pokédeck)**.
The matrix and the PC tools are on the Windows PC, so every step below that touches hardware is João's.

## Goal of phase 1

A loose ESP32 finds `LED_BLE_82BD8FE1`, connects as a BLE central, uploads the known-good bars PNG and shows it on the
panel, then does the same after the panel lost power. No WiFi, no deck code, no Spotify. When this works, the BLE and
frame code is proven and moving it to the Pokédeck (phase 2+) is a build flag and a task.

## Parts

| Part | Notes |
|---|---|
| The 64x20 matrix | Powered over its USB lead (5 V, USB is power only; no data, no COM port) |
| One spare ESP32 dev board | Any classic ESP32 or S3 with a USB lead to the PC. A classic `esp32dev` (like the OBD deck) is the default |
| USB power for the matrix | A PC port is fine for the bench; a charger or power bank also works |
| USB power meter (optional, ~5 min) | Reads the matrix's draw at full white, to size the car supply (phase 0 had no figure) |

No wires between the board and the matrix: the link is BLE only. The matrix and the ESP32 each get their own USB lead.

## Wiring

None beyond USB. Table for the bench:

| Device | Connection |
|---|---|
| Matrix | its USB lead to a 5 V source (PC port, charger or power bank) |
| ESP32 | USB lead to the PC (flashing, serial log) |

Keep them within a metre of each other for the bench run (BLE range is not the thing being tested).

## Steps

### A. Now, on the PC, no firmware (about 10 minutes)

1. Check the matrix still works from the PC, and note what it draws.
   - Plug the matrix into the meter (if you have it), then the power source. It shows its last image.
   - Run, in the repo folder (the PC script needs `pip install bleak pillow`):
     ```powershell
     python tools\ledmatrix_ipixel.py bars --send
     ```
   - Expect: `replies: ['0500020003']` and red, green, blue, white bars on the panel.
2. Write down the number on the meter with the bars, and again after sending `pattern --send` (white border). Send me both
   (amps or watts, 5 V assumed). If you have no meter, skip: the car power question stays open.
3. **Close every other BLE client of the panel before phase 1.** The panel accepts one connection and stops advertising
   while connected: close the phone app and any running `ledmatrix_*.py` script. If the ESP32 later cannot find it, this is
   the first thing to check. Cutting the matrix's power and plugging it back also frees it.

### B. Firmware for the probe (Claude, next PR; not in this PR)

A separate PR adds `[env:ledmatrix_probe]` and `src/diag/ledmatrix_probe.cpp`, following `blescan` and `obddeck`
(`board = esp32dev`, `${common.nimble}`, `${common.nimble_central}`, `build_src_filter = -<*> +<diag/ledmatrix_probe.cpp>`,
built with the project's `-Werror` flags). Behaviour:

- Scan for a device whose name starts with `LED_BLE_` (never by address in the source), connect, discover service `0xFA00`,
  subscribe to `fa03`, write only to `fa02`. It never touches `0xAE00`.
- Send the info command, then the bars PNG as a `const uint8_t[]` plus the iPIXEL frame header from
  `docs/hardware/led-matrix-ble.md`, in 244-byte chunks written without response, one write in flight, ~50 ms apart.
- Print each step to serial at 115200: `scan`, `found <name>`, `connected`, `ack 05 00 02 00 03` or `no ack`, `disconnected`.
- Reconnect rounds 5 s apart doubling to 60 s (as the plan's rules say); send the bars again after every reconnect.
- The constant comes from the PC tool, so it is the same bytes the panel already showed. Add a `--c-array` option to
  `tools/ledmatrix_ipixel.py bars` that prints the PNG as a C array; the firmware PR commits the output.

Done for B: `pio run -e ledmatrix_probe` compiles (compiled, not flashed), reviewed by `esp32-reviewer`.

### C. On the PC, with the probe firmware (after B merges; about 15 minutes)

Run each step from the repo folder (`git pull` first). Replace `COMx` with the board's port from Device Manager (Ports);
unplug the matrix's USB lead so you know which port is the ESP32 if you are unsure which is which.

1. Flash the ESP32 (the board only; this never touches the matrix):
   ```powershell
   pio run -e ledmatrix_probe -t upload --upload-port COMx
   ```
   Expect: `SUCCESS` at the end. If the upload hangs on `Connecting......`, hold the board's BOOT button while it counts.
2. Power the matrix (USB lead in), then open the log:
   ```powershell
   pio device monitor -p COMx -b 115200
   ```
   Expect, within about 10 s: `scan`, `found LED_BLE_82BD8FE1`, `connected`, `ack 05 00 02 00 03`, and the bars on the panel.
3. Reconnect test: unplug the matrix's USB lead for 10 s, plug it back. Expect `disconnected`, retries at 5 s, 10 s, 20 s
   then `found`, `connected`, `ack`, bars again, without touching the ESP32.
4. ESP32 test: press its EN/RESET button with the matrix powered. Expect the same sequence from `scan`. (The panel keeps its
   last image across a power cut, so check the log line `ack`, not only the picture.)
5. Let it run 10 minutes with the matrix on and note anything odd (resets, `no ack`, dropped links). A line like
   `ledmatrix_probe: 10 min, 0 resets` is the result.

What to send back: the serial log from steps 2-4 (copy the lines, they hold no secrets), and yes or no to each "expect".

### D. Done and next

Phase 1 is done when steps C2, C3 and C4 pass as written. Then:

1. Phase 2 (host-tested PNG encoder and frame builder, `util/ledmatrix/`, golden bytes from the PC tool): Claude, no
   hardware, so it can start the moment B merges and need not wait for C.
2. Move the BLE client to the Pokédeck: first measure free internal heap there with WiFi, Spotify TLS and NimBLE up (the
   risk in the 12-06 plan), then port the task. João flashes it, naming env and port.

## If it fails

| Symptom | First thing to try |
|---|---|
| No `found LED_BLE_` | A phone or PC script holds the connection: close it, power-cycle the matrix. Move the boards closer |
| `connected` but no `ack` | Log the characteristic list the probe prints; if `fa02`/`fa03` are missing it is the wrong device: stop and send the log |
| Colours wrong or black | Confirm A1 still shows correct bars from the PC; then compare the first 32 bytes the probe sends with the PC tool's `bars` dry run |
| Panel shows an old image only | Send `on` (frame `05 00 07 01 01`), then the bars again; the panel keeps its last image across a power cut |
| Reset loop or heap crash | Send the serial log; do not try other envs |

Two failed attempts at the same step: stop and send the log rather than trying a third variant.

## Rules for this phase

- Read-only toward the car: the probe never goes near the OBD adapter, and is never connected in the car.
- The probe writes only to `fa02` and never to `0xAE00`.
- Flashing is manual and João names the env and port; nothing here uploads to a board unasked.
- No hostnames, secrets or vault paths in the repo: the panel's name is public (it is in the PC notes); the BLE address is
  not used by the firmware.

## Open questions (carried from 2026-12-06)

1. Power draw and the car supply: answered by step A2 (draw), the car wiring is phase 5.
2. The first gauge (RPM, fuel or a warning icon), and the brightness policy: needed only at phase 4, not for this phase.
