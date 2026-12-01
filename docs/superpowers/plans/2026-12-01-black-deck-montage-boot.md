# Black Deck Silent Montage Boot Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The black deck boots with a silent photo montage ending in the dark logo card, never waits for WiFi, and comes up on the OBD screens.

**Architecture:** A small blocking player (`black/ui/opening`) decodes `montage.bin` by the clock and returns. The network task starts before it and joins WiFi underneath. The boot scene, the videos, the night drives and their sound picks leave the black build.

**Tech Stack:** C++17 on ESP32-S3 (PlatformIO env `s3`), Unity host tests, `tools/gen_montage.py`.

**Spec:** `docs/superpowers/specs/2026-11-30-two-intros-design.md` (step 2 of its order of work)

## Global Constraints

- Always the montage and the logo card, silent. No video, night drive or boot sound on this deck.
- WiFi is joined in the background; nothing at boot waits for it. The GAUGES switch is on at boot.
- Camera alerts still speak and music stays (their own later steps). `audio/greeting` stays for them.
- The Pokédeck builds `black/ui/montage`, `black/ui/bootterm`, `audio/greeting`, `util/black/{intropick,soundpick,introclock}`: they stay, and `pio run -e pokedeck` must pass. Yellow is not changed here.
- A quiet boot (after the self-heal restart) still skips the opening.
- Media with the owner's art stay git-ignored; never commit anything under `data/`. `src/` stays `-Werror` clean.
- Never flash or upload media without the owner asking in the session; black deck is `COM12` (SER=44:1B:F6:CE:61:10) only.

## Review Focus

- `montage.bin` missing, empty or corrupt: black screen for no time, then the gauges.
- No WiFi at all (car, phone left behind): gauges and the OBD link work; no restart while the link is live (`netplan::holdWifiRestart`).
- The OBD link (BLE) now starts before WiFi joins: Spotify's TLS login must still find its heap.
- A slow frame decode: frames are skipped, the montage keeps its length.
- Camera alerts and `/gauges` before WiFi is up: no crash, they start working when it joins.

---

### Task 1: The silent montage player, and a boot that doesn't wait

**Files:**
- Create: `src/black/ui/opening.h`, `src/black/ui/opening.cpp`
- Modify: `src/black/main.cpp` (`setup()`, `loop()`; remove `pickOpening`, `pickSounds`, `playOpening` and their includes)

**Interfaces:**
- Consumes: `montage::parse/count/fps/frame` (`black/ui/montage.h`), `introclock::frameAt(ms, fps, count)`, `MEDIA(data_montage_bin, "montage.bin")`.
- Produces: `namespace opening { void play(TFT_eSPI& tft); }`: blocks until the last frame has had its time; returns at once without a montage or without memory for the JPEG workspace.

No new pure logic: the clock is `introclock::frameAt`, already host-tested (`test_introclock`), and the parser is `test_montage`'s. The gate for this task is the two builds and the host tests.

- [ ] **Step 1: Write `opening::play`**: move `JpgSrc`, `jpgIn`, `jpgOut`, `drawJpg` from `ui/bootscene.cpp` (plain tjpgd, workspace borrowed and freed). Fill black, then draw frame `introclock::frameAt(millis() - t0, fps, count)` whenever it changes, `delay(5)` between checks, stop at `count`. End on a black screen. Log `[opening] %u ms, %d of %d frames`.
- [ ] **Step 2: Rewire `setup()`** in this order: media, then `camsound::begin()`, `camsvc::onStage(...)`, `camsvc::begin()`, `gauges::begin()`, `nettask::start()` (on every boot), `opening::play(s_tft)` unless `quiet`, then `remote::begin(busy)`, `ota::begin(REMOTE_NAME, busy)`, `enableLoopWDT()`, with `busy` a function returning false. Check `camsvc`'s first alert can't draw during the opening (it only draws from `loop()`); keep `mem::log("obd link")` after `gauges::begin()`.
- [ ] **Step 3: Remove** the `bootscene::active()` guard from `loop()` and the now-unused includes, `pickOpening`, `pickSounds`, `playOpening`, and the `net::connectAny()` call.
- [ ] **Step 4: Build.** Run: `pio run -e s3`. Expected: SUCCESS, no warnings from `src/`.
- [ ] **Step 5: Commit** `feat(black): a silent montage boot that doesn't wait for WiFi`

### Task 2: The GAUGES switch on at boot

**Files:**
- Modify: `src/black/car/gauges.cpp` (`begin`, `set`), `src/black/car/gauges.h` (comment)

**Interfaces:**
- Produces: `gauges::on()` true after `begin()`; `set(false)` still shows the music screens until the next boot.

- [ ] **Step 1:** In `begin()` set `s_on` to true and stop reading the NVS key `hud/on`; in `set()` stop writing it (the screen choice `hud/screen` stays saved).
- [ ] **Step 2:** Run: `pio run -e s3`. Expected: SUCCESS.
- [ ] **Step 3: Commit** `feat(black): boot onto the OBD screens`

### Task 3: Remove what the black deck no longer plays

**Files:**
- Delete: `src/black/ui/{bootscene,intro,carlook}.{h,cpp}`, `src/black/ui/car_sprite.{h,cpp,inc}`, `test/test_car_sprite/`, `test/test_carlook/`
- Delete only if nothing else includes it after the above (`git grep bootanim`): `src/util/black/bootanim.{h,cpp}` and `test/test_bootanim/`; `test/test_termblend` includes it, so keep both if that test uses its functions.
- Modify: `platformio.ini` (comments, `INTRO_FORCE` note on `env:s3`), `tools/run_tests.ps1` if it names a deleted suite, `README.md`, `docs/ARCHITECTURE.md`, `CHANGELOG.md`, comments that point at deleted files (`audio/greeting.h`, `util/black/introclock.h`, `util/black/quietboot.h`)
- Not changed: `tools/pack_media.py`'s file list (the Pokédeck's card is filled from the same `data/` files).

- [ ] **Step 1:** Delete, then `git grep -n -E 'bootscene|carlook|car_sprite|ui/intro' -- src test tools platformio.ini docs/ARCHITECTURE.md README.md`. Expected: no match.
- [ ] **Step 2:** Run: `powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_tests.ps1` and `python -m pytest -q tools`. Expected: all pass.
- [ ] **Step 3:** Run: `pio run -e s3 -e pokedeck -e ledpanel -e obddeck`. Expected: four SUCCESS. Then `python tools/check_flash.py .pio/build/s3/firmware.bin 0x300000`. Expected: under 97 %.
- [ ] **Step 4:** Documentation: one `CHANGELOG.md` entry; `README.md` and `ARCHITECTURE.md` describe the black deck's opening as the silent montage and the videos and logo sounds as the Pokédeck's.
- [ ] **Step 5: Commit** `refactor(black): drop the boot scene, videos and drives from the black deck`

### Task 4: On the deck (only when the owner asks)

- [ ] **Step 1:** `esp32-reviewer` on the branch; fix what it finds.
- [ ] **Step 2:** In a checkout whose `data/` holds the real media (copy the main checkout's `data/` into the worktree; `sukiride.bin` must start `SKR`), rebuild `python tools/gen_montage.py <cartoon stills folder> --cartoon`. Expected: `data/montage.bin` ending in the red-on-black card (check the last lit frame).
- [ ] **Step 3:** `pio device list` shows `COM12` with the black deck's serial. `pio run -e s3 -t upload --upload-port COM12`, then `pio run -e s3 -t uploadmedia --upload-port COM12`.
- [ ] **Step 4:** `python tools/capture_serial.py COM12 120 .pio/black-boot.log --no-reset`, then `python tools/serial_health.py .pio/black-boot.log`. Expected: `[opening]` line, `[obd] gauges on`, a Spotify poll once WiFi is up, no crash or restart; report the heap minimum.
- [ ] **Step 5:** The owner watches a power-on: montage without sound, red-on-black logo, gauges, with the hotspot off. Then the pull request.
