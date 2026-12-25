#include "application.h"
#include "fixtures.h"
#include <cstring>
#include <initializer_list>
#include <unity.h>

using namespace mono;
using B = Button;
using S = Screen;
void setUp() {}
void tearDown() {}

void test_navigation_window_and_scroll_limits() {
    Navigation nav;
    constexpr int weatherCount = 10, agendaCount = 8;
    nav.setRows(weatherCount, agendaCount);
    nav.press(B::Power, 0, nav.view());
    nav.press(B::Down, 999, nav.view());
    nav.press(B::Up, 1998, nav.view());
    TEST_ASSERT_TRUE(nav.view().screen == S::Weather);
    nav.press(B::Down, 2998, nav.view());
    TEST_ASSERT_EQUAL(4, nav.view().offset);
    for (int i = 0; i < 10; ++i) nav.press(B::Down, 3000 + i, nav.view());
    TEST_ASSERT_EQUAL(8, nav.view().offset);
    nav.press(B::Power, 4000, nav.view());
    TEST_ASSERT_EQUAL(0, nav.view().offset);
    for (int i = 0; i < 10; ++i) nav.press(B::Down, 5000 + i, nav.view());
    TEST_ASSERT_EQUAL(4, nav.view().offset);
    nav.press(B::Up, 6000, nav.view());
    TEST_ASSERT_EQUAL(0, nav.view().offset);
}

void test_partial_pages_and_limits() {
    for (int count : {0, 1, 5, 6, 9, 10, 24}) {
        Navigation nav;
        nav.setRows(count, 0);
        nav.press(B::Power, 0, {});
        int offset = 0;
        while (offset + 5 < count) {
            nav.press(B::Down, 1000, {});
            offset += 4;
            TEST_ASSERT_EQUAL(offset, nav.view().offset);
        }
        auto revision = nav.view().revision;
        nav.press(B::Down, 1001, {});
        TEST_ASSERT_EQUAL(revision, nav.view().revision);
        while (offset) {
            nav.press(B::Up, 1002, {});
            offset -= 4;
            TEST_ASSERT_EQUAL(offset, nav.view().offset);
        }
        revision = nav.view().revision;
        nav.press(B::Up, 1003, {});
        TEST_ASSERT_EQUAL(revision, nav.view().revision);
    }
}

void test_next_from_albums() {
    for (auto next : {B::Power, B::Down}) {
        Navigation nav;
        uint64_t now = 0;
        auto press = [&](B button) { nav.press(button, now++, nav.view()); };
        auto cycle = [&](S music) {
            for (auto screen : {S::Weather, S::Agenda, music, S::Today}) {
                press(B::Power);
                TEST_ASSERT_TRUE(nav.view().screen == screen);
            }
        };
        cycle(S::Music);
        for (int i = 0; i < 3; ++i) press(B::Power);
        press(B::Second);
        press(B::Fourth);
        TEST_ASSERT_TRUE(nav.view().screen == S::Music);
        if (next == B::Power) now += 2000;
        press(next);
        TEST_ASSERT_TRUE(nav.view().screen == S::NowPlaying);
        TEST_ASSERT_TRUE(nav.view().playback == Playback::Playing);
        TEST_ASSERT_EQUAL(1, nav.view().album);
        press(B::Power);
        TEST_ASSERT_TRUE(nav.view().screen == S::Today);
        cycle(S::NowPlaying);
    }
}

void test_return_to_player() {
    Navigation nav;
    uint64_t now = 0;
    auto press = [&](B button) { nav.press(button, now++, nav.view()); };
    for (int i = 0; i < 3; ++i) press(B::Power);
    TEST_ASSERT_TRUE(nav.view().screen == S::Music);
    press(B::Third);
    press(B::Power);
    TEST_ASSERT_TRUE(nav.view().screen == S::Today);
    press(B::Up);
    TEST_ASSERT_TRUE(nav.view().screen == S::NowPlaying);
    TEST_ASSERT_EQUAL(2, nav.view().album);
    press(B::First);
    press(B::Fourth);
    TEST_ASSERT_TRUE(nav.view().screen == S::Music);
    press(B::Power);
    TEST_ASSERT_TRUE(nav.view().screen == S::NowPlaying);
    TEST_ASSERT_TRUE(nav.view().playback == Playback::Paused);
    TEST_ASSERT_EQUAL(2, nav.view().album);
    press(B::First);
    TEST_ASSERT_TRUE(nav.view().playback == Playback::Playing);
}

void test_sleep_wake_and_idle_reset() {
    Navigation nav;
    nav.setRows(10, 8);
    nav.press(B::Power, 100, nav.view());
    nav.press(B::Down, 1100, nav.view());
    nav.tick(601099);
    TEST_ASSERT_FALSE(nav.view().asleep);
    nav.tick(601100);
    TEST_ASSERT_TRUE(nav.view().asleep);
    nav.press(B::Up, 602000, nav.view());
    TEST_ASSERT_TRUE(nav.view().asleep);
    nav.press(B::Power, 603000, nav.view());
    TEST_ASSERT_FALSE(nav.view().asleep);
    TEST_ASSERT_TRUE(nav.view().screen == S::Weather);
    TEST_ASSERT_EQUAL(4, nav.view().offset);
    nav.press(B::Down, 603001, nav.view());
    TEST_ASSERT_EQUAL(8, nav.view().offset);
    nav.tick(4203000);
    TEST_ASSERT_TRUE(nav.view().screen == S::Weather);
    nav.tick(4203001);
    TEST_ASSERT_TRUE(nav.view().screen == S::Today);
    TEST_ASSERT_TRUE(nav.view().asleep);
    nav.press(B::LongPower, 4203002, nav.view());
    TEST_ASSERT_TRUE(nav.poweredOff());
}

void test_visible_album_and_morning_reset() {
    Navigation nav;
    nav.press(B::Power, 0, nav.view());
    nav.press(B::Up, 150, nav.view());
    nav.press(B::Up, 300, nav.view());
    auto visible = nav.view();
    nav.press(B::Fourth, 400, visible);
    nav.press(B::Second, 500, visible);
    TEST_ASSERT_TRUE(nav.view().screen == S::NowPlaying);
    TEST_ASSERT_EQUAL(1, nav.view().album);
    nav.press(B::First, 600, nav.view());
    TEST_ASSERT_TRUE(nav.view().playback == Playback::Paused);
    nav.tick(600600);
    nav.press(B::Power, 600700, nav.view());
    TEST_ASSERT_TRUE(nav.view().screen == S::NowPlaying);
    nav.tick(600800, true);
    TEST_ASSERT_TRUE(nav.view().screen == S::Today);
    TEST_ASSERT_TRUE(nav.view().playback == Playback::Paused);
    TEST_ASSERT_EQUAL(1, nav.view().album);
    nav.tick(1200700);
    TEST_ASSERT_TRUE(nav.view().asleep);
}

void test_fixture_rows_and_clock() {
    const auto& data = fixtures();
    TEST_ASSERT_EQUAL_STRING("09:00", data.time.c_str());
    TEST_ASSERT_NOT_NULL(data.upcoming());
    TEST_ASSERT_EQUAL_STRING("Studio meeting", data.upcoming()->title.c_str());
    Application app;
    for (auto count : {data.hourly.count(), data.agenda.count()}) {
        const auto now = app.view().screen == S::Today ? 0 : 2000;
        app.update(now, B::Power);
        for (int i = 0; i < count; ++i) app.update(now + 1000 + i, B::Down);
        TEST_ASSERT_LESS_THAN(count - 1, app.view().offset);
        TEST_ASSERT_GREATER_OR_EQUAL(count, app.view().offset + rows);
        TEST_ASSERT_EQUAL(0, app.view().offset % pageStep);
    }
    app.update(6000000);
    TEST_ASSERT_EQUAL_STRING("09:00", data.time.c_str());
}

void test_frame_lifetime() {
    static uint8_t frame[frameBytes], saved[frameBytes];
    Application app;
    TEST_ASSERT_TRUE(app.beginFrame(frame, Theme::Swiss));
    TEST_ASSERT_TRUE(app.finishFrame());
    TEST_ASSERT_FALSE(app.beginFrame(frame, Theme::Swiss));
    app.update(0, B::Power);
    TEST_ASSERT_TRUE(app.beginFrame(frame, Theme::Swiss));
    std::memcpy(saved, frame, frameBytes);
    app.update(100, B::Up);
    app.update(200, B::Up);
    app.update(300, B::First);
    TEST_ASSERT_TRUE(app.view().screen == S::Music);
    TEST_ASSERT_FALSE(app.beginFrame(frame, Theme::Swiss));
    TEST_ASSERT_EQUAL_MEMORY(saved, frame, frameBytes);
    TEST_ASSERT_TRUE(app.finishFrame());
    TEST_ASSERT_TRUE(app.beginFrame(frame, Theme::Swiss));
    TEST_ASSERT_TRUE(app.finishFrame());
    app.update(400, B::Fourth);
    TEST_ASSERT_TRUE(app.beginFrame(frame, Theme::Swiss));
    app.update(500, B::Second);
    TEST_ASSERT_EQUAL(1, app.view().album);
    TEST_ASSERT_TRUE(app.view().screen == S::NowPlaying);
}

void test_spike_sequences_during_refresh() {
    struct Sequence {
        std::initializer_list<B> presses;
        int gap;
        S expected;
    };
    const Sequence cases[] = {
        {{B::Power, B::Up, B::Up}, 150, S::Music},
        {{B::Power, B::Power, B::Power}, 150, S::Music},
        {{B::Power, B::Down, B::Down}, 999, S::Music},
        {{B::Power, B::Up}, 1000, S::Weather},
        {{B::Power, B::Power, B::Power, B::Up}, 999, S::Agenda},
    };
    for (int delay : {200, 500, 1000, 2000}) {
        for (const auto& sequence : cases) {
            Navigation nav;
            Refresh transfer;
            int now = 0, due = 0, draws = 0;
            auto draw = [&](int start) {
                if (transfer.begin(nav.view())) {
                    ++draws;
                    due = start + delay;
                }
            };
            for (auto button : sequence.presses) {
                while (due <= now && transfer.finish()) draw(due);
                nav.press(button, now, transfer.shown());
                draw(now);
                now += sequence.gap;
            }
            while (transfer.finish()) draw(due);
            TEST_ASSERT_TRUE(transfer.shown().screen == sequence.expected);
            if (sequence.gap == 150) TEST_ASSERT_EQUAL(delay == 200 ? 3 : 2, draws);
            nav.tick(now + 600000);
            draw(now + 600000);
            TEST_ASSERT_TRUE(transfer.finish());
            TEST_ASSERT_TRUE(transfer.shown().asleep);
            nav.press(B::Power, due, transfer.shown());
            draw(due);
            TEST_ASSERT_TRUE(transfer.finish());
            TEST_ASSERT_FALSE(transfer.shown().asleep);
            TEST_ASSERT_TRUE(transfer.shown().screen == sequence.expected);
        }
    }
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_fixture_rows_and_clock);
    RUN_TEST(test_partial_pages_and_limits);
    RUN_TEST(test_next_from_albums);
    RUN_TEST(test_return_to_player);
    RUN_TEST(test_frame_lifetime);
    RUN_TEST(test_spike_sequences_during_refresh);
    RUN_TEST(test_navigation_window_and_scroll_limits);
    RUN_TEST(test_sleep_wake_and_idle_reset);
    RUN_TEST(test_visible_album_and_morning_reset);
    return UNITY_END();
}
