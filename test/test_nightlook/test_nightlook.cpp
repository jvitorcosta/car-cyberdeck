#include <unity.h>
#include <initializer_list>
#include "../../src/util/common/rgb565.h"
#include "../../src/util/common/termpal.h"
#include "../../src/util/pokedeck/nightlook.h"

void setUp() {}
void tearDown() {}

static uint16_t c565(uint32_t c) { return rgb565::rgb((c >> 16) & 255, (c >> 8) & 255, c & 255); }
static int sum(uint16_t c) { return (c >> 11) * 2 + ((c >> 5) & 63) + (c & 31) * 2; }

// The screen's three text levels are the yellow deck's night colours for the same light.
void test_text_levels_are_the_night_palette() {
    for (int s = 0; s <= 8; ++s) {
        const nightlook::Look l = nightlook::of(s);
        TEST_ASSERT_EQUAL_HEX16(c565(termpal::rgb(termpal::TEXT, s, true)), l.text);
        TEST_ASSERT_EQUAL_HEX16(c565(termpal::rgb(termpal::MID, s, true)), l.mid);
        TEST_ASSERT_EQUAL_HEX16(c565(termpal::rgb(termpal::DIM, s, true)), l.dim);
    }
}
void test_black_background_frames_quieter_than_text() {
    for (int s = -1; s <= 8; ++s) {
        const nightlook::Look l = nightlook::of(s);
        TEST_ASSERT_EQUAL_HEX16(0, l.bg);
        TEST_ASSERT_TRUE(l.frame != 0 && sum(l.frame) < sum(l.text));
        TEST_ASSERT_TRUE(l.off != 0 && sum(l.off) < sum(l.dim));
    }
}
void test_no_light_known_is_green() {
    const uint16_t green = c565(termpal::rgb(termpal::TEXT, -1, true));
    TEST_ASSERT_EQUAL_HEX16(green, nightlook::of(-1).text);
    TEST_ASSERT_EQUAL_HEX16(green, nightlook::of(99).text);
}
void test_palette_is_black_with_the_light_on_it() {
    const nightlook::Look l = nightlook::of(2);
    const theme::Palette p = nightlook::palette(l);
    for (uint16_t c : {p.top, p.sky, p.horizon, p.grass, p.boxFill, p.boxShadow, p.textShadow, p.dlgLine, p.dlgFill,
                       p.dlgShadow})
        TEST_ASSERT_EQUAL_HEX16(0, c);
    TEST_ASSERT_EQUAL_HEX16(l.text, p.text);
    TEST_ASSERT_EQUAL_HEX16(l.text, p.note);
    TEST_ASSERT_EQUAL_HEX16(l.text, p.topText);
    TEST_ASSERT_EQUAL_HEX16(l.off, p.iconOff);
    TEST_ASSERT_EQUAL_HEX16(l.frame, p.boxBorder);
    TEST_ASSERT_EQUAL_HEX16(l.frame, p.dlgFrame);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_text_levels_are_the_night_palette);
    RUN_TEST(test_black_background_frames_quieter_than_text);
    RUN_TEST(test_no_light_known_is_green);
    RUN_TEST(test_palette_is_black_with_the_light_on_it);
    return UNITY_END();
}
