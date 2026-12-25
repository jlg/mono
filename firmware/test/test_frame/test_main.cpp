#include "frame.h"
#include <unity.h>
#include "fonts/themes.h"
#include "navigation.h"
#include <cstring>
#include <initializer_list>

void setUp() {}
void tearDown() {}

static uint8_t frame[mono::frameBytes];

void test_portrait_mapping() {
    frame[0] = 0x81;
    frame[mono::frameBytes - 1] = 0x01;
    TEST_ASSERT_TRUE(mono::isWhite(frame, 527, 0));
    TEST_ASSERT_FALSE(mono::isWhite(frame, 527, 1));
    TEST_ASSERT_TRUE(mono::isWhite(frame, 527, 7));
    TEST_ASSERT_TRUE(mono::isWhite(frame, 0, 791));
}

void test_startup_frame() {
    mono::drawStartup(frame);
    TEST_ASSERT_TRUE(mono::isWhite(frame, 0, 0));
    TEST_ASSERT_FALSE(mono::isWhite(frame, 64, 346));
    TEST_ASSERT_TRUE(mono::isWhite(frame, 64, 446));
    TEST_ASSERT_FALSE(mono::isWhite(frame, 463, 366));
    TEST_ASSERT_TRUE(mono::isWhite(frame, 464, 366));
}


namespace {
using namespace mono;
uint8_t reference[frameBytes];

bool hasPixel(int x, int y, int w, int h, bool white) {
    for (int row = y; row < y+h; ++row) {
        for (int col = x; col < x+w; ++col) {
            if (isWhite(frame, col, row) == white) return true;
        }
    }
    return false;
}

bool hasInk(int x, int y, int w, int h) {
    return hasPixel(x, y, w, h, false);
}

void test_all_screens_and_sleep_overlay() {
    for (auto screen : {Screen::Today, Screen::Weather, Screen::Agenda, Screen::Music, Screen::NowPlaying}) {
        View view;
        view.screen = screen;
        drawView(reference, view, Theme::Swiss);
        drawView(frame, view, Theme::Retro);
        TEST_ASSERT_TRUE(std::memcmp(reference, frame, frameBytes) != 0);
        for (auto theme : {Theme::Swiss, Theme::Retro}) {
            view.asleep = false;
            drawView(frame, view, theme);
            TEST_ASSERT_TRUE(hasInk(24, 20, 350, 64));
            TEST_ASSERT_TRUE(hasInk(24, 100, 480, 570));
            TEST_ASSERT_FALSE(hasInk(0, 0, 12, height));
            TEST_ASSERT_FALSE(hasInk(width-12, 0, 12, height));
            if (screen == Screen::Music || screen == Screen::NowPlaying) {
                for (int i = 0; i < 4; ++i) {
                    TEST_ASSERT_EQUAL(screen == Screen::Music || i == 0 || i == 3,
                                      hasInk(i*132, 700, 132, 82));
                }
            }
            view.asleep = true;
            drawView(reference, view, theme);
            TEST_ASSERT_TRUE(std::memcmp(reference, frame, frameBytes) != 0);
            for (int x = 0; x < width; ++x) {
                for (int y = 0; y < height; ++y) {
                    if (x >= 389 && x <= 422 && y >= 36 && y <= 69) continue;
                    if (isWhite(reference, x, y) != isWhite(frame, x, y)) {
                        TEST_FAIL_MESSAGE("Sleep changed pixels outside the moon");
                    }
                }
            }
        }
    }
}

void test_shuffle_icon_above_fourth_button() {
    View view;
    view.screen = Screen::Music;
    for (auto theme : {Theme::Swiss, Theme::Retro}) {
        drawView(frame, view, theme);
        // Two separate arrowheads with a clear gap between them.
        TEST_ASSERT_TRUE(hasInk(477, 725, 12, 8));
        TEST_ASSERT_TRUE(hasInk(477, 750, 12, 8));
        TEST_ASSERT_FALSE(hasInk(477, 740, 12, 3));
        TEST_ASSERT_FALSE(hasInk(396, 700, 36, 82));
        TEST_ASSERT_FALSE(hasInk(492, 700, 36, 82));
    }
}

void test_long_titles_stay_in_their_rows() {
    for (auto theme : {Theme::Swiss, Theme::Retro}) {
        View view;
        view.screen = Screen::Agenda;
        drawView(frame, view, theme);
        // Long Portuguese fixture at 11:15 wraps to two lines.
        TEST_ASSERT_TRUE(hasInk(184, 538, 310, 41));
        TEST_ASSERT_TRUE(hasInk(184, 581, 310, 50));
        TEST_ASSERT_FALSE(hasInk(184, 635, 310, 10));
        view.screen = Screen::NowPlaying;
        drawView(reference, view, theme);
        view.album = 5;
        drawView(frame, view, theme);
        const bool whiteTitle = theme == Theme::Retro;
        TEST_ASSERT_TRUE(hasPixel(30, 455, 468, 74, whiteTitle));
        TEST_ASSERT_TRUE(hasPixel(30, 455, 468, 74, !whiteTitle));
        TEST_ASSERT_FALSE(hasInk(24, 529, 480, 9));
        TEST_ASSERT_FALSE(hasInk(24, 660, 480, 30));
        for (int x = 0; x < width; ++x) {
            for (int y = 700; y < height; ++y) {
                if (isWhite(reference, x, y) != isWhite(frame, x, y)) {
                    TEST_FAIL_MESSAGE("Track metadata changed a player action");
                }
            }
        }
    }
}

void test_portuguese_glyphs() {
    using namespace mono::fonts;
    for (auto font : {swissSmall, swissBody, swissTitle, retroSmall, retroBody, retroTitle}) {
        for (auto pair : {U"ãa", U"çc", U"êe", U"ÁA", U"õo"}) {
            const auto& accent = font.glyphs[pair[0] - font.first];
            const auto& plain = font.glyphs[pair[1] - font.first];
            TEST_ASSERT_TRUE(accent.height > plain.height);
        }
    }
}
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_portrait_mapping);
    RUN_TEST(test_startup_frame);
    RUN_TEST(test_all_screens_and_sleep_overlay);
    RUN_TEST(test_shuffle_icon_above_fourth_button);
    RUN_TEST(test_long_titles_stay_in_their_rows);
    RUN_TEST(test_portuguese_glyphs);
    return UNITY_END();
}
