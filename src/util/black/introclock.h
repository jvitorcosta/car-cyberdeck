#pragma once
#include <cstdint>
// A boot clip plays by the clock (the Pokédeck's intro video, the black deck's montage): frame i is due at i * 1000 / fps, so a
// slow decode skips frames instead of slowing the clip down. PURE, host-tested.
namespace introclock {
// The frame to show `ms` after the start; == count once the clip is over (also for no clip).
inline int frameAt(uint32_t ms, int fps, int count) {
    if (count <= 0 || fps <= 0) return count > 0 ? count : 0;   // nothing to play: done
    const uint32_t i = (uint32_t)((uint64_t)ms * (uint32_t)fps / 1000u);
    return i >= (uint32_t)count ? count : (int)i;
}
// How long a clip of `count` frames at `fps` plays, at most maxMs (a bad header can't hold the
// boot for hours); 0 when there is nothing to play.
inline uint32_t lengthMs(int count, int fps, uint32_t maxMs) {
    if (count <= 0 || fps <= 0) return 0;
    const uint64_t ms = (uint64_t)count * 1000u / (uint32_t)fps;
    return ms > maxMs ? maxMs : (uint32_t)ms;
}
// The longest frame 0 waits for the video's sound (out ~0.45 s after the cue: a 48 kHz clip always
// starts the audio path cold).
constexpr uint32_t SOUND_WAIT_MS = 800;
// The video's clock at `now`: ms since its sound's first sample (soundAt, millis(); 0 = not yet,
// one before t0 is an older clip's), so the lips match the voice; 0 (frame 0) until it starts. A
// sound that hasn't started SOUND_WAIT_MS after t0, or a silent video, runs from t0 instead.
inline uint32_t elapsed(uint32_t now, uint32_t t0, uint32_t soundAt, bool hasSound) {
    if (!hasSound) return now - t0;
    // Signed differences, so a wrap of millis() between t0, soundAt and now reads as it should.
    if (soundAt != 0 && static_cast<int32_t>(soundAt - t0) >= 0)
        return static_cast<int32_t>(now - soundAt) > 0 ? now - soundAt : 0;
    return now - t0 > SOUND_WAIT_MS ? now - t0 - SOUND_WAIT_MS : 0;
}
}
