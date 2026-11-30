#include "term.h"
#include <TFT_eSPI.h>
#include "../board/canvas.h"
#include "../../black/ui/bootterm.h"
#include "../../util/black/termblend.h"
#include "../../util/common/rgb565.h"

namespace term {
namespace {
TFT_eSprite* s_sprite = nullptr;
const uint16_t* s_px = nullptr;
}  // namespace

bool begin(bool (*online)()) {
    bootterm::begin(online);
    s_sprite = new TFT_eSprite(&canvas::screen());
    s_sprite->setColorDepth(16);
    s_px = static_cast<const uint16_t*>(s_sprite->createSprite(bootterm::W, bootterm::H));
    if (!s_px) end();
    else s_sprite->setTextFont(1);   // clears the free font pointer, which TFT_eSPI never initialises
    return s_px != nullptr;
}

Overlay render(uint32_t t) {
    if (!s_px) return {nullptr, 0, 0, 0, 0};
    bootterm::events(t, false);
    s_sprite->fillSprite(rgb565::be(termblend::KEY));   // fillSprite takes native; KEY is big-endian
    bootterm::drawInto(*s_sprite, t, bootterm::X, bootterm::Y);
    return {s_px, bootterm::X, bootterm::Y, bootterm::W, bootterm::H};
}

void retrying() { bootterm::setCaption("WiFi not found - retrying..."); }

void end() {
    if (!s_sprite) return;
    s_sprite->deleteSprite();
    delete s_sprite;
    s_sprite = nullptr;
    s_px = nullptr;
}
}  // namespace term
