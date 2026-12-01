# Backlog

Open items, not scheduled. Newest decisions first within each section.

## Done (moved out of the lists below)

- **Gauge screens on the black deck** (#69 to #75, #81 to #91, merged 2026-11-18 to 2026-11-21): live
  OBD gauges from the Vgate over BLE (CITY DATALINK, #69, #70), the Suki film monitor (#71), Drive
  (#72), trip data with a fuel book and FULL TANK (#73), the Trip ticker (#74, #75), Ride (#81, #82)
  and Cockpit with its look and its read rates (#87 to #91). Car test owed, see "Car checks owed".
- **Drive log** (#83, merged 2026-11-20): the per-second capture stays; its Google Sheet sink was taken
  out in #84 the same day (TLS heap). Next: an iPhone app pulling it over the hotspot, Safari test first.
- **Welcome when the lights link** (#47, merged 2026-11-08): desk-checked, car owed.
- **Quiet window removed** (#85, 2026-11-20): the 01:00-07:00 window and the desk volume cut from #77 are gone.
- **Ride art guard** (#86, 2026-11-20): an upload with the zero-filled stand-in is refused.

- **Karaoke on the black deck** (2026-11-09): the lyrics moved off the yellow deck, which keeps
  only the KARAOKE switch (the free heap went from ~31-33 KB to ~44-52 KB); the black deck shows
  them full screen with a sweep and the walking Pokémon (`GET /karaoke`). Not yet driven in the car.
- **Yellow deck slimmed to lights, karaoke, music mode, the PS3 controller and the watch**
  (2026-11-08): Bluedroid's dual mode for the PS3 controller left ~16 KB of heap and lwIP aborted
  once WiFi joined. The weather, speed cameras, car health (screens, trip band, warnings, fill-ups)
  and updates over WiFi came off it, with Siri's docs; the stacks were trimmed. A desk run with
  WiFi up: 37 KB free, low-water 30 KB. The car-health screens move to the new display deck.
- **Yellow deck** (the CYD as the car's light panel): the car LEDs over BLE by touch, voice, the
  controller (Xbox until 2026-11-06, now PS3) and the watch (#13, tested in the car 2026-10-22); the CYBERDECK dashboard, presets,
  LYRICS, weather, trip and themes (#18, tested in the car 2026-10-24: "works great");
  Japanese lyrics (#21; the yellow deck's Unifont subset is gone since the karaoke moved to the
  black deck, which draws CJK with its own Unifont glyphs).
- **Updates over WiFi** on both decks (#9, #19; the yellow deck's first OTA went through on
  2026-10-24 and kept its touch calibration), with their own `OTA_PASSWORD` (#25) and the
  rollback of new firmware that resets in its first minute (#27).
- **The Honda City watch app** (#13, #20): pages, presets, glance, signed requests (#27).
- **Music mode as song colours** (#20, #23): the black deck picks each song's colour, the yellow
  deck shows it; by voice, `/status` and the watch since wave 4.
- **INSIDE / OUTSIDE** controllers confirmed the right way round (2026-10-24); their addresses
  are in `config.h` since wave 4.
- **The repo reorganisation** (#26): one folder per deck, util in groups; the companion screen
  retired.
- **Dropped WiFi receive buffers** (closed 2026-10-23): a 30-min S3 capture had no failed
  allocation; the drops were the retired CYD deck build's.

## Car checks owed

One list of what to look at on the road. A PR that merges something it could not check in the car adds a
row here (PR template); the check's owner flips `checked` to `yes` and dates it. Dates are merge dates
from GitHub (checked 2026-11-24); a check nobody has recorded stays `no`. Details of the older checks
are under "Verification" below.

| PR | What to look at | Merged | Checked |
|---|---|---|---|
| #38 | Camera alerts: about 21 bench items under "Camera alerts, owed on the bench" | 2026-11-07 | no |
| #47 | LED welcome intro: desk-checked; in the car, the intro on link (sends nothing while `LED_EFFECTS` is 0) | 2026-11-08 | no (desk only) |
| #55 | Black deck karaoke: not driven | 2026-11-09 | no |
| #57 | PS3 pad redesign: road motion never reads as resting, firm set-down caught, feel with both lights | 2026-11-12 | no (desk only) |
| #58 | IR remote: JUMP / FADE modes, range and angle, sunlight, effects | 2026-11-12 | no (desk only) |
| #62 | Bottom prompt line, layout B, deck-link tags: yellow desk-checked | 2026-11-13 | no (desk only) |
| #66 | Pad + both lights, no restarts: 20 min drive, then the boot log and `[mem]` lines | 2026-11-15 | no (both decks flashed) |
| #69 to #72 | OBD gauges (CITY DATALINK, street look, Suki, Drive) read the car correctly | 2026-11-18 | no |
| #73 to #75 | Trip data, fuel book, FULL TANK, Trip ticker: km and litres against the car's own trip | 2026-11-19 | no |
| #81, #82 | Ride screen and its colour following the yellow deck | 2026-11-19 | no (both decks flashed) |
| #83 | Drive log capture: no consumer yet (sink reverted in #84) | 2026-11-20 | no |
| #87 to #91 | Cockpit and its look, load every 3 s, coolant every 6 s: host-tested only | 2026-11-20 to 2026-11-21 | no |
| #92 | PS3 presses wait for the loop: read `[pad] press age` and the reports/s lines on a desk or car run | 2026-11-21 | no |
| #93 | Black deck pink copied from the yellow deck (superseded by #94's value) | 2026-11-21 | no |
| #94 | Black deck pink 0xFF00B4, tuned by eye | 2026-11-22 | yes (by eye, owner, black deck) |
| #126 | OBD: KM/L shows `--` with the engine off or the adapter gone and does not blink while driving; keep a minute of `[obd] rate` lines over USB | 2026-11-30 | no |
| #130 | Screens: `GAUGES DEMO` shows `DEMO` on every screen without blinking; the `TEMP` / `BATT` warning reads well on Suki and Trip (the demo cycle reaches both, hot coolant from minute 4) | 2026-12-01 | no |

Not owed, for the record: the cartoon montage (#76, flashed and approved) and music mode keeping on when
dimming (#68, confirmed).

## Verification (on device)

- **IR remote's JUMP / FADE modes in the car** (the four keys send starting values,
  `irkeys::EFFECT_MODE` = 0..3, marked TUNE): flash `ledpanel_probe` over USB with both lights in
  range; JUMP3 / JUMP7 step the mode (`>MODE N`), FADE3 sends it to both lights. Note the modes that
  look like "jump 3 colours", "jump 7", "fade 3" and "fade 7", and whether the outside light runs
  effects at all (if it ignores them it keeps its colour). Put the four numbers in `EFFECT_MODE`,
  then flash `ledpanel` again.
- **IR remote in the car** (desk-checked 2026-11-12: every key kind acted, a held ☀▲ stepped, all
  four music keys started their playlist shuffled): from the driver's seat to the remote on its
  holder, the range and angle that still reach the receiver; whether sunlight on the receiver
  drops or fakes presses; presses while a light is reconnecting, with the PS3 controller
  connected, and during music mode (any key but ♪ ends it). On the hotspot, whether a music key's first
  press after a quiet while still misses (`[ir] playlist N: rc=-1 in .. ms`; the deck now asks a
  second time by itself).

- **Pad + both lights without restarts** (fix 2026-11-15, only desk-built): flash `ledpanel` over
  USB, then in the car connect the PS3 controller and both lights, turn on karaoke and music mode
  and drive 20 min. Then at home over USB, read the boot log: no new `[crash] 1: panic` and no
  `[boot] reset reason: panic`. In the `[mem]` lines, `min` should stay above ~18 KB and `fails` at 0;
  note how often `the black deck's asks wait for memory` shows (often means the deck still needs
  heap). `stack left` for `link`, `deck` and `loop` should stay above 1 KB. A brownout line is the
  car's USB power (the crash log had three): try another cable or charger.
- **PS3 controller redesign in the car** (desk-checked 2026-11-12): at the desk set-downs and
  pick-ups fired nothing, and every press, flick, Triangle, SELECT and START acted once. Still to
  check while driving: that road motion never reads as "resting" / "picked up" (`[pad] resting`
  lines while the car moves would mean a lost press); that a firm set-down on the seat is caught
  (`[pad] ignored: N buttons at once`); and each feel by hand with both lights linked (at the desk
  every buzz carried the weak "not linked" one after it, since the lights were away). Tune in
  `util/yellow/padguard.h` and `padfeel.h`.
- **Wave 4, the rest**: music by voice, the watch's Music mode item and "Cyan" were confirmed in
  the car (2026-10-28). Still unchecked: `/status` says `music=`, and the colour lists follow the
  deck's order.
- **`blescan` / `bletest` on NimBLE 2** (#31, only compiled): `blescan` lists the LED controllers
  with their addresses; `bletest` connects to both and cycles the colours. Flash `ledpanel` back
  afterwards; no flash erase should be needed any more.
- **A cut update, by eye** (the black deck; the yellow deck is USB only since 2026-11-08): stop the
  PC's upload mid-way. Black: grey rail and "Update failed" for ~3 s,
  then the deck polling again. Windows moves the PC back to the home WiFi on its own: check it is
  still on the hotspot before an upload.
- **Rollback on the device**: upload a build that crashes early (an `abort()` in `setup()`);
  within its first minute the bootloader boots the previous firmware (`[ota] ... rolled back`);
  a build that crashes 3 times after that minute goes back too (`[ota] rolled back`).
- **Green Hill Zone update screen** (built 2026-10-22, only compiled): after `uploadmedia` with
  `data/backdrop.bin` and `data/shadow.bin`, an update over WiFi shows Green Hill, the rail filling
  red with Shadow at its tip, a red flash at 100 %, the reboot.
- **Car LEDs, the rest**: the LED colours (orange, pink, purple, white and yellow are guesses for
  RGB LEDs) and whether the 10 % brightness steps look even; the PS3 controller with the lights
  connected (Bluedroid dual mode: watch the heap); memory over a long drive (the heap's low point drifted 130 → 123 KB over 25 min at
  home).
- **Animated status screens**: seen on the S3 (Spotify busy + countdown); the no-WiFi /
  no-internet / certificate screens only from host renders.
- **Car-health screens** came off the yellow deck on 2026-11-08 (its heap); they are for the new
  display deck. Their layout and mockups stay in git history (`util/car/healthview` is kept).
- **Half-dead link** (WiFi up, no mobile data): the iPhone hotspot works (2026-10-08), but this
  path has never run on the board. The hotspot needs "Maximize Compatibility" on (2.4 GHz only).

- **Camera alerts, owed on the bench** (merged in #38, built 2026-11-03, only compiled and
  host-tested):
  - With GPS 2 IP closed, both decks show `GPS --` within ~5 s of the hotspot; kill the app while
    parked, drive off: the tag appears.
  - A 30-min drive with Spotify: `[mem]` largest ≥ 102 KB; free stack ≥ 512 B on the `gps`,
    `camsnd` and `remote` tasks (the yellow deck no longer polls `/cam`).
  - Push a list near 6 KB twice, then an OTA (confirmed) and a reboot: both succeed (NVS room).
  - The alarm over the intro, over the music box and with music mode's mic on: the beeps cut in,
    the clip resumes, the alarm stops once under the limit.
  - GPS 2 IP in background mode still sends `$GPRMC`; check its course while stopped.
  - The OSM tiles load on the place page served from 127.0.0.1.
  - Mute: a tap on the yellow band shows `MUTE` on both bands and `MUTED` on the Menu's header
    with no band up; a tap on a Menu item as the band comes up mutes nothing.
  - Voice (Task 10; `python tools/gen_camvoice.py <WAV dir>`, then `uploadmedia`): the boot log
    says `[cam] voice: 14 of 14 clips`. Over `tools/nmea_replay.py`, hear each call on the speaker:
    speed (pōn → 取り締まり → limit), bump and red light (pōn → ご注意), a short call and a limit
    change between two close points, the alarm (its line, triple beeps, its line again after 6 s,
    silence once under the limit), GPS lost while driving / back, and the GPS clip at the first fix.
  - The same calls over a playing intro (48 kHz: the voice resampled, the intro resumes after) and
    over the music box; an alarm cutting an alert line mid-word; mute mid-line stops it, and the
    alarm still beeps muted.
  - Volume: the voice against the beeps (GREETING_VOLUME vs camsound's LEVEL) and over road noise.
  - Without `camvoice.bin` in the pack: the old beeps for every alert and the alarm, no GPS lines.
  - `[mem]` 30-min check unchanged with the voice (the clips are read in place from the media
    pack); `camsnd` free stack (`[cam] sound: ... stackfree=`) ≥ 512 B on its 3 KB.
  - Sign panel (Task 11; `tools/nmea_replay.py`): the signs read at arm's length in daylight (R-19
    with two digits in font 7, a 100+ limit in font 4, `--`; the camera badge; the bump diamond; the
    red-light diamond); the countdown bar shrinks from full and never grows back; `MUTE` under the
    kind word.
  - The alarm: only the sign blinks (2 Hz, red face ↔ normal, the digits don't move), `+N` in red
    under it, the band solid red and steady.
  - The battle screen's frame rate (walker, CD, notes) with the panel up; the panel and band over
    each screen (battle, lyrics, status): nothing draws into them, and the screen comes back whole
    when they go.
  - Two points a few metres apart on the same heading (a speed camera beside a red light): GPS jitter
    can swap the active point each fix, and with it the sign and the countdown bar's full width. If
    a real pair flickers, add hysteresis to the active-point switch.

## Code health

- **Split `src/yellow/ledpanel.cpp`** (3 493 lines on 2026-11-24): the link task, the web server, the karaoke
  and music tasks are each a candidate file under `src/yellow/`.
- **CI doesn't build the diagnostics**: the firmware matrix has `s3`, `ledpanel`, `obddeck`,
  `hwcheck` and `hwcheck_s3`, so `blescan` / `bletest` stopped linking without anyone noticing. Add
  `blescan`, `bletest` and `ps3test` (and the mic envs once the voice agent merges), or
  a weekly job that builds them.

## Investigate

- **DMA for the S3 intro** (blocked, 2026-10-15): pushing frames by DMA from two buffers ran
  at ~36 ms a frame, but TFT_eSPI's `initDMA()` on this board left every later draw black, with
  or without `deInitDMA()`. Plain pushes take ~50 ms, so some frames of the 20 fps clip are
  skipped. Worth another try only with a way to hand the bus back cleanly.

## Spotify rate limit

- One Spotify app is shared by every deck that runs a Spotify client: running the CYD's old
  standalone build next to the S3 got both blocked for ~2 h on 2026-10-13. Only the black deck
  runs one now.

## Lyrics polish (deferred minors, final review 2026-10-08)

- Search can never match a track whose duration is 0 (lyrics wouldn't advance anyway: the
  position is clamped to the duration).
- `test_all_messages_fit_two_lines` checks bytes, not rendered pixel width (worst case: "...").

## Genre badge polish (deferred minors, final review 2026-10-08)

- Test gaps vs the spec: real Apple answers for Pop 14 / Brasileira 1122, every badge's colour,
  and "network errors are not cached" (device code in nettask).

## OBD deck: first flash (historical)

Written on 2026-10-29, before the gauges moved to the black deck (#69). Kept as a checklist for a
standalone OBD deck, not as the current state. At the time the OBD deck (`src/obd`, env `obddeck`) was
built and host-tested but had never run on a board (none was plugged in on 2026-10-29). On its first board, over USB, never the yellow deck's or the
black deck's port: `pio run -e obddeck -t upload --upload-port COMx`, then the monitor.

- **Boot log**: `[boot] obddeck v...`, `[car] LittleFS ... bytes used, mounted in N ms`,
  `[car] boot 1, last trip none, fuel book empty`, `[obd] BLE up, 3 connections allowed`,
  `[wifi] connected ...` (on the hotspot `[wifi] fixed hotspot address 172.20.10.12`),
  `[clock] SNTP started`, `[ota] listening`, `[net] on: http://.../car`. A second boot says
  `boot 2`.
- **First-boot format**: the first boot formats the data partition; note the `mounted in N ms`
  of the first boot against the second (the format must stay well under the 90 s watchdog; it
  runs in setup(), before the loop watchdog starts).
- **BLE with the roles compiled out**: NimBLE runs central + observer only on esp32dev
  (peripheral and broadcaster off in `platformio.ini`): the 4 s scan logs `[obd] seen ...` lines
  for nearby devices (a phone, the black deck's `V-CYBERDECK`), and a connect attempt to a
  scanned candidate gets as far as `connect failed` / `no serial service` without a crash.
- **No adapter**: `[obd] no adapter: next try in 5 s`, then 10, 20, 40, 60 s and 60 s from then on;
  the black deck (`V-CYBERDECK`) is seen but never connected (its name isn't an adapter's), and
  the lights never appear in the log (they're filtered out before the `seen` line).
- **`/car`**: a signed request answers 200 with the JSON (`"v":1`, `"seq"` rising each second,
  `"link":"off"` with no adapter); the same with `?k=<REMOTE_TOKEN>` and no signature answers 403; before SNTP a signed
  one answers 503 "clock not set". Sign from the PC with `util/wire/sigreq`'s scheme (or wait for
  Task 10's yellow-deck client).
- **`/fill`**: signed `GET /fill?p=6.49` answers `ok 6.49`; after a reboot `/car` still shows
  `"price":6.49` (the fuel book in NVS). Then signed `GET /fill?p=20` answers `refused 20` and
  `/car` still shows `"price":6.49`; `GET /fill` with no `p` answers `ok none`.
- **Staying up**: `[car]` every 10 s and `[mem]` every minute for 10 min, no `TG1WDT` / task
  watchdog reset, no `[ota] rolled back`; after a minute online `[ota] this firmware is good`.
- **Memory** (`[mem]` after 10 min with WiFi, NimBLE and the server all up, no adapter):
  - stack left in `net`, `obd-link` and `obd-ask`: each must stay above 1 KB (pass floor); note
    the numbers (each task has 6 KB);
  - the minimum free heap (`min`): note it as the no-adapter baseline for the adapter checks below.
- **Power cut mid-row** (`::truncate` on esp_littlefs, never run on a board): pull the power
  within a few seconds of a `[car]` line after a minute or more (or append a partial line by hand
  from a test build), boot again: `[car] log: cut a partial row left by a power cut`, and the file
  ends at its last whole row (`truncate()` returning 0 is what LittleFS on this core must do).
- **Usage cap** (the 128 KB partition, 32 blocks): boot it 20+ times for a minute or two each
  (each power-on is a file, a whole block): from the 21st file, or past 70 % of the blocks, the
  boot logs `[car] log: dropped the N oldest trip file(s), U of T bytes used` and the oldest
  `/t<seq>.jsonl` are gone; U stays at or under 70 % of T, and rows keep being written.
- **Update over WiFi**: `pio run -e obddeck_ota -t upload` from a PC on the hotspot.

## OBD deck bench build (`obddeck_bench`, never in the car; historical)

A simulated 10 min drive (`util/car/benchdrive`) in place of the adapter, on a real board: start-up,
stops for screen D, an overheat at 4:00, a low battery from 7:20, a stored code and the MIL from
8:50. `/car` says `"sim":1` (the yellow deck no longer reads `/car`; the new display deck will show SIM). Its NVS namespace is `carsim` and it keeps no trip log, so a real deck's records
stay; the trip log is therefore only tested by the normal build. Reflash `obddeck` before the car.

## Both decks on the hotspot, 30 min, OBD deck without adapter

Stale since 2026-11-08: the yellow deck no longer polls `/car`. Redo it with the new display deck.

Before the car: the yellow deck and the OBD deck on the hotspot together for 30 min, no Vgate.
- Yellow `[mem]`: the minimum free heap stays above 78 KB with the car task polling `/car`; note
  the car task's stack left (`carlink::stackLeft`).
- No `TG1WDT` / task watchdog reset on either deck, no `[ota] rolled back`.
- The lights and the pad answer as fast as without the OBD deck while it is polled (a colour from
  the pad, a preset, a `/say`).
- The `/say` fill-up end to end: `filled up at 6.49` -> `Full tank noted, 6.49 per litre.`;
  `filled up at 649` (the OBD deck answers `refused 649`) -> `Full tank noted. I heard 649, that's
  not a price.`; `full tank` (`ok none`) -> `Full tank noted.`; the OBD deck logs each.
- The trip band on the Menu: `0.0 KM`, dashes for km/L and the range, and the small line
  `0:16  R$ --  --V  --C` style (the time, dashes for the rest).

## Car-health: waiting on the adapter (historical)

Written on 2026-10-28, when the OBD link had not met an adapter (the Vgate hadn't arrived and
`tools/obd_sim.py` can't run its BLE side on the Windows PC). Since then the Vgate has been read on
the black deck (#69); what is still owed from that work is under "Car checks owed". From the yellow-deck attempt (Task 8,
2026-10-28, parked): a 4th BLE connection on the yellow deck is not safe (the precompiled framework
reserves the controller's DRAM for 3; a build with 4 crash-looped), which is why the OBD link moved
to its own board. That attempt measured ~7-8 KB of heap for obdlink.

First, from the PC: `python tools/obd_probe.py` to find it, then `python tools/obd_probe.py <name>`
in the car with the ignition on: its GATT layout, each reply, and ATRV beside PID 42. Check both
voltages against a multimeter: the battery warnings trust ATRV, and another maker's adapter read
28.3 V and 11.8 V on one car.

To check on the OBD deck when the Vgate arrives (or against a sim on a spare ESP32):
- `[obd] gatt ...` lines: record the Vgate's real service (16-bit FFF0 or a 128-bit UUID);
  `obdble::pick` keeps 128-bit services apart by their discovery index.
- `[obd] connected <name>`, then `[obd] supported: ...` and `[obd] codes N ...` /
  `[obd] pending N ...` once the car answers (the codes wait for a live reply).
- Values follow the car within ~2 s (speed, RPM) and the battery at least every ~5 s with the engine
  running (`[car]` line).
- A stored code shows as `[obd] codes 1 P0301` (sim: `code P0301`; within 5 min or at reconnect).
- With the adapter gone: `[obd] <name>: disconnected`, then the backoff 5, 10, 20, 40, 60 s; with a
  working adapter that drops, back at once.
- After a reboot the remembered adapter connects first (`(remembered)`, NVS `obd`/`bleaddr`).
- The Vgate's advertised name: `[obd] seen "<name>" ... dBm` must be one `obd::looksLikeAdapter`
  takes (a name it doesn't take is never tried; only a nameless serial device is); a nearby serial gadget
  that fails the setup shows `skipped for 10 min` and the next round tries another device.
- `[mem]` with the adapter connected vs the no-adapter level; the `obd-ask` stack's live use.
- A trip: `/t<seq>.jsonl` gets a row a minute (30 s flushes); a power cut mid-row is trimmed at the
  next boot (`[car] log: cut a partial row`), and screen A's last trip / range follow.

## Car test (car-health, the owner; historical)

Planned for the OBD deck. The black deck's gauges (#69 onwards) replaced that route, so read these as
ideas for the car checks above, not as open tasks.

With both decks in the car, the Vgate in the port, the hotspot on:
1. The OBD deck connects to the Vgate within 30 s of the start.
2. Screen A appears with real volts.
3. km matches the car's trip meter within 2 %.
4. km/l is within 10 % of the car's display.
5. Screen D appears at a stop.
6. Voice fill-up at the pump works.
7. The LEDs, the pad and KARAOKE keep working.
8. A one-week log on the OBD deck shows no row gaps beyond link drops.

Before the car, from a PC that can reach the yellow deck (the home router isolates them; the
hotspot doesn't), with no OBD deck on: `/say?text=filled%20up%20at%206.49&k=<REMOTE_TOKEN>` must
answer `I can't reach the car module.` at once (not checked on 2026-10-29: the PC couldn't reach the
deck). With the OBD deck: `filled up at 6.49` -> `Full tank noted, 6.49 per litre.`, `filled up at
649` -> `Full tank noted. I heard 649, that's not a price.`, `full tank` -> `Full tank noted.`, and
the OBD deck's log says `[car] fill-up from ...` each time.

Also by eye on the yellow deck's Menu: the trip band's three figures and the small line under them
(spacing, nothing past 316 px), and a warning in red on the prompt line (a hot engine, or the MIL).

## Car-health polish (deferred minors, reviews of 2026-10-28/29)

Behaviour, to watch in the car test:
- Trip and fuel book litres can disagree while the speed reading is stale.
- `session()` can use an rpm that isn't fresh just after a reconnect.
- A warning replaces the message on the prompt line, and screen A wipes the Menu message.
- Screen A waits for the next Menu if the car turns ready on another screen, so it can show late
  after a long Lights session (a deliberate choice).
- `carhealth::hot()` ignores whether the engine runs (heat soak); the deck only runs with the
  engine on, so low risk.

Small code gaps:
- `/fill` accepts `nan` and `inf` (`strtof`; only the reply is affected).
- `triplog`: a partial append plus a retry leaves a partial row mid-file; long ids can collide
  after the cut.
- `obd::parse` answers NoData if "NO DATA" appears anywhere, before the multi-ECU status walk;
  `anchored()` refuses a headered first frame (fails safe, the deck runs ATH0).
- `healthview`: `-` as the unknown check; the band truncates minutes where the parked screen rounds;
  sub-zero coolant shows `--C`. The line clear assumes ASCII (an accented reason would leave its top
  pixels behind).
- The yellow deck logs host-not-found as rc=-1, like a timeout.

Tests missing:
- `tripsum`: the trim averages, flag bits 1-2.
- `carhealth`: LTFT exactly 10/20, LTFT with the engine off, `endTrip` with no samples, MIL plus
  stored codes.
- `fuelbook`: "abastecido", a lone "full" / "tanque", a failed decode leaves the book untouched.
- `healthview`: `ParkGate` wrap and NAN trip km; the small-line fit test has no margin.
- `carwire`: `level` over 2 and `flag` over 1 refused. `carfs`: `tripSeq` and the sort.

## Parked: OBD gauge cluster (`feat/obd`, decided 2026-10-23, branch deleted 2026-11-15)

The OBD gauge cluster was kept on the branch `feat/obd` (41 commits on an older main, no PR). The
branch was deleted on 2026-11-15 after car health (#30) merged; its last commit was `df11e4a`.

- **What it has:** the gauge cluster (RPM arc, speed, coolant, km/l, battery and the crank dip)
  read from an ELM327 over Bluetooth Classic, **seen working in the Honda City on 2026-10-19**;
  drive screens built 2026-10-21 and only compiled. Read-only toward the car by construction: one
  gate, `obd::allowed()`, mode 01 and adapter setup only.
- **Why parked:** it was built on the companion screen, which needs the CYD, and the CYD is now
  the yellow deck. Bluetooth Classic for OBD leaves ~29 KB of heap, so the lights' BLE on the same
  ESP32 is unlikely to fit. Decide on a third board (or a BLE adapter for the yellow deck) before
  returning.
- **Returned as car health** (#30, 2026-10-28): the OBD core is in `src/util/car/` and runs on
  the OBD deck. The rest of the old branch (the companion's screens, `d079b62`, the fix copies) was
  left behind with it. The car checks still to do are under "Car-health" above.
- **Trip reset**: the S3 still has `POST /trip/reset` (`net/remote`, `util/tripclock`), which only
  the retired companion used. Keep it or remove it when the OBD work returns.

## Parked: voice agent (`feat/voice-agent`, on GitHub, 136 commits behind `main` on 2026-11-15)

Portuguese voice commands for the black deck through a cloud agent (spec
`docs/superpowers/specs/2026-10-23-voice-agent-design.md` on the branch). Rebased onto the new layout on
2026-10-29: 36 commits, not pushed; the old head is tagged `backup/voice-agent-pre-reorg`.

- **Next, when the new deck arrives:** `docs/superpowers/plans/2026-10-31-voice-agent-next.md`:
  make it speak first, then side brain, music and scenes, the car, WhatsApp.
- **Mic:** the onboard ES8311 mic is too weak inside the shell; waiting on an external I2S mic
  (INMP441), then re-run the 10-clip recording and the speech-to-text bench.
- **Untested since the rebase:** the mic functions now go through main's shared audio port (the
  beep, live gain / ADC volume / ALC changes).
- **Bearer key:** the `micrec_s3` recorder serves its clips with `?k=` and
  `tools/micrec_pull.py` sends it. Sign those requests like the decks' (`util/wire/sigreq`), or
  accept it for a bench-only tool.
- **Old paths:** the spec and the two plans still name pre-reorganisation paths
  (`docs/superpowers/README.md` maps them).
- **Live steps still owed:** the API key, the Spotify `--agent` token, the slow-path smoke test and
  the eval baselines.

## Accepted as is

- **No auto-dim from the light sensor** (decided 2026-10-07): both decks' backlights are full by
  day and about a third at night, by the clock (18:00-06:00), never from the CYD's light sensor
  (GPIO 34). The yellow deck dims by the clock again since 2026-11-02, the backlight only: its
  colours stay as by day.
- **Decks stay on the network they joined** (tried 2026-10-14 and 2026-10-22, removed both
  times): scanning for the hotspot from home WiFi paused the S3's network task, and the iPhone
  hides its hotspot unless its settings screen is open, so the scan rarely saw it. Restarting the
  deck with that screen open is what works; in the car only the hotspot exists.

## Ideas

- **Megaphone horn** (planned 2026-10-28, parked 2026-11-15, no resources for it now): clips from
  flash through the MFL 20 W horn's mic line, its push-to-talk keyed by a PC817. Plan only, nothing
  built: `docs/superpowers/plans/2026-10-28-yellow-horn.md`, wiring in
  `docs/hardware/siren-wiring.drawio` (the mic cable pinout is still a guess). Written for the
  yellow deck, which no longer has the room (#52); a future deck is the likelier home.
- **Japanese greeting on the Honda drive** (built 2026-11-03, parked 2026-11-15): the black deck's
  boot shows one of ten greetings in the sky right of the terminal (kana/kanji, romaji, English),
  random but never last boot's, time-of-day ones only when the clock survived a soft reset. On the
  branch `claude/intro-greetings-8b8b67` (one commit, `c9df0cd`, no PR): `util/black/greetpick`
  with a host test, never flashed. To finish: rebase onto main (`bootscene.cpp` and `main.cpp`
  changed a lot since, #37, #44, #56), then check it on the black deck.
- **Updates over WiFi for a future deck** (taken off the yellow deck 2026-11-08, its heap went to
  Bluedroid): `net/ota` still serves the black deck and the OBD deck, and a new deck with heap to
  spare can take it back (drop `NO_WIFI_UPDATES`, add an `_ota` env like `s3_ota`, and the
  `>UPDATING` page from git history, `util/yellow/otapage`).

- **Camera alerts, next** (after #38): MARK and MUTE items on the watch's menu (the
  black deck's `/cam/mark` and `/cam/mute` are ready, signed); the alarm on OBD speed once the OBD
  deck exists (what the dash shows; GPS lags in tunnels and on bridges).

- **Car lights from CarPlay** (researched 2026-10-23, wireless CarPlay in the City). In order:
  (1) Siri dropped with the yellow deck's slim-down (2026-11-08; an assistant of its own is
  planned instead). Wireless CarPlay uses 5 GHz and the decks 2.4 GHz, so the hotspot should
  hold; keep Maximize Compatibility on. (2) Tap buttons via a Shortcuts widget on the CarPlay
  dashboard (iOS 26 widgets). This is unproven: Apple's CarPlay guide says a widget can't open a
  non-CarPlay app, and only in-widget buttons work. Test with one shortcut (Get Contents of
  `/say?k=…&text=red`) before making a set, and if it works keep it to 4-5 colours plus Off.
  (3) A real CarPlay app ("driving task" category) needs a Mac, a $99/yr developer account and
  Apple's approval of the CarPlay entitlement, and offers only fixed list/grid templates.
- **Yellow deck, more pages** (spec `docs/superpowers/specs/2026-10-23-yellow-deck-menu-design.md`):
  Car over BLE (once a BLE OBD adapter arrives), Heart, LED effects.
- **Phone remote, more buttons** (Howl built 2026-10-13): another sound, skip/pause through the
  deck, a screen flash.
- **Musixmatch as a second lyrics source** (parked 2026-10-07). Official API free plan: API
  key, ~2k calls/day, only a ~30% untimed preview (full/synced lyrics are paid, licensed).
  Unofficial desktop endpoint: full synced lyrics, but bypasses their API auth (against
  Musixmatch's terms), can be blocked any time, token tied to an account; large JSON responses
  would need a second stream parser and another TLS host.
- **Bigger status panel when a song has no lyrics** (parked 2026-10-07; current layout kept).
  Instead of the dialogue box, the status panel grows into the bottom of the screen: (A)
  everything scales up, or (B) the name row unchanged, a large time-remaining readout next to a
  2x walker, a thicker HP bar.
- Car power: brownout behaviour on noisy USB during engine start (`[boot] reset reason`
  says "brownout" if it happens).
- Touch controls on the black deck (play/pause/skip). The unused groundwork was removed in the
  2026-10-08 cleanup; see git history.
- Korean / Cyrillic lyrics (blank on the black deck's karaoke view, as on its dialogue box).
