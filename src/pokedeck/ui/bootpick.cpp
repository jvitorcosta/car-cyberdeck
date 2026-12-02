// The boot opening and sound picks (once black/main.cpp's pickOpening and pickSounds), for the card's files (bootpick.h).
#include "bootpick.h"
#include <Arduino.h>
#include <Preferences.h>
#include "../media/blobs.h"
#include "../media/sdcard.h"
#include "../../common/core/watchdog.h"
#include "../../black/audio/greeting.h"
#include "../../util/black/intropick.h"
#include "../../util/black/soundpick.h"

namespace bootpick {
namespace {
// Everything an opening may read, besides its video: read when it's on the card, freed by release().
const char* const SOUNDS[] = {"greeting.pcm", "finale.pcm", "opener.pcm",
                              "opener.snd", "finale.snd", "connect.snd"};   // drive.snd: with the drives
const char* const LOGO = "logo_wide.bin";   // gen_montage.py --logo
const char* s_video = nullptr;      // the video's frames and sound, as read
const char* s_sound = nullptr;
const char* s_logo = nullptr;

void read(const char* name) {
    watchdog::feed();
    if (sdcard::has(name)) media::preload(name);
}

// A video: its full-screen frames when the card has them, else the black deck's; the sound is the
// same either way.
const char* framesOf(bool max) {
    const char* wide = max ? "max_wide.bin" : "intro_wide.bin";
    const char* plain = max ? "max.bin" : "intro.bin";
    return sdcard::has(wide) ? wide : sdcard::has(plain) ? plain : nullptr;
}

int pickVideo() {
    const bool kiss = framesOf(false), max = framesOf(true);
    Preferences p;
    p.begin("boot", false);
    const int last = p.getInt("last", -1);
    int o = -1;
#ifdef INTRO_FORCE
    o = intropick::forced(intropick::parse(INTRO_FORCE), kiss, false, max);
    if (o == intropick::HONDA) o = -1;   // no drives yet
#endif
    if (o < 0) o = intropick::video(esp_random(), last, kiss, max);
    if (o >= 0 && o != last) p.putInt("last", o);
    p.end();
    Serial.printf("[boot] opening: %s\n", o < 0 ? "none" : intropick::name(static_cast<intropick::Opening>(o)));
    return o;
}

}  // namespace

Plan choose() {
    const uint32_t t0 = millis();
    Plan plan{pickVideo(), nullptr};
    if (plan.opening >= 0) {
        const bool max = plan.opening == intropick::MAX;
        s_video = framesOf(max);
        s_sound = max ? "max.pcm" : "intro.pcm";
        read(s_video);
        read(s_sound);
        plan.video = s_video;
    }
    for (const char* name : SOUNDS) read(name);
    watchdog::feed();
    s_logo = media::preload(LOGO) ? LOGO : nullptr;
    Serial.printf("[boot] opening's files read in %lu ms\n", static_cast<unsigned long>(millis() - t0));
    return plan;
}

// The montage start, the logo and the WiFi chime, each from its whole roster.
void pickSounds() {
    using greeting::Slot;
    static const char* const KEYS[4] = {"drive", "opener", "finale", "connect"};
    Preferences p;
    p.begin("boot", false);
    int picked[4] = {-1, -1, -1, -1};
    const auto choose = [&](Slot s) {
        const int n = greeting::rosterCount(s);
        int i = soundpick::pick(esp_random(), p.getInt(KEYS[s], -1), n, nullptr);
#ifdef SOUND_FORCE
        const int f = soundpick::forced(SOUND_FORCE, KEYS[s], n);
        if (f >= 0) i = f;
#endif
        greeting::pick(s, i);
        if (i >= 0) p.putInt(KEYS[s], i);
        picked[s] = i;
    };
    choose(greeting::OPENER);
    choose(greeting::FINALE);
    choose(greeting::CONNECT);
    p.end();
    const auto label = [&](Slot s) {
        return !greeting::rosterCount(s) ? "file" : picked[s] < 0 ? "-" : greeting::rosterName(s, picked[s]);
    };
    Serial.printf("[boot] sounds: opener=%s finale=%s connect=%s\n", label(greeting::OPENER),
                  label(greeting::FINALE), label(greeting::CONNECT));
}

const char* logoFile() { return s_logo; }

void release() {
    if (s_video) media::forget(s_video);
    if (s_sound) media::forget(s_sound);
    if (s_logo) media::forget(s_logo);
    for (const char* name : SOUNDS) media::forget(name);
    s_video = s_sound = s_logo = nullptr;
}
}  // namespace bootpick
