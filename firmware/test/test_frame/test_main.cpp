#include "fixtures.h"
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
    using namespace mono;
    TEST_ASSERT_EQUAL(480, width);
    TEST_ASSERT_EQUAL(800, height);
    TEST_ASSERT_EQUAL(100, stride);
    TEST_ASSERT_EQUAL(48000, frameBytes);
    std::memset(frame, 0, frameBytes);
    frame[0] = 0x81;
    frame[1] = 0x80;
    frame[stride-1] = 0x01;
    frame[frameBytes-stride] = 0x80;
    frame[frameBytes-1] = 0x01;
    TEST_ASSERT_TRUE(isWhite(frame, width-1, 0));
    TEST_ASSERT_FALSE(isWhite(frame, width-1, 1));
    TEST_ASSERT_TRUE(isWhite(frame, width-1, 7));
    TEST_ASSERT_TRUE(isWhite(frame, width-1, 8));
    TEST_ASSERT_FALSE(isWhite(frame, width-1, 9));
    TEST_ASSERT_TRUE(isWhite(frame, width-1, height-1));
    TEST_ASSERT_TRUE(isWhite(frame, 0, 0));
    TEST_ASSERT_TRUE(isWhite(frame, 0, height-1));
}

void test_startup_frame() {
    using namespace mono;
    drawStartup(frame);
    constexpr int left = (width-400)/2, top = (height-100)/2;
    TEST_ASSERT_TRUE(isWhite(frame, left-1, top));
    TEST_ASSERT_FALSE(isWhite(frame, left, top));
    TEST_ASSERT_TRUE(isWhite(frame, left, top-1));
    TEST_ASSERT_FALSE(isWhite(frame, left, top+99));
    TEST_ASSERT_TRUE(isWhite(frame, left, top+100));
    TEST_ASSERT_FALSE(isWhite(frame, left+399, top+20));
    TEST_ASSERT_TRUE(isWhite(frame, left+400, top+20));
}

namespace {
using namespace mono;
uint8_t reference[frameBytes];

bool hasPixel(int x, int y, int w, int h, bool white) {
    TEST_ASSERT_TRUE(x >= 0 && y >= 0 && w > 0 && h > 0 && x+w <= width && y+h <= height);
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
        drawView(reference, view, Theme::Swiss, fixtures());
        drawView(frame, view, Theme::Retro, fixtures());
        TEST_ASSERT_TRUE(std::memcmp(reference, frame, frameBytes) != 0);
        for (auto theme : {Theme::Swiss, Theme::Retro}) {
            view.asleep = false;
            drawView(frame, view, theme, fixtures());
            TEST_ASSERT_TRUE(hasInk(24, 20, 350, 64));
            TEST_ASSERT_TRUE(hasInk(24, 100, width-48, 570));
            TEST_ASSERT_FALSE(hasInk(0, 0, 12, height));
            TEST_ASSERT_FALSE(hasInk(width-12, 0, 12, height));
            if (screen == Screen::Music || screen == Screen::NowPlaying) {
                for (int i = 0; i < 4; ++i) {
                    TEST_ASSERT_EQUAL(screen == Screen::Music || i == 0 || i == 3,
                                      hasInk(i*width/4, 700, width/4, 82));
                }
            }
            view.asleep = true;
            drawView(reference, view, theme, fixtures());
            TEST_ASSERT_TRUE(std::memcmp(reference, frame, frameBytes) != 0);
            for (int x = 0; x < width; ++x) {
                for (int y = 0; y < height; ++y) {
                    if (x >= width-139 && x <= width-106 && y >= 36 && y <= 69) continue;
                    if (isWhite(reference, x, y) != isWhite(frame, x, y)) {
                        TEST_FAIL_MESSAGE("Sleep changed pixels outside the moon");
                    }
                }
            }
        }
    }
}

void assertStaleFace(int x, int y) {
    // Both eyes have a centre and four diagonal strokes, with gaps above and below.
    for (int eye : {x+16, x+31}) {
        TEST_ASSERT_FALSE(isWhite(frame, eye, y+19));
        for (int row : {y+16, y+22}) {
            TEST_ASSERT_FALSE(isWhite(frame, eye-3, row));
            TEST_ASSERT_TRUE(isWhite(frame, eye, row));
            TEST_ASSERT_FALSE(isWhite(frame, eye+3, row));
        }
    }
    TEST_ASSERT_TRUE(isWhite(frame, x+26, y+36));
    TEST_ASSERT_FALSE(isWhite(frame, x+26, y+44));
}

void test_stale_face_marks_only_affected_sources() {
    for (auto theme : {Theme::Swiss, Theme::Retro}) {
        Cache data = fixtures();
        data.today.calendar.status = data.agenda.status = Status::Stale;
        drawView(frame, {}, theme, data);
        assertStaleFace(26, 414);
        TEST_ASSERT_FALSE(hasInk(182, 625, 48, 48));
        drawView(frame, View{Screen::Agenda}, theme, data);
        assertStaleFace(26, 102);

        data = fixtures();
        data.today.weather.status = data.hourly.status = Status::Stale;
        drawView(frame, {}, theme, data);
        TEST_ASSERT_FALSE(hasInk(26, 414, 48, 48));
        assertStaleFace(182, 625);
        drawView(frame, View{Screen::Weather}, theme, data);
        assertStaleFace(26, 102);
    }
}

void test_refresh_only_changes_the_status_line() {
    for (auto theme : {Theme::Swiss, Theme::Retro}) {
        for (auto screen : {Screen::Agenda, Screen::Weather}) {
            View view{screen};
            view.offset = 4;
            drawView(reference, view, theme, fixtures());
            view.refreshing = true;
            drawView(frame, view, theme, fixtures());
            TEST_ASSERT_TRUE(hasInk(30, 115, 8, 24));
            TEST_ASSERT_FALSE(hasInk(44, 122, 8, 8));
            TEST_ASSERT_TRUE(hasInk(62, 112, 8, 12));
            TEST_ASSERT_TRUE(std::memcmp(reference, frame, frameBytes) != 0);
            for (int x = 0; x < width; ++x) {
                for (int y = 0; y < height; ++y) {
                    if (x >= 26 && x < 268 && y >= 102 && y < 150) continue;
                    if (isWhite(reference, x, y) != isWhite(frame, x, y))
                        TEST_FAIL_MESSAGE("Refresh changed content outside the status line");
                }
            }
        }
    }
}

void test_shuffle_icon_above_fourth_button() {
    View view;
    view.screen = Screen::Music;
    for (auto theme : {Theme::Swiss, Theme::Retro}) {
        drawView(frame, view, theme, fixtures());
        // Two separate arrowheads with a clear gap between them.
        TEST_ASSERT_TRUE(hasInk(7*width/8+15, 725, 12, 8));
        TEST_ASSERT_TRUE(hasInk(7*width/8+15, 750, 12, 8));
        TEST_ASSERT_FALSE(hasInk(7*width/8+15, 740, 12, 3));
        TEST_ASSERT_FALSE(hasInk(3*width/4, 700, width/8-30, 82));
        TEST_ASSERT_FALSE(hasInk(7*width/8+30, 700, width/8-30, 82));
    }
}

void test_long_titles_stay_in_their_rows() {
    for (auto theme : {Theme::Swiss, Theme::Retro}) {
        View view;
        view.screen = Screen::Agenda;
        drawView(frame, view, theme, fixtures());
        // Long Portuguese fixture at 11:15 wraps to two lines.
        TEST_ASSERT_TRUE(hasInk(168, 538, width-202, 41));
        TEST_ASSERT_TRUE(hasInk(168, 581, width-202, 50));
        TEST_ASSERT_FALSE(hasInk(168, 635, width-202, 10));
        view.screen = Screen::NowPlaying;
        drawView(reference, view, theme, fixtures());
        view.album = 5;
        drawView(frame, view, theme, fixtures());
        const bool whiteTitle = theme == Theme::Retro;
        TEST_ASSERT_TRUE(hasPixel(30, 455, width-60, 74, whiteTitle));
        TEST_ASSERT_TRUE(hasPixel(30, 455, width-60, 74, !whiteTitle));
        TEST_ASSERT_FALSE(hasInk(24, 529, width-48, 9));
        TEST_ASSERT_FALSE(hasInk(24, 660, width-48, 30));
        for (int x = 0; x < width; ++x) {
            for (int y = 700; y < height; ++y) {
                if (isWhite(reference, x, y) != isWhite(frame, x, y)) {
                    TEST_FAIL_MESSAGE("Track metadata changed a player action");
                }
            }
        }
    }
}

void test_page_marks() {
    Cache data = fixtures();
    data.hourly.hours.resize(24);
    data.agenda.allDay.resize(17);
    for (auto theme : {Theme::Swiss, Theme::Retro}) {
        for (auto screen : {Screen::Weather, Screen::Agenda}) {
            View view{screen};
            view.offset = 8; // Third of six pages.
            drawView(frame, view, theme, data);
            for (int i = 0; i < 6; ++i) {
                int x = width-24-12-18*(5-i);
                TEST_ASSERT_EQUAL(i < 3, hasInk(x, 120, 12, 6));
                TEST_ASSERT_TRUE(hasInk(x, 129, 12, 3));
                TEST_ASSERT_FALSE(hasInk(x-6, 120, 6, 12));
            }
        }
        drawView(frame, View{Screen::Agenda}, theme, Cache{});
        TEST_ASSERT_FALSE(hasInk(width-216, 102, 192, 48));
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
    RUN_TEST(test_stale_face_marks_only_affected_sources);
    RUN_TEST(test_refresh_only_changes_the_status_line);
    RUN_TEST(test_shuffle_icon_above_fourth_button);
    RUN_TEST(test_long_titles_stay_in_their_rows);
    RUN_TEST(test_page_marks);
    RUN_TEST(test_portuguese_glyphs);
    return UNITY_END();
}
