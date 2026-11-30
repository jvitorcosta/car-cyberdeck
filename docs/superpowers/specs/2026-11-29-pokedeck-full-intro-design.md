# The whole boot opening on the Pokédeck, full screen

2026-11-29

## Intent

Only the Pokédeck plays a boot opening. It plays everything the black deck's boot has today: the
openings, the montage, the Honda logo and their sounds. The black deck, on its way to being the OBD
Cockpit, drops them and gets to its screens at once.

## Goals

- The Pokédeck's boot is the black deck's of today (docs/ARCHITECTURE.md, "Boot opening", "Intro
  video", "Boot scene", "Boot sound rosters", "Sound timing"):
  - one of four openings each boot, never last boot's: the kiss video, the Max video, the Honda's
    night drive, McQueen's drive (only those whose files the card has; the Honda is always there)
  - the boot terminal typing over the video or in the drive's sky
  - the drive's greeting with the lights following its voice; the WiFi-connected chime; the montage
    start sound; the photo or cartoon montage; the Honda logo end card with its sound
  - the sound rosters, picked as today
  - it waits for WiFi where the black deck does (the drive keeps cruising, a video holds its last
    frame)
- All of it uses the whole 480x272 panel: no 320x240 scene centred in black borders.
- The sounds play at the level approved on this speaker: 6 dB under the black deck's digital level.
- The black deck boots straight into its screens: no opening, no boot sound, no WiFi wait. It still
  joins WiFi in the background (the cameras' GPS and the other decks need it).

## Non-goals

- New openings, new art or new sounds.
- Changing the yellow deck.
- Removing the black deck's music, update screen, camera sounds or the phone remote's howl.
- Giving the two decks separate addresses: that comes when the black deck loses its music. Until
  then only one of them runs at a time, as today (docs/ARCHITECTURE.md, "Pokédeck").

## Anti-goals

- A car left without an opening between the two changes.
- Spotify failing to log in because the opening ate internal heap.
- A bad file on the card restarting the deck boot after boot.

## Constraints

- The Pokédeck: ESP32-S3, 4 MB flash (app slot 1.9 MB), 8 MB PSRAM, media on a FAT32 microSD card in
  `/cardeck`, an NS4168 I2S amplifier with no volume control, a 480x272 panel fed from a PSRAM frame
  (`pokedeck/board/canvas`; `pushImage` and `fillScreen` don't work on it).
- The SD mount holds internal heap that Spotify's TLS needs: the card is unmounted before the
  opening ends, and everything the opening plays is read into PSRAM and freed afterwards.
- The skips stay: no opening after a crash, a watchdog reset or the network task's self-heal restart.
- Media with the owner's photos and clips stay git-ignored; the repo is public.

## Approaches

**How it fills the panel** (the owner picked A):

- **A. Native 480x272.** The drive is redrawn for the wider screen and the montage rebuilt at that
  size. Most work; looks made for the panel.
- **B. The black deck's 320x240 scenes centred.** Little work; wastes a third of the screen, against
  the earlier whole-screen decision.

**The drive at 480x272** (the builder's call, A; the owner sees it before it merges):

- **A. A wider scene with a larger car.** The procedural layers (sky, trees, fence, road, lamps) are
  drawn at 480 wide with the extra height in the sky; the car sprite is regenerated about 1.5x larger
  from its source (the Honda's geometry in `tools/gen_car_sprite.py`, McQueen's PNG), wheels and
  light anchors with it. Crisp, more work.
- **B. Same car, wider scene.** Less work; the car looks small.
- **C. Scale the finished 320-wide picture 1.5x, cropping sky.** Uneven pixels.

**Sharing code with the black deck** (builder's call, A):

- **A. Share what is size-free** (`util/black/intropick`, `sndroster`, `soundpick`,
  `audio/greeting` behind its `audio/sink.h` interface, `core/media.h` over the card) **and move what
  depends on the screen** (`bootscene`, `bootterm`, `carlook`, `car_sprite`, and the car's positions
  and travel in `util/black/bootanim`, which are fixed to 320 wide) to the Pokédeck's own copies, as
  the music screens did; the black deck's are deleted with its opening.
- **B. One scene code parameterised for both sizes.** Pointless once the black deck drops it.

## Design

Two pull requests, in this order, so the car always has an opening.

**1. The Pokédeck gets the whole opening.**

- Sound: an `audiosink` for the NS4168 (no codec; the amplifier needs no wake wait unless a test on
  the board shows clipped starts), replacing `pokedeck/audio/speaker`. The half level lives in one
  place and covers every clip.
- Files: `tools/sd_media.py` already copies the black deck's media. It also copies the new wide
  montage. The chime the black deck has built in for when there is no `greeting.pcm`
  (`greeting_default.pcm`) is built into the Pokédeck too. A missing file leaves out its part, as on
  the black deck.
- Montage: `tools/gen_montage.py --wide` builds `montage_wide.bin` (480x272) from the same photos or
  cartoon stills, the logo card included. Without it the deck shows the 320x240 `montage.bin`
  centred.
- Drive: the scene at 480x272 as above, into the frame, presented once per frame. Target 20 fps or
  more; the log reports the frame times as today.
- Boot terminal: over the video and in the drive's sky, same script, at a size readable on this panel.
- Order at boot: pick the opening and sounds, read their files, unmount the card, play; WiFi and
  Spotify come up underneath. Then the music screen.

**2. The black deck drops it.** It merges only once the Pokédeck is in the car playing the opening
(the builder's call; the owner may bring it forward). Its boot goes straight to the screens and joins WiFi in the
background; the drawing code and the boot-only paths leave the `s3` build; the media partition's
list stays as it is (the card tool reads it). README, ARCHITECTURE and CHANGELOG follow.

## Checks

- Host tests for the new pure logic (the wide scene's geometry) and `tools/` tests for `--wide`.
- On the board: each of the four openings forced once (`INTRO_FORCE`), the sounds heard clean, the
  `[bootscene]` frame times, Spotify logging in afterwards, the heap's `min`.
- The owner approves the look and sound on the board before each merge.

## Left to the builder

Exact geometry of the wide scene, task layout and priorities, how PSRAM files are cached and freed,
and whether the first pull request lands as one or as videos-and-montage first, then the drives.
