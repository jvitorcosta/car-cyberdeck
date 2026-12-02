#include "opening.h"
#include <Arduino.h>
#include <cstdlib>
#include <cstring>
#include "tjpgd.h"
#include "montage.h"
#include "../core/media.h"
#include "../core/mem.h"
#include "../../util/black/introclock.h"

MEDIA_DECL(data_montage_bin);

namespace opening {
namespace {

TFT_eSPI* s_tft = nullptr;
// The longest the montage may hold the boot (gen_montage makes ~5-10 s; the loop isn't watched yet).
constexpr uint32_t MAX_MS = 30000;

// Decoded with the plain tjpgd functions (as images/art does), not the TJpg_Decoder class: that
// class's global object keeps a 3.5 KB workspace in static RAM for good, which shrank the heap
// enough that Spotify's TLS buffers stopped fitting. The workspace here is borrowed for the montage.
struct JpgSrc { const uint8_t* p; size_t len, pos; };

size_t jpgIn(JDEC* jd, uint8_t* buf, size_t n) {
    JpgSrc* src = (JpgSrc*)jd->device;
    if (n > src->len - src->pos) n = src->len - src->pos;
    if (buf) memcpy(buf, src->p + src->pos, n);
    src->pos += n;
    return n;
}

int jpgOut(JDEC*, void* bmp, JRECT* r) {
    s_tft->pushImage(r->left, r->top, r->right - r->left + 1, r->bottom - r->top + 1, (uint16_t*)bmp);
    return 1;
}

void drawJpg(uint8_t* work, const uint8_t* jpg, size_t len) {
    JpgSrc src{jpg, len, 0};
    JDEC jd = {};
    jd.swap = 1;   // big-endian RGB565, as pushImage sends it as-is
    if (jd_prepare(&jd, jpgIn, work, TJPGD_WORKSPACE_SIZE, &src) == JDR_OK) jd_decomp(&jd, jpgOut, 0);
}

}  // namespace

void play(TFT_eSPI& tft) {
    s_tft = &tft;
    tft.fillScreen(TFT_BLACK);
    const media::Blob photos = MEDIA(data_montage_bin, "montage.bin");
    if (!montage::parse(photos.data, photos.size) || montage::count() <= 0) {
        Serial.println("[opening] no montage");
        return;
    }
    // CPU-only, so PSRAM (mem::bigAlloc): no hole in internal RAM while Spotify logs in underneath.
    uint8_t* work = (uint8_t*)mem::bigAlloc(TJPGD_WORKSPACE_SIZE);
    if (!work) {
        Serial.println("[opening] no memory for the JPEG workspace: skipped");
        return;
    }
    const int count = montage::count(), fps = montage::fps();
    const uint32_t lenMs = introclock::lengthMs(count, fps, MAX_MS);
    const uint32_t t0 = millis();
    int shown = -1, drawn = 0;
    for (;;) {
        // By the clock: a slow decode skips frames, the montage keeps its length.
        const uint32_t ms = millis() - t0;
        const int i = introclock::frameAt(ms, fps, count);
        if (i >= count || ms >= lenMs) break;
        if (i != shown) {
            const uint8_t* jpg;
            size_t len;
            if (montage::frame(i, &jpg, &len)) {
                drawJpg(work, jpg, len);
                ++drawn;
            }
            shown = i;
        }
        delay(5);
    }
    free(work);
    tft.fillScreen(TFT_BLACK);
    Serial.printf("[opening] %u ms, %d of %d frames\n", (unsigned)(millis() - t0), drawn, count);
}

}  // namespace opening
