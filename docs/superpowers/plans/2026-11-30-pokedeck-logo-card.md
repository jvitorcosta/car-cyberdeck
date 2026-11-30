# Pokédeck Opening Without the Montage, Dark Logo Card Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The Pokédeck's opening drops the car pictures and ends in a black logo card with red art, keeping every sound.

**Architecture:** `tools/gen_montage.py` renders the end card dark and can build it alone (`data/logo_wide.bin`, MTG1). The Pokédeck plays that file after the video, with the card's timing in a pure module so it can stay lit while the logo sound runs.

**Tech Stack:** Python + ffmpeg (tools), C++17 on ESP32-S3 (PlatformIO env `pokedeck`), Unity host tests.

**Spec:** `docs/superpowers/specs/2026-11-30-two-intros-design.md` (step 1 of its order of work)

## Global Constraints

- Logo card: black background, art and frame `0xE2001A`; fades from black and to black; the montage fades to black into it.
- Order: video, hold until WiFi, WiFi chime, montage start sound over the held frame, logo card with the logo sound, lit until the sound is about over.
- Without a video: greeting, then logo card. Without a card file: the sounds still play.
- All sound stays at half level through the existing sink; any montage start roster sound is allowed.
- Media with the owner's art stay git-ignored; never commit anything under `data/`.
- Never flash without the owner asking in the session; only `COM11` (SER=44:BD:8D:7A:5E:88), black deck off USB.
- `src/` stays `-Werror` clean. Black and yellow firmware are not changed.

## Review Focus

- A logo sound longer than the card: the card must stay lit, and the opening must not end or free the samples before the sound does.
- A logo sound shorter than the card, or none: the card plays at its own length.
- `logo_wide.bin` missing or corrupt on the card: the opening still ends and the deck reaches music.
- A logo art that is opaque dark-on-white rather than transparent: still red on black, no red rectangle.
- The video missing: greeting then logo, no stale frame around either.

---

### Task 1: The dark end card and the logo-only build

**Files:**
- Modify: `tools/gen_montage.py`
- Test: `tools/test_gen_montage.py`

**Interfaces:**
- Produces: `gm.END_BG = "black"`, `gm.logo_path() -> str` (`data/logo_wide.bin`), CLI `python tools/gen_montage.py <folder> --logo` writing the end card alone at `WIDE_SIZE`, MTG1 at `FPS`; exits non-zero without `honda-logo.png`.

- [ ] **Step 1: Write the failing tests** (class `DarkCard`)

```python
def test_end_card_is_red_on_black(self):
    f = gm.end_filter(100, 40, 0, 0)
    self.assertIn("negate", f)            # the art becomes a mask, so opaque art works too
    self.assertIn("colorchannelmixer", f)
    self.assertNotIn("color=white:s=320x240", f)
    self.assertNotIn(":color=white", f)   # both fades are to and from black
    self.assertIn("color=%s" % gm.END_RED, f)   # the frame

def test_the_montage_fades_into_black(self):
    self.assertEqual(gm.END_BG, "black")

def test_logo_only_output(self):
    self.assertEqual(os.path.basename(gm.logo_path()), "logo_wide.bin")

def test_logo_only_needs_the_art(self):
    with self.assertRaises(SystemExit):
        gm.build_logo(tempfile.mkdtemp())
```

- [ ] **Step 2:** `python -m pytest -q tools/test_gen_montage.py` → the four new tests FAIL; update `EndCard.test_caption_in_red_under_a_raised_logo`'s red count only if the new graph changes it.
- [ ] **Step 3:** Rework `end_filter` (same signature): flatten the art on white, grey, `negate`, scale as today, `colorchannelmixer` so full strokes are `END_RED` and the rest black (normalise the art's near-black to full), pad onto a black `size` frame, then the red `drawbox`, fades without `color=white`. `end_card` feeds only the art. The photo and cartoon montages fade to `END_BG`. Add `build_logo(photos) -> list[bytes]`, `logo_path()` and `--logo`.
- [ ] **Step 4:** `python -m pytest -q tools/test_gen_montage.py` → PASS.
- [ ] **Step 5:** `python tools/gen_montage.py D:\dev\projects\spotify-pokemon-deck\montage-photos\cartoon2d --logo`, move the output to `.pio/montage/logo_wide.bin`, extract its middle frame and look at it → red art, black ground, as the approved preview.
- [ ] **Step 6:** Commit `feat(tools): a black logo card with red art, buildable on its own`.

### Task 2: The card's timing

**Files:**
- Create: `src/util/pokedeck/logocard.h`, `src/util/pokedeck/logocard.cpp`
- Test: `test/test_logocard/test_main.cpp`

**Interfaces:**
- Produces: `int logocard::frame(uint32_t ms, int fps, int count, uint32_t soundMs, int tail = logocard::TAIL)`; `constexpr int logocard::TAIL = 5` (the fade-out, `END_OUT`). Returns the frame to show `ms` after the card starts, `count` when over. The last lit frame (`count - tail - 1`) holds until the sound has `tail` frames left. `count <= 0` or `fps <= 0` returns `count > 0 ? count : 0`.

- [ ] **Step 1: Write the failing tests**

```cpp
// fps 10, 25 frames, tail 5
void a_long_sound_holds_the_lit_frame() {      // sound 3800 ms
    TEST_ASSERT_EQUAL(0, logocard::frame(0, 10, 25, 3800));
    TEST_ASSERT_EQUAL(19, logocard::frame(1900, 10, 25, 3800));
    TEST_ASSERT_EQUAL(19, logocard::frame(3299, 10, 25, 3800));
    TEST_ASSERT_EQUAL(20, logocard::frame(3300, 10, 25, 3800));
    TEST_ASSERT_EQUAL(24, logocard::frame(3799, 10, 25, 3800));
    TEST_ASSERT_EQUAL(25, logocard::frame(3800, 10, 25, 3800));
}
void a_short_or_no_sound_plays_the_card_as_it_is() {   // sound 1000 and 0
    TEST_ASSERT_EQUAL(20, logocard::frame(2000, 10, 25, 1000));
    TEST_ASSERT_EQUAL(25, logocard::frame(2500, 10, 25, 0));
}
void nothing_to_show() {
    TEST_ASSERT_EQUAL(0, logocard::frame(100, 10, 0, 500));
    TEST_ASSERT_EQUAL(25, logocard::frame(0, 0, 25, 500));
}
void a_tiny_card_still_ends() {   // fewer frames than the tail
    TEST_ASSERT_EQUAL(0, logocard::frame(0, 10, 3, 0));
    TEST_ASSERT_EQUAL(3, logocard::frame(1000, 10, 3, 0));
}
```

- [ ] **Step 2:** `powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_tests.ps1 test_logocard` → FAIL (no module).
- [ ] **Step 3:** Implement; `tail` is clamped to `count - 1`.
- [ ] **Step 4:** Same command → PASS.
- [ ] **Step 5:** Commit `feat(pokedeck): the logo card holds while its sound plays`.

### Task 3: The opening plays the card

**Files:**
- Modify: `src/pokedeck/ui/opening.cpp`, `src/pokedeck/ui/opening.h`, `src/pokedeck/ui/bootpick.cpp`, `src/pokedeck/ui/bootpick.h`, `platformio.ini` (env `pokedeck` source filter)

**Interfaces:**
- Consumes: `logocard::frame` (Task 2), `logo_wide.bin` (Task 1), `greeting::playOpener/playFinale/finaleMs/playing`.
- Produces: `bootpick::logoFile()` (`"logo_wide.bin"` when read, else null) replacing `montageFile()`.

- [ ] **Step 1:** `bootpick`: read `logo_wide.bin` instead of the montage; drop `drive.snd` from the reads until the drives; pick the start sound from its whole roster; `pickSounds` no longer parses pictures.
- [ ] **Step 2:** `opening`: `montageScene` becomes `logoScene`: cue the start sound and wait for it with the last video frame left on the panel; then cue the logo sound and show frames by `logocard::frame(millis() - t0, fps, count, greeting::finaleMs())` after clearing the panel to black. With no file, log `[logo] none on the card` and still play both sounds. The final `waitSound()` stays before anything is freed. Log `[logo] N of M frames in T ms`.
- [ ] **Step 3:** Remove `util/black/bootanim.cpp` from the env's filter if nothing references it.
- [ ] **Step 4:** `pio run -e pokedeck` → SUCCESS; `tools/run_tests.ps1` → `fail=0`.
- [ ] **Step 5:** Commit `feat(pokedeck): the opening ends in the logo card, without the montage`.

### Task 4: The card copy and the docs

**Files:**
- Modify: `tools/sd_media.py`, `tools/test_sd_media.py`, `.gitignore`, `README.md`, `docs/ARCHITECTURE.md`, `CHANGELOG.md`

**Interfaces:**
- Consumes: `logo_wide.bin` (Task 1).

- [ ] **Step 1:** Change `test_sd_media.py`: `assertIn("logo_wide.bin", sd_media.WIDE)`, `assertEqual(sd_media.MAGICS["logo_wide.bin"], b"MTG1")`, `assertNotIn("montage_wide.bin", sd_media.WIDE)`. Run → FAIL.
- [ ] **Step 2:** `sd_media.py` copies `logo_wide.bin` in place of `montage_wide.bin`; `.gitignore` lists `data/logo_wide.bin`. Run → PASS.
- [ ] **Step 3:** README's media table, ARCHITECTURE's "The boot opening" paragraph and the CHANGELOG's Pokédeck entry say the above.
- [ ] **Step 4:** `python -m pytest -q tools` → all pass.
- [ ] **Step 5:** Commit `docs: the Pokédeck's opening ends in the logo card`.

### After the tasks (needs the owner)

Copy `logo_wide.bin` into the card's `cardeck/`, flash `pokedeck` on his word, capture the boot (`[logo]`, `[greeting]` lines, no reset) and have him watch and listen.
