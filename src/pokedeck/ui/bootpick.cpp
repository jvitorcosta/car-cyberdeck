// pickOpening and pickSounds of black/main.cpp, for the card's files (bootpick.h).
#include "bootpick.h"
#include <Arduino.h>
#include <Preferences.h>
#include "../media/blobs.h"
#include "../media/sdcard.h"
#include "../../common/core/watchdog.h"
#include "../../black/audio/greeting.h"
#include "../../black/ui/montage.h"
#include "../../util/black/bootanim.h"
#include "../../util/black/intropick.h"
#include "../../util/black/soundpick.h"

namespace bootpick {
namespace {
// Everything an opening may read, besides its video: read when it's on the card, freed by release().
const char* const SOUNDS[] = {"greeting.pcm", "finale.pcm", "opener.pcm",
                              "drive.snd", "opener.snd", "finale.snd", "connect.snd"};
const char* s_video = nullptr;      // the video's frames and sound, as read
const char* s_sound = nullptr;
const char* s_montage = nullptr;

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

// The finale's frame in the parsed montage, as the scene computes it; -1 without a finale.
bool openerFits(uint32_t openerMs, uint32_t finaleMs) {
    const int at = finaleMs ? bootanim::finaleStartFrame(montage::count(), montage::fps(), finaleMs,
                                                         bootanim::SOUND_LEAD_MS)
                            : -1;
    return bootanim::openerFits(at, montage::fps(), openerMs);
}

// The montage start (among the clips that end before the logo's), the logo and the WiFi chime.
void pickRosters() {
    using greeting::Slot;
    static const char* const KEYS[4] = {"drive", "opener", "finale", "connect"};
    Preferences p;
    p.begin("boot", false);
    int picked[4] = {-1, -1, -1, -1};
    const auto choose = [&](Slot s, const bool* ok) {
        const int n = greeting::rosterCount(s);
        int i = soundpick::pick(esp_random(), p.getInt(KEYS[s], -1), n, ok);
#ifdef SOUND_FORCE
        const int f = soundpick::forced(SOUND_FORCE, KEYS[s], n);
        if (f >= 0) i = f;
#endif
        greeting::pick(s, i);
        if (i >= 0) p.putInt(KEYS[s], i);
        picked[s] = i;
    };
    choose(greeting::FINALE, nullptr);   // first: the opener must end before it
    bool fits[soundpick::MAX];
    const int openers = greeting::rosterCount(greeting::OPENER);
    for (int i = 0; i < openers && i < soundpick::MAX; ++i)
        fits[i] = openerFits(greeting::rosterMs(greeting::OPENER, i), greeting::finaleMs());
    choose(greeting::OPENER, fits);
    choose(greeting::CONNECT, nullptr);
    p.end();
    const auto label = [&](Slot s) {
        return !greeting::rosterCount(s) ? "file" : picked[s] < 0 ? "-" : greeting::rosterName(s, picked[s]);
    };
    Serial.printf("[boot] sounds: opener=%s finale=%s connect=%s\n", label(greeting::OPENER),
                  label(greeting::FINALE), label(greeting::CONNECT));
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
    s_montage = sdcard::has("montage_wide.bin") ? "montage_wide.bin" : "montage.bin";
    read(s_montage);
    Serial.printf("[boot] opening's files read in %lu ms\n", static_cast<unsigned long>(millis() - t0));
    return plan;
}

void pickSounds() {
    const media::Blob photos = s_montage ? media::get(s_montage) : media::Blob{nullptr, 0};
    montage::parse(photos.data, photos.size);
    pickRosters();
    montage::parse(nullptr, 0);
}

const char* montageFile() { return s_montage; }

void release() {
    montage::parse(nullptr, 0);
    if (s_video) media::forget(s_video);
    if (s_sound) media::forget(s_sound);
    if (s_montage) media::forget(s_montage);
    for (const char* name : SOUNDS) media::forget(name);
    s_video = s_sound = s_montage = nullptr;
}
}  // namespace bootpick
