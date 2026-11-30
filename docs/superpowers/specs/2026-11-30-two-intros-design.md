# Two intros: the montage on the black deck, videos on the Pokédeck

2026-11-30. Changes `2026-11-29-pokedeck-full-intro-design.md`: its "everything on the Pokédeck,
nothing on the black deck" is replaced by what is below. Its other constraints stand, except the
sound level: the owner found 6 dB under too quiet and chose the black deck's digital level again,
knowing the speaker distorted at it.

## Intent

Each of the two screen decks gets its own opening. The owner saw the Pokédeck's full opening on the
board, liked it, and wants it without the car pictures; the pictures stay as the black deck's opening.
The black deck becomes the OBD Cockpit, so nothing at its boot waits for the phone. He prefers dark
screens.

## What each deck does

| | Black deck | Pokédeck |
|---|---|---|
| Opening | the photo or cartoon montage, ending in the logo card | one video, the WiFi chime, the montage start sound, the logo card |
| Sound | none | all of it |
| Car pictures | yes | no |
| WiFi at boot | doesn't wait | waits, as today |
| After the opening | the OBD screens | music |
| Speed-camera alerts | move off, once the Pokédeck has them | move here |

**The logo card**, both decks: black background, the owner's "POWERED by HONDA" art and the thin
frame in red (`0xE2001A`). It fades in from black and out to black; the montage fades to black into
it.

**The Pokédeck's order:** the video with the boot terminal; its last frame held until WiFi is up;
the WiFi chime; the montage start sound, over that same frame; the logo card with the logo sound,
the card staying lit until the sound is about over. Without a video: the greeting, then the logo.
The montage start sound is any of its roster (it no longer has to fit before the logo sound).

**The black deck:** it always plays the montage and the logo card, silent; the videos, the night
drives and the boot sounds leave it. It joins WiFi in the background and boots onto the OBD screens
(the GAUGES switch on at boot). Camera alerts still speak, and its music stays, until their own
steps.

## Order of work

One pull request each, so the car always has an opening:

1. **Pokédeck:** no car pictures; the dark logo card.
2. **Black deck:** the silent montage with the dark card, no WiFi wait, the OBD screens. Needs the
   rebuilt `montage.bin` uploaded to it (`uploadmedia`).
3. **Speed-camera alerts to the Pokédeck**, then off the black deck. Getting a GPS position from the
   phone comes first: it hasn't worked on a deck yet.
4. **The night drives to the Pokédeck** (the Honda's and McQueen's), ending in the same logo card.

## Non-goals and anti-goals

- No new sounds or videos. No change to the yellow deck.
- Removing the black deck's music is not part of this.
- Never a car without camera alerts between step 3's two halves.

## Approaches

For the Pokédeck's logo card:

- **A. A logo-only file on the card (picked)**, built by `gen_montage.py`: small, the same player,
  the art stays git-ignored.
- **B. Play only the end of `montage_wide.bin`.** No new file, but the firmware has to know where
  the card starts, and 1 MB is read for 2.5 s of logo.
- **C. Draw the card in the firmware from built-in art.** No card file, but the art would be in a
  public repo.

## Checks

- Host tests for the card's timing; tool tests for the generator and the card copy.
- On the board: the owner sees and hears each deck's opening before its pull request merges.

## Left to the builder

File names, timing details, and what steps 2 to 4 look like inside (each gets its own plan).
