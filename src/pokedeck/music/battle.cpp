// Of black/ui/battle.cpp only what this deck still uses: the shared text drawing's shadow and the
// Pokemon HP bar. It draws its own boxes (nowscreen).
#include "../../black/ui/battle.h"
#include "../../black/ui/theme.h"

namespace ui {

void shadowText(TFT_eSPI& t, const char* s, int x, int y, uint8_t font,
                uint16_t fg, uint16_t shadow, uint8_t datum) {
    t.setTextDatum(datum);
    t.setTextColor(shadow);          // single-arg colour = transparent background
    t.drawString(s, x + 1, y + 1, font);
    t.setTextColor(fg);
    t.drawString(s, x, y, font);
    t.setTextDatum(TL_DATUM);
}

void hpBarBattle(TFT_eSPI& t, int x, int y, int w, int h, float frac) {
    if (frac < 0) frac = 0;
    if (frac > 1) frac = 1;
    t.fillRect(x, y, HP_TAG_W, h, theme::HP_TAG);
    t.setTextColor(theme::HP_TAG_TEXT);
    t.setTextDatum(ML_DATUM);
    t.drawString("HP", x + 4, y + h / 2 + 1, 1);
    t.setTextDatum(TL_DATUM);
    int fx = x + HP_TAG_W, fw = w - HP_TAG_W;
    t.fillRect(fx, y, fw, h, theme::HP_EMPTY);
    int inner = fw - 2;
    int filled = static_cast<int>(static_cast<float>(inner) * frac);
    int x0 = fx + 1 + (inner - filled);               // drains from the left
    t.fillRect(x0, y + 1, filled, h - 2, theme::hpColor(frac));
    t.fillRect(x0, y + 1, filled, 2, theme::hpShine(frac));
}

}
