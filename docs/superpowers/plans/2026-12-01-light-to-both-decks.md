# Light Colour to Both Decks Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A colour change on the yellow deck reaches the Pokédeck and the black deck.

**Architecture:** The black deck takes its own mDNS name and hotspot address. The yellow deck keeps one address record per deck and sends the link check to both, from the same task, one request at a time.

**Tech Stack:** C++17 on ESP32 / ESP32-S3 (PlatformIO envs `ledpanel`, `s3`), Unity host tests, Python tools.

**Spec:** `docs/superpowers/specs/2026-12-01-two-deck-addresses-design.md`

## Global Constraints

- Black deck: `cardeck-cockpit.local`, hotspot `172.20.10.13`, update port 3232. Pokédeck: `cardeck.local`, `172.20.10.10`, port 3233, firmware unchanged.
- The black deck gets only `GET /link?light=N`, signed as today.
- Link checks: at once on a light change, else every 5000 ms; the black deck's every 20000 ms after 3 misses in a row.
- One request at a time on the yellow deck, through `deckGet`'s heap gate (its heap is ~37 KB). No TLS, no new task.
- `src/` stays `-Werror` clean. Never flash without the owner asking in the session.

## Review Focus

- A saved address from before the change (NVS "deck"/"addr", the black deck's) must not be used for the main deck: it still answers `/link` there.
- Black deck absent (home, car without it): music mode's keep-alive must not fall behind its 30 s, and no watchdog reset.
- Main deck absent, black present: the GPS tag still shows the black deck's GPS; the DECK tag shows no link.
- Low heap: both asks wait, and neither counts as a miss.
- Fast colour stepping on the pad: requests don't queue up; the last colour wins.

---

### Task 1: The ask's pace, and GPS messages without the main link

**Files:**
- Modify: `src/util/common/decklink.{h,cpp}`
- Test: `test/test_decklink/test_decklink.cpp`

**Interfaces:**
- Produces: `uint32_t decklink::nextCheckMs(int missesInRow, bool second)`; `constexpr uint32_t SECOND_AWAY_MS = 20000; constexpr int AWAY_MISSES = 3;`. `Tracker::update` reports a GPS change whenever `g` isn't `Unknown`, linked or not.

- [ ] **Step 1: Failing tests**

```cpp
void test_next_check_pace() {
    TEST_ASSERT_EQUAL_UINT32(5000, nextCheckMs(0, false));
    TEST_ASSERT_EQUAL_UINT32(5000, nextCheckMs(9, false));   // the main deck keeps its pace
    TEST_ASSERT_EQUAL_UINT32(5000, nextCheckMs(2, true));
    TEST_ASSERT_EQUAL_UINT32(20000, nextCheckMs(3, true));
}
void test_tracker_gps_without_main_link() {
    Tracker t;
    TEST_ASSERT_NULL(t.update(false, Gps::Fix, 20000, 0));
    TEST_ASSERT_EQUAL_STRING(NOFIX_MSG, t.update(false, Gps::NoFix, 21000, 0));
}
```

- [ ] **Step 2:** `powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_tests.ps1 test_decklink` — Expected: FAIL (`nextCheckMs` undeclared).
- [ ] **Step 3:** Implement; drop the `!isLinked ||` from `Tracker::update`; fix the header's comments and any older test that expected the suppression.
- [ ] **Step 4:** Same command — Expected: PASS.
- [ ] **Step 5: Commit** `feat(link): the second deck's pace, GPS messages on their own`

### Task 2: The black deck's own name and address

**Files:**
- Modify: `src/common/net/remote_config.h` (`COCKPIT_MDNS_NAME "cardeck-cockpit"`, `COCKPIT_HOTSPOT_OCTET 13`, `COCKPIT_ADDR "172.20.10.13"`; rewrite the comments that say the black deck is `cardeck`), `src/common/net/wifi.cpp` (the default branch takes `COCKPIT_HOTSPOT_OCTET`), `src/black/net/remote.cpp` (MDNS name and log), `src/black/main.cpp` (`ota::begin`), `src/black/net/remote.h`, `platformio.ini` (`s3_ota` `upload_port`), `tools/cameras.py` (default host and help), `include/config.example.h` (comments)
- Test: `tools/test_cameras.py` (create it if `tools/` has no camera test)

- [ ] **Step 1: Failing test** in `tools/test_cameras.py`: with `CARDECK_HOST` unset, the parsed default `--host` is `cardeck-cockpit.local` (expose the parser as a function if it isn't one).
- [ ] **Step 2:** `python -m pytest -q tools/test_cameras.py` — Expected: FAIL.
- [ ] **Step 3:** Make the changes above.
- [ ] **Step 4:** Same command, then `pio run -e s3 -e pokedeck` — Expected: PASS, two SUCCESS.
- [ ] **Step 5: Commit** `feat(black): the black deck's own name and hotspot address`

### Task 3: The yellow deck asks both

**Files:**
- Modify: `src/yellow/ledpanel.cpp` (address keeping, `deckGet`, `linkGet`, `deckSearch`, `linkTick`, the `BLACK DECK` messages and comments), `test/test_termfont/test_termfont.cpp` (the message's text), `src/util/yellow/deckaddr.h` (comments)

**Interfaces:**
- Consumes: Task 1's `nextCheckMs`, Task 2's `COCKPIT_*`, `keepalive::due(state, true, now, light)`.
- Produces: `struct Peer { const char* name; const char* fixed; const char* key; deckaddr::Keep keep; ... }` with `mainDeck` (`DECK_MDNS_NAME`, `BLACK_DECK_ADDR`, key `"main"`) and `cockpit` (`COCKPIT_MDNS_NAME`, `COCKPIT_ADDR`, key `"cockpit"`); `deckHost(Peer&, ...)`, `deckGet(Peer&, ...)`.

No new pure logic beyond Task 1's: the gate is the build, the host tests and the boards.

- [ ] **Step 1:** Move the file-level address state (`deckAddr`, `lookedUpAt`, `lookedUp`, `savedRead`) into `Peer`; NVS namespace `"deck"`, keys `"main"` and `"cockpit"` (the old `"addr"` is not read). Logs name the deck.
- [ ] **Step 2:** `linkGet` runs once per peer, each with its own `keepalive::State` and miss count: due by `keepalive::due` (so a light change asks at once), `nextAt = now + decklink::nextCheckMs(misses, isCockpit)`; `LOW_HEAP` and `NOT_SIGNED` are not misses. The main deck's answer sets `deckHeardAt`; the cockpit's sets `cockpitHeardAt` and, on 200, `deckGps`. Music, karaoke and playlists use `mainDeck` only. Ask `watchdog::feed()` between the two.
- [ ] **Step 3:** `linkTick`: `g = decklink::shown(decklink::linked(cockpitHeardAt, now), deckGps)`; the DECK tag stays the main deck's. Rename `BLACK DECK` to `MAIN DECK` in the three messages, their comments and the font test.
- [ ] **Step 4:** `powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_tests.ps1`, `python -m pytest -q tools`, `pio run -e ledpanel -e s3 -e pokedeck -e obddeck` — Expected: all pass, four SUCCESS. `python tools/check_flash.py .pio/build/ledpanel/firmware.bin 0x1E0000` — Expected: under 97 %.
- [ ] **Step 5: Commit** `fix(yellow): send the light's colour to both decks`

### Task 4: Documentation, review, boards

**Files:**
- Modify: `README.md` (the address table, phone remote, update-over-WiFi), `docs/ARCHITECTURE.md` (remote, yellow deck, addresses), `CHANGELOG.md`, `.claude/skills/esp32-dev/references/envs-partitions.md` (`s3_ota`)

- [ ] **Step 1:** Update them; `git grep -n 'cardeck.local' -- README.md docs/ARCHITECTURE.md tools platformio.ini` — every remaining hit means the main deck. Commit `docs: two deck addresses`.
- [ ] **Step 2:** `esp32-reviewer` on the branch; fix what it finds.
- [ ] **Step 3 (only when the owner asks):** `pio device list`, then black: `pio run -e s3 -t upload --upload-port COM12` (check `data/sukiride.bin` starts `SKR` first); yellow: `pio run -e ledpanel -t upload --upload-port <the CH340 port>`.
- [ ] **Step 4:** Capture the three decks for 90 s. Expected: the yellow deck logs both decks found at different addresses; no restart; report its heap minimum.
- [ ] **Step 5:** The owner changes the colour (Ride on the black deck), then music mode with the black deck off. Then the pull request.
