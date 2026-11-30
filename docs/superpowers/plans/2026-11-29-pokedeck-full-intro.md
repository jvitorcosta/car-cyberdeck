# The whole boot opening on the Pokédeck: implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The Pokédeck plays the black deck's whole boot opening on its 480x272 panel.

**Architecture:** The black deck's sound, picking and terminal code is compiled into `env:pokedeck`
unchanged, behind two adapters (an `audiosink` for the NS4168, `media::` over the card with an
explicit preload). What depends on the screen size is the Pokédeck's own: the opening, the drive
scene and its geometry. Two pull requests, A then B, B started after A is merged.

**Tech Stack:** ESP32-S3, Arduino 2.x (`espressif32@6.9.0`), Arduino_GFX, TFT_eSPI sprites, JPEGDEC,
Unity host tests, Python tools with pytest.

**Spec:** `docs/superpowers/specs/2026-11-29-pokedeck-full-intro-design.md`. Its second pull request
(the black deck drops the opening) gets its own plan once the Pokédeck is in the car.

## Global Constraints

- Panel 480x272, all of it. `pushImage` and `fillScreen` don't work on `canvas::screen()`.
- Every clip leaves the speaker at half the black deck's digital level; the halving is in one place.
- The card is unmounted before the opening plays its last file; Spotify must still log in. Media read
  into PSRAM is freed when the opening ends.
- No opening after a crash, a watchdog reset or `nettask::quietBoot()`; every long step is watched.
- Nothing under `data/` is committed. No `-Werror` escapes. No library or platform version changes.
- Black deck sources are not edited; `env:s3` builds the same firmware.
- Conventional commits, no trailers.

## Review Focus

- A missing or truncated file on the card: that part is left out, the boot goes on, no restart.
- No card at all: the Honda's drive with the built-in chime, no montage, then the music screen.
- No WiFi: the drive keeps cruising and a video holds its last frame, watchdog fed, for minutes.
- PSRAM left after the preload with the longest rosters: the walker, cover and frame still allocate.
- A roster pick whose clip is longer than the montage: skipped as on the black deck, no hang.

---

## PR A: sound, files, montage and videos

### Task A1: the wide montage and its card copy

**Files:** Modify `tools/gen_montage.py`, `tools/sd_media.py`; Test `tools/test_gen_montage.py`,
`tools/test_sd_media.py` (create the second if absent).

**Interfaces:** Produces `data/montage_wide.bin` ("MTG1", 480x272 frames, same fps and frame count as
`montage.bin`); `gen_montage.py <dir> [--cartoon] --wide`; `sd_media.WIDE` includes it.

- [ ] Tests first:
```python
def test_cartoon_box_wide_keeps_the_panels_shape():
    x0, y0, x1, y1 = gm.cartoon_box(1600, 1200, 0.5, 1.0, 0.0, size=(480, 272))
    assert abs((x1 - x0) / (y1 - y0) - 480 / 272) < 0.01 and 0 <= x0 < x1 <= 1600 and 0 <= y0 < y1 <= 1200

def test_wide_output_name():
    assert gm.out_path(wide=True).endswith("montage_wide.bin") and gm.out_path(wide=False).endswith("montage.bin")

def test_card_copy_has_the_wide_montage():
    assert "montage_wide.bin" in sd.WIDE and sd.MAGICS["montage_wide.bin"] == b"MTG1"
```
- [ ] Run `python -m pytest -q tools/test_gen_montage.py tools/test_sd_media.py`: FAIL.
- [ ] Implement: a frame size `(W, H)` threaded through `shot_filter`, the detail shot, `end_filter`
  (logo width and border scaled by `W / 320`) and the cartoon frames; default `(320, 240)` leaves
  today's output byte-identical.
- [ ] Tests pass; run both forms on the real photos in the main checkout, open one frame of each,
  check `montage.bin` is unchanged (same SHA-256 as before). Commit
  `feat(tools): the montage at 480x272 for the Pokédeck`.

### Task A2: the sound through the black deck's player

**Files:** Create `src/util/pokedeck/halflevel.{h,cpp}`, `src/pokedeck/audio/sink_ns4168.cpp`;
Delete `src/pokedeck/audio/speaker.{h,cpp}`; Modify `platformio.ini` (env pokedeck),
`src/pokedeck/ui/opening.cpp`; Test `test/test_halflevel/test_halflevel.cpp`.

**Interfaces:**
- `namespace halflevel { void stereo(const int16_t* mono, size_t n, int16_t* out2n); }`
- Implements `black/audio/sink.h` (`open`, `write`, `close`, `warm`), `GREETING_VOLUME = 100`,
  `FINALE_VOLUME = 100`. I2S pins and DMA as `speaker.cpp` today.

- [ ] Test first:
```cpp
void test_half_on_both_channels() {
    const int16_t in[3] = {32767, -32768, 3};
    int16_t out[6];
    halflevel::stereo(in, 3, out);
    const int16_t want[6] = {16383, 16383, -16384, -16384, 1, 1};
    TEST_ASSERT_EQUAL_INT16_ARRAY(want, out, 6);
}
```
- [ ] `powershell -ExecutionPolicy Bypass -File tools/run_tests.ps1 test_halflevel`: FAIL, then
  implement, PASS.
- [ ] The sink; add `+<black/audio/greeting.cpp> +<util/black/sndroster.cpp>
  +<util/black/loudness.cpp> +<util/black/howl.cpp>` to the filter, and the env's
  `pre:tools/greeting_clip.py` and `board_build.embed_files = data/greeting_default.pcm` (greeting.cpp
  links to it). `warm()` returns false at first (no wake wait). `opening.cpp` plays through
  `greeting::` (`playIntro`, `introStartedAt`, `choose` + `play`).
- [ ] `pio run -e pokedeck` and `-e s3` succeed. Commit
  `refactor(pokedeck): sound through the black deck's player, at half level`.

### Task A3: files preloaded from the card, then freed

**Files:** Modify `src/pokedeck/media/blobs.cpp`, `src/pokedeck/media/sdcard.h`; Create
`src/pokedeck/media/blobs.h`.

**Interfaces:** `namespace media { bool preload(const char* name); void forget(const char* name); }`
(beside `black/core/media.h`'s `get`). `MAX_KEPT = 20`. `forget` frees one file; fonts are never
forgotten.

- [ ] Implement; `preload` of a missing file logs `[media] <name>: not on the card` and returns false.
- [ ] Build; commit `feat(pokedeck): the opening's files read ahead and freed after it`.

### Task A4: the opening, the terminal and the montage

**Files:** Modify `src/pokedeck/ui/opening.{h,cpp}`, `src/pokedeck/main.cpp`, `platformio.ini`;
Create `src/pokedeck/ui/bootpick.{h,cpp}`.

**Interfaces:**
- `bootpick::Plan { intropick::Opening opening; }; bootpick::Plan bootpick::choose();` — the black
  deck's `pickOpening` + `pickSounds` (black/main.cpp:180-233; NVS `boot` keys unchanged), then
  preloads that plan's files. In PR A the drives are not offered
  (`intropick::video`), PR B switches to `intropick::pick`.
- `opening::play(const bootpick::Plan&, bool screen, bool (*online)());`
- Reused unchanged: `black/ui/bootterm`, `util/black/bios`, `util/black/termblend`,
  `util/black/introclock`, `black/ui/montage`, `util/black/bootanim`.

- [ ] The video: today's `frames()` with the terminal blended into each decoded block as
  `black/ui/intro.cpp` does (`renderTerm`, `termblend`); after the clip, hold the last frame at 5 fps
  until `online()`, feeding the watchdog.
- [ ] The montage, as `black/ui/bootscene.cpp` runs it without a drive: wait for `online()` and the
  chime (`CHIME_WAIT_MS = 3000`), opener on the first frame when `bootanim::openerFits`, finale at
  `bootanim::finaleStartFrame`, `montage_wide.bin` else `montage.bin` centred; wait for the sound to
  end; `media::forget` everything preloaded; `sdcard::end()` before the montage starts.
- [ ] `pio run -e pokedeck`, all host and tool tests pass. Commit
  `feat(pokedeck): the boot terminal, the montage and the Honda logo after the videos`.
- [ ] README, ARCHITECTURE ("Pokédeck"), CHANGELOG; `esp32-reviewer`; copy the card
  (`python tools/sd_media.py <drive>`, João's reader), flash on his word, read the log for
  `[greeting]`, `[intro]`, heap `min`, Spotify login; he approves look and sound. PR A.

---

## PR B: the two drives

### Task B1: the car 1.5x

**Files:** Create `tools/pixelscale.py`, `tools/test_pixelscale.py`; Modify `tools/gen_car_sprite.py`,
`tools/gen_mcqueen_sprite.py`; Create `src/pokedeck/ui/car_sprite_wide.inc` (generated, committed).

**Interfaces:** `pixelscale.up15(grid: list[list]) -> list[list]` (Scale3x, then every second pixel;
`len` is `ceil(h*3/2)`, rows `ceil(w*3/2)`); `gen_car_sprite.py --wide` writes the 300x99 `.inc`;
`gen_mcqueen_sprite.py --wide` writes `data/mcqueen_wide.bin` ("CAR1", anchors x1.5 rounded);
`sd_media.WIDE` gains it.

- [ ] Tests first:
```python
def test_up15_size_and_no_new_values():
    g = [[0, 1], [1, 0]]
    o = ps.up15(g)
    assert (len(o), len(o[0])) == (3, 3) and {v for r in o for v in r} <= {0, 1}

def test_wide_car_is_300_by_99():
    px = car.wide_pixels()
    assert (len(px), len(px[0])) == (99, 300)
```
- [ ] FAIL, implement, PASS; render both PNGs (`--png`) and send them to João. Commit
  `feat(tools): the drive's cars 1.5 times larger`.

### Task B2: the wide scene's geometry

**Files:** Create `src/util/pokedeck/drivescene.{h,cpp}`; Test `test/test_drivescene/`.

**Interfaces:** `namespace drivescene`: `W=480, H=272, SKY_H=104, STRIP_H=24, GROUND_Y=246,
CAR_W=300, CAR_H=99, START_X=-302, CRUISE_X=90, END_X=490, SWAY_PX=9, BRAKE_PX=60`;
`int cruiseX(uint32_t t); int carX(uint32_t t, uint32_t tExit); int brakeX(int xc, uint32_t u);`
Timings come from `bootanim`.

- [ ] Tests first:
```cpp
void test_car_enters_cruises_leaves() {
    TEST_ASSERT_EQUAL(drivescene::START_X, drivescene::carX(0, bootanim::NO_EXIT));
    TEST_ASSERT_EQUAL(drivescene::CRUISE_X, drivescene::carX(bootanim::ENTER_MS, bootanim::NO_EXIT));
    TEST_ASSERT_EQUAL(drivescene::END_X, drivescene::carX(6000 + bootanim::EXIT_MS, 6000));
}
void test_strips_tile_the_ground() { TEST_ASSERT_EQUAL(0, (drivescene::H - drivescene::SKY_H) % drivescene::STRIP_H); }
void test_brake_rolls_and_stops() {
    TEST_ASSERT_EQUAL(100, drivescene::brakeX(100, 0));
    TEST_ASSERT_EQUAL(100 + drivescene::BRAKE_PX, drivescene::brakeX(100, bootanim::BRAKE_MS));
}
```
- [ ] FAIL, implement, PASS. Commit `feat(pokedeck): the drive's geometry at 480x272`.

### Task B3: the drive

**Files:** Create `src/pokedeck/ui/bootscene.{h,cpp}`, `src/pokedeck/ui/carlook.{h,cpp}`; Modify
`opening.cpp`, `bootpick.cpp`, `platformio.ini`.

**Interfaces:** `bootscene::run(const Opts&, bool (*online)());` — blocks, feeding the watchdog, and
ends with PR A's montage. `Opts { carlook::Look car; bool drive; }`.

- [ ] Copy `black/ui/bootscene.cpp`; geometry from `drivescene` (scenery keeps its heights, 32 px
  lower; car-relative sizes x1.5: wheel diameter 43, halo, beam, light pool); strips render into the
  existing strip sprite and go to the frame with `canvas::blit`, one `canvas::present()` per frame;
  the brake uses `backlight::fadeOut`.
- [ ] `bootpick` offers all four openings; `-D INTRO_FORCE` and `-D SOUND_FORCE` work.
- [ ] Build, tests, `esp32-reviewer`; on the board force each opening once; `[bootscene]` reports at
  least 20 fps in the drive; heap `min` and Spotify login noted; João approves. Docs. PR B.
