#pragma once
// This boot's opening and sounds, as the black deck picks them (black/main.cpp: never last boot's,
// kept in NVS "boot"), and their files read from the card into PSRAM (pokedeck/media/blobs).
namespace bootpick {
struct Plan {
    int opening;         // intropick::KISS or MAX; -1: the card has no video
    const char* video;   // its frames' file, as read; nullptr without one
};
// The card must be mounted: picks the video, then reads every file this boot's opening plays.
Plan choose();
// Picks the sounds from what was read. Call it once the card is unmounted: greeting:: looks its
// files up once, and would otherwise read from the card every sound it knows.
void pickSounds();
// The montage's file this boot (montage_wide.bin, else the black deck's montage.bin).
const char* montageFile();
// Frees them, once nothing plays or draws them. greeting:: must not be used afterwards.
void release();
}
