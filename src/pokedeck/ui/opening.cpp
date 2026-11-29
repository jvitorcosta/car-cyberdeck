#include "opening.h"
#include <Arduino.h>
#include <new>
#include <esp_heap_caps.h>
#include <FS.h>
using fs::File;   // JPEGDEC.h names the global File, which this core's FS.h may not export
#include <JPEGDEC.h>
#include "term.h"
#include "../board/panelgfx.h"
#include "../media/blobs.h"
#include "../../common/core/watchdog.h"
#include "../../black/audio/greeting.h"
#include "../../black/ui/montage.h"
#include "../../util/black/bootanim.h"
#include "../../util/black/introclock.h"
#include "../../util/black/intropick.h"
#include "../../util/black/termblend.h"

namespace opening {
namespace {
constexpr uint32_t HOLD_MS = 200;          // the held frame's redraw, for its terminal
constexpr uint32_t CHIME_WAIT_MS = 3000;   // the longest the montage waits for the WiFi chime

int s_ox = 0, s_oy = 0;                    // where the running pictures' frames go: centred on the panel
term::Overlay s_term{};                    // the terminal while it types over the video

int draw(JPEGDRAW* d) {
    if (s_term.px)
        termblend::composite(static_cast<uint16_t*>(d->pPixels), d->x, d->y, d->iWidth, d->iHeight, s_term.px,
                             s_term.x, s_term.y, s_term.w, s_term.h);
    panel::gfx().draw16bitBeRGBBitmap(static_cast<int16_t>(s_ox + d->x), static_cast<int16_t>(s_oy + d->y),
                                      d->pPixels, static_cast<int16_t>(d->iWidth),
                                      static_cast<int16_t>(d->iHeight));
    return 1;
}

// Frame i of the parsed pictures to the panel. False: not drawn.
bool show(JPEGDEC& jpeg, int i) {
    const uint8_t* jpg = nullptr;
    size_t len = 0;
    if (!montage::frame(i, &jpg, &len)) return false;
    if (!jpeg.openRAM(const_cast<uint8_t*>(jpg), static_cast<int>(len), draw)) return false;
    jpeg.setPixelType(RGB565_BIG_ENDIAN);
    const int w = jpeg.getWidth(), h = jpeg.getHeight();
    bool ok = false;
    if (w > 0 && h > 0 && w <= panel::W && h <= panel::H) {
        s_ox = (panel::W - w) / 2;
        s_oy = (panel::H - h) / 2;
        ok = jpeg.decode(0, 0, 0);
    }
    jpeg.close();
    return ok;
}

bool parse(const char* name) {
    const media::Blob b = name ? media::get(name) : media::Blob{nullptr, 0};
    return montage::parse(b.data, b.size) && montage::count() > 0;
}

// The WiFi chime, cued the first time this is asked; done when it has played.
struct Chime {
    uint32_t at = 0;
    bool done() {
        if (!at) {
            at = millis() | 1;
            greeting::playConnect();
        }
        return !greeting::playing() || millis() - at >= CHIME_WAIT_MS;
    }
};

// The video by the clock of its sound (late frames are skipped), then its last frame with the
// terminal until the deck is online and the chime has played.
void video(JPEGDEC* jpeg, intropick::Opening o, bool (*online)()) {
    term::begin(online);   // no memory: the video without it
    greeting::choose(intropick::greetingFor(o));   // none: the video has its own sound
    const bool sound = greeting::playIntro(o);
    const uint32_t t0 = millis();
    int shown = -1, drawn = 0;
    while (jpeg) {
        watchdog::feed();
        const uint32_t ms = introclock::elapsed(millis(), t0, greeting::introStartedAt(), sound);
        const int i = introclock::frameAt(ms, montage::fps(), montage::count());
        if (i >= montage::count()) break;
        if (i != shown) {
            s_term = term::render(millis() - t0);
            if (show(*jpeg, i)) ++drawn;
            shown = i;
        }
        delay(2);
    }
    Serial.printf("[intro] %d of %d frames in %lu ms\n", drawn, montage::count(),
                  static_cast<unsigned long>(millis() - t0));
    const uint32_t h0 = millis();
    Chime chime;
    bool retrying = false;
    while (!online() || !chime.done()) {   // the chime is cued once online
        watchdog::feed();
        if (!online() && !retrying) {
            term::retrying();
            retrying = true;
        }
        if (jpeg) {
            s_term = term::render(millis() - t0);
            show(*jpeg, montage::count() - 1);
        }
        delay(HOLD_MS);
    }
    Serial.printf("[intro] held %lu ms for WiFi\n", static_cast<unsigned long>(millis() - h0));
    s_term = {};
    term::end();
}

// The montage with its start sound and the logo's, timed as the black deck's scene (util/bootanim).
void montageScene(JPEGDEC& jpeg) {
    if (!parse(bootpick::montageFile())) {
        Serial.println("[montage] none on the card");
        return;
    }
    const int count = montage::count(), fps = montage::fps();
    panel::gfx().fillScreen(BLACK);   // around a smaller montage, not the video's last frame
    const int finaleAt = greeting::finaleMs()
                             ? bootanim::finaleStartFrame(count, fps, greeting::finaleMs(), bootanim::SOUND_LEAD_MS)
                             : -1;
    if (bootanim::openerFits(finaleAt, fps, greeting::openerMs())) greeting::playOpener();
    bool finaleStarted = false;
    const uint32_t t0 = millis();
    int shown = -1, drawn = 0;
    for (;;) {
        watchdog::feed();
        const int i = bootanim::montageFrame(bootanim::BRAKE_MS + (millis() - t0), fps, count);
        if (i >= count) break;
        if (i >= 0 && i != shown) {
            if (!finaleStarted && finaleAt >= 0 && i >= finaleAt) {
                greeting::playFinale();
                finaleStarted = true;
            }
            if (show(jpeg, i)) ++drawn;
            shown = i;
        }
        delay(2);
    }
    Serial.printf("[montage] %d of %d frames in %lu ms\n", drawn, count,
                  static_cast<unsigned long>(millis() - t0));
}

// Until every clip cued has played out: their samples are freed after the opening. A clip always
// ends (the output's writes are bounded).
void waitSound() {
    while (greeting::playing()) {
        watchdog::feed();
        delay(10);
    }
}
}  // namespace

void play(const bootpick::Plan& plan, bool screen, bool (*online)()) {
    // ~18 KB of decoder state, for the opening only.
    // Internal RAM decodes faster; PSRAM when it's short (as black/ui/intro).
    void* mem = screen ? heap_caps_malloc(sizeof(JPEGDEC), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) : nullptr;
    if (screen && !mem) mem = heap_caps_malloc(sizeof(JPEGDEC), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    JPEGDEC* jpeg = mem ? new (mem) JPEGDEC() : nullptr;
    if (plan.opening >= 0 && parse(plan.video)) {
        video(jpeg, static_cast<intropick::Opening>(plan.opening), online);
    } else {
        if (plan.opening >= 0) Serial.println("[intro] the video didn't load");
        greeting::choose(intropick::MAIN);
        greeting::play();
    }
    waitSound();
    if (jpeg) montageScene(*jpeg);
    waitSound();   // the sound's buffers are gone before the screen and Spotify ask for memory
    montage::parse(nullptr, 0);
    if (jpeg) jpeg->~JPEGDEC();
    if (mem) heap_caps_free(mem);
}
}  // namespace opening
