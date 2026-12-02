#pragma once
#include <cstdint>
// The S3's boot opening, picked at random each boot (spec 2026-10-19-random-intro): the kiss
// video, the pixel Honda's night drive, the pixel McQueen's or Max Verstappen's F1 intro video. Never last boot's (kept in NVS by
// main.cpp) and never one whose files the build lacks; the Honda is always there. PURE, host-tested.
namespace intropick {
enum Opening : uint8_t { KISS = 0, HONDA = 1, MCQUEEN = 2, MAX = 3, COUNT = 4 };
enum Greeting : uint8_t { NONE = 0, MAIN = 1, ALT = 2 };   // data/greeting.pcm, greeting_alt.pcm

// last: the previous boot's opening (anything out of range = none).
Opening pick(uint32_t rnd, int last, bool haveKiss, bool haveMcQueen, bool haveMax);
Greeting greetingFor(Opening o);   // the videos (kiss, max): none (each has its sound)
bool isVideo(Opening o);           // kiss, max: the Pokédeck's ui/opening plays it, then the montage
// A video for a deck without the drives (the Pokédeck): KISS or MAX, not last boot's while both are
// there; -1 when it has neither.
int video(uint32_t rnd, int last, bool haveKiss, bool haveMax);
const char* name(Opening o);       // "kiss", "honda", "mcqueen", "max" (logs, INTRO_FORCE)
int parse(const char* s);          // name() back to an Opening; -1 otherwise
int forced(int f, bool haveKiss, bool haveMcQueen, bool haveMax);   // f if available, else -1
}
