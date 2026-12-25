#include <cstdio>
#include <cstdlib>
#include "desktop/client.h"
#include "frame.h"

#include <SDL2/SDL.h>
#include <unity.h>

#include "desktop/simulator.h"
using namespace mono;

static SDL_Window* window;

void setUp() {
    TEST_ASSERT_EQUAL_INT(0, SDL_Init(SDL_INIT_VIDEO));
    window = SDL_CreateWindow("mono test", 0, 0, mono::width, mono::height, SDL_WINDOW_HIDDEN);
    TEST_ASSERT_NOT_NULL(window);
    TEST_ASSERT_TRUE(showInitialView(window, View{}));
}

void tearDown() {
    SDL_DestroyWindow(window);
    SDL_Quit();
}

static void key(SDL_Keycode code, bool repeat = false) {
    SDL_Event event{};
    event.type = SDL_KEYDOWN;
    event.key.keysym.sym = code;
    event.key.repeat = repeat;
    TEST_ASSERT_EQUAL_INT(1, SDL_PushEvent(&event));
}

static bool matches(const View& view, Theme theme = Theme::Swiss, const Cache* data = nullptr) {
    static uint8_t expected[frameBytes];
    drawView(expected, view, theme, data);
    auto* surface = SDL_GetWindowSurface(window);
    if (!surface || surface->format->BytesPerPixel != 4) return false;
    const auto* pixels = static_cast<const Uint32*>(surface->pixels);
    const auto white = SDL_MapRGB(surface->format, 255, 255, 255);
    const auto black = SDL_MapRGB(surface->format, 0, 0, 0);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (pixels[y * surface->pitch / 4 + x] != (isWhite(expected, x, y) ? white : black)) return false;
        }
    }
    return true;
}

void test_screen_readback() {
    Cache data;
    data.date = "2026-12-25";
    data.time = "23:58";
    data.agenda.status = Status::Fresh;
    data.hourly.status = Status::Stale;
    data.today.calendar.status = data.today.weather.status = Status::Stale;
    data.today.sky = {"partly_cloudy", 100};
    for (auto theme : {Theme::Swiss, Theme::Retro}) {
        for (auto screen : {Screen::Today, Screen::Weather, Screen::Agenda, Screen::Music, Screen::NowPlaying}) {
            View view{screen};
            TEST_ASSERT_TRUE(showInitialView(window, view, theme));
            TEST_ASSERT_TRUE(matches(view, theme));
            view.asleep = true;
            view.album = 5;
            view.suggestions = 1;
            TEST_ASSERT_TRUE(showInitialView(window, view, theme, &data));
            TEST_ASSERT_TRUE(matches(view, theme, &data));
        }
    }
}

void test_exposure_preserves_visible_frame_during_slow_refresh() {
    Navigation nav;
    key(SDLK_SPACE);
    key(SDLK_UP);
    key(SDLK_UP);
    auto* surface = SDL_GetWindowSurface(window);
    TEST_ASSERT_NOT_NULL(surface);
    TEST_ASSERT_EQUAL_INT(0, SDL_FillRect(surface, nullptr, 0));
    TEST_ASSERT_FALSE(matches(View{}));
    SDL_Event event{};
    event.type = SDL_WINDOWEVENT;
    event.window.event = SDL_WINDOWEVENT_EXPOSED;
    TEST_ASSERT_EQUAL_INT(1, SDL_PushEvent(&event));
    key(SDLK_1);
    key(SDLK_ESCAPE);
    TEST_ASSERT_TRUE(runEventLoop(window, nav, 2000));
    TEST_ASSERT_TRUE(nav.view().screen == Screen::Music);
    TEST_ASSERT_TRUE(matches(View{}));
}

void test_slow_refresh_finishes_at_latest_destination() {
    Navigation nav;
    key(SDLK_SPACE);
    key(SDLK_UP);
    key(SDLK_UP);
    key(SDLK_F1); // Finish Weather and start sleeping Music.
    key(SDLK_F1); // Finish Music without another input.
    key(SDLK_ESCAPE);
    TEST_ASSERT_TRUE(runEventLoop(window, nav, 2000));
    TEST_ASSERT_TRUE(nav.view().screen == Screen::Music);
    TEST_ASSERT_TRUE(nav.view().asleep);
    TEST_ASSERT_TRUE(matches(nav.view()));
}

void playbackAndWake(Theme theme) {
    TEST_ASSERT_TRUE(showInitialView(window, View{}, theme));
    Navigation nav;
    key(SDLK_SPACE);
    key(SDLK_SPACE, true);
    key(SDLK_DOWN);
    key(SDLK_DOWN);
    key(SDLK_4);
    key(SDLK_3);
    key(SDLK_1);
    key(SDLK_F1);
    key(SDLK_SPACE);
    key(SDLK_p);
    key(SDLK_ESCAPE);
    TEST_ASSERT_TRUE(runEventLoop(window, nav, 0, theme));
    TEST_ASSERT_TRUE(nav.poweredOff());
    TEST_ASSERT_FALSE(nav.view().asleep);
    TEST_ASSERT_TRUE(nav.view().screen == Screen::NowPlaying);
    TEST_ASSERT_TRUE(nav.view().paused);
    TEST_ASSERT_EQUAL(5, nav.view().album);
    TEST_ASSERT_TRUE(matches(nav.view(), theme));
}

void test_keyboard_playback_and_wake() {
    playbackAndWake(Theme::Swiss);
}

void test_retro_playback_and_wake() {
    playbackAndWake(Theme::Retro);
}

void test_morning_before_idle_reset() {
    Navigation nav;
    for (int i = 0; i < 20; ++i) key(SDLK_F2);
    key(SDLK_F1);
    key(SDLK_SPACE);
    key(SDLK_SPACE);
    key(SDLK_F3);
    key(SDLK_ESCAPE);
    TEST_ASSERT_TRUE(runEventLoop(window, nav, 0));
    TEST_ASSERT_TRUE(nav.view().asleep);
    TEST_ASSERT_TRUE(nav.view().screen == Screen::Today);
    TEST_ASSERT_TRUE(matches(nav.view()));
}

void test_client_lifecycle() {
    TEST_ASSERT_FALSE(Client("test.pem", nullptr).valid());
    TEST_ASSERT_FALSE(Client("test.pem", "bad\nheader").valid());
    Client client("test.pem", "synthetic");
    TEST_ASSERT_TRUE(client.valid());
    TEST_ASSERT_TRUE(client.start(Source::Dashboard));
    TEST_ASSERT_FALSE(client.start(Source::Agenda));
    client.cancel();
    Response result;
    TEST_ASSERT_FALSE(client.poll(result));
    TEST_ASSERT_TRUE(client.start(Source::Hourly));
}

// The opt-in helper restarts monod between phases without restarting the client.
static void phase(const char* mode) {
    std::printf("fixture %s\n", mode);
    std::fflush(stdout);
    TEST_ASSERT_EQUAL_INT('\n', std::getchar());
}

static void fetch(Sync& sync, Navigation& nav, uint64_t now) {
    sync.poll(nav, now);
    const auto start = SDL_GetTicks64();
    while (sync.busy() && SDL_GetTicks64() - start < 6000) {
        SDL_Delay(2);
        sync.poll(nav, now);
    }
    TEST_ASSERT_FALSE(sync.busy());
}

struct Fixture : Transport {
    std::string dashboard = R"({
        "clock":{"now":"2026-03-29T02:10:00+01:00","zone":"Europe/Lisbon","nextTransition":null},
        "calendar":{"status":"stale","updatedAt":"2026-03-29T01:00:00Z","current":null,
            "next":{"title":"Meeting","start":"2026-03-29T02:10:30+01:00","end":"2026-03-29T03:00:00+01:00"}},
        "weather":{"status":"unavailable"}})";
    std::string agenda = R"({"status":"stale","updatedAt":"2026-03-29T01:05:00Z",
        "date":"2026-03-29","allDay":["Fair"],"events":[]})";
    std::string hourly = R"({"status":"stale","updatedAt":"2026-03-29T01:00:00Z","hours":[
        {"time":"2026-03-29T01:00:00+01:00","temp":10,"condition":"fog","rain":5},
        {"time":"2026-03-29T02:00:00+01:00","temp":12,"condition":"rain","rain":70}]})";
    Source source{};
    int requests = 0;
    bool start(Source next, const std::string&) override {
        ++requests;
        source = next;
        return true;
    }
    bool poll(Response& response) override {
        response = {200, source == Source::Dashboard ? dashboard : source == Source::Agenda ? agenda : hourly};
        return true;
    }
    void cancel() override {}
};

void test_sleeping_resets() {
    Fixture fixture;
    Sync sync(fixture);
    Navigation nav;
    fetch(sync, nav, 0);
    nav.press(Button::Power, 0, {});
    nav.tick(600000);
    sync.poll(nav, 600000);
    nav.tick(3600000);
    sync.poll(nav, 3600000);
    TEST_ASSERT_TRUE(nav.view().asleep && nav.view().screen == Screen::Today);
    TEST_ASSERT_EQUAL_STRING("03:10", sync.data.time.c_str());
    TEST_ASSERT_NULL(sync.data.upcoming());
    auto revision = nav.view().revision;
    nav.tick(3700000);
    sync.poll(nav, 3700000);
    TEST_ASSERT_EQUAL(revision, nav.view().revision);
    nav.tick(100200000, true);
    sync.poll(nav, 100200000);
    TEST_ASSERT_EQUAL_STRING("06:00", sync.data.time.c_str());
    TEST_ASSERT_TRUE(sync.data.today.calendar.status == Status::Unavailable);
    TEST_ASSERT_GREATER_THAN(revision, nav.view().revision);
    TEST_ASSERT_EQUAL(1, fixture.requests);
}

void test_authoritative_agenda() {
    Fixture fixture;
    Cache data;
    TEST_ASSERT_TRUE(data.update(fixture.dashboard, 0));
    TEST_ASSERT_NOT_NULL(data.upcoming());
    TEST_ASSERT_TRUE(decodePage(Source::Agenda, fixture.agenda, data.agenda));
    TEST_ASSERT_NULL(data.upcoming());
    TEST_ASSERT_TRUE(data.calendarStatus() == Status::Stale);
    Cache empty = data;
    empty.agenda = {};
    empty.today.next = {};
    static uint8_t expected[frameBytes], actual[frameBytes];
    for (auto theme : {Theme::Swiss, Theme::Retro}) {
        drawView(expected, {}, theme, &empty);
        drawView(actual, {}, theme, &data);
        TEST_ASSERT_EQUAL_MEMORY(expected, actual, frameBytes);
    }
    auto past = data.today.next;
    past.end.instant = data.instant;
    data.agenda.events.push_back(past);
    TEST_ASSERT_NULL(data.upcoming());
    data.agenda.updated.instant = data.today.calendar.updated.instant - 1;
    TEST_ASSERT_NOT_NULL(data.upcoming());
}

void test_forecast_expiry() {
    Fixture fixture;
    Sync sync(fixture);
    Navigation nav;
    fetch(sync, nav, 0);
    fixture.hourly.clear(); // Simulate a failed refresh during expiry.
    auto& p = sync.data.hourly;
    p.status = Status::Stale;
    for (int i = 0; i < 10; ++i) {
        auto& h = p.hours.emplace_back();
        h.time.instant = sync.data.instant - 3599 + i*3600;
    }
    nav.press(Button::Power, 0, {});
    nav.setRows(10, 0);
    nav.press(Button::Down, 1000, {});
    nav.press(Button::Down, 1000, {});
    auto revision = nav.view().revision;
    sync.poll(nav, 1000);
    TEST_ASSERT_EQUAL_INT(9, p.count());
    TEST_ASSERT_EQUAL_INT(1, nav.view().offset);
    TEST_ASSERT_GREATER_THAN(revision, nav.view().revision);
    revision = nav.view().revision;
    sync.poll(nav, 7201000);
    TEST_ASSERT_EQUAL_INT(7, p.count());
    TEST_ASSERT_EQUAL_INT(0, nav.view().offset);
    TEST_ASSERT_GREATER_THAN(revision, nav.view().revision);
    sync.data.tick(36000000);
    TEST_ASSERT_TRUE(p.hours.empty() && p.status == Status::Unavailable);
}

void test_unchanged_dashboard() {
    Fixture fixture;
    Sync sync(fixture);
    Navigation nav;
    fetch(sync, nav, 0);
    auto revision = nav.view().revision;
    fetch(sync, nav, 10000);
    TEST_ASSERT_EQUAL(revision, nav.view().revision);
    sync.poll(nav, 40000);
    TEST_ASSERT_GREATER_THAN(revision, nav.view().revision);
}

void test_unchanged_weather() {
    Fixture fixture;
    Sync sync(fixture);
    Navigation nav;
    fetch(sync, nav, 0);
    nav.press(Button::Power, 0, {});
    fetch(sync, nav, 0);
    TEST_ASSERT_EQUAL(1, sync.data.hourly.count());
    auto revision = nav.view().revision;
    fetch(sync, nav, 10000);
    fetch(sync, nav, 10000);
    TEST_ASSERT_EQUAL(revision, nav.view().revision);
    fixture.hourly.replace(fixture.hourly.find("stale"), 5, "fresh");
    fetch(sync, nav, 20000);
    fetch(sync, nav, 20000);
    TEST_ASSERT_GREATER_THAN(revision, nav.view().revision);
}

void test_unchanged_agenda() {
    Fixture fixture;
    Sync sync(fixture);
    Navigation nav;
    fetch(sync, nav, 0);
    nav.press(Button::Power, 0, {});
    nav.press(Button::Power, 0, {});
    fetch(sync, nav, 0);
    auto revision = nav.view().revision;
    fetch(sync, nav, 10000);
    fetch(sync, nav, 10000);
    TEST_ASSERT_EQUAL(revision, nav.view().revision);
    fixture.agenda.replace(fixture.agenda.find("Fair"), 4, "Book fair");
    fetch(sync, nav, 20000);
    fetch(sync, nav, 20000);
    TEST_ASSERT_GREATER_THAN(revision, nav.view().revision);
}

void test_fixture_session() {
    const auto port = std::atoi(std::getenv("MONO_TEST_PORT"));
    const auto* cert = std::getenv("MONO_TEST_CERT");
    const auto* token = std::getenv("MONO_DEVICE_KEY");
    Navigation nav;
    Client client(cert, token, port);
    Sync sync(client);
    phase("fresh");
    fetch(sync, nav, 0);
    TEST_ASSERT_TRUE(sync.data.today.calendar.status == Status::Fresh);
    TEST_ASSERT_TRUE(sync.data.today.weather.status == Status::Fresh);
    nav.press(Button::Power, 100, {});
    fetch(sync, nav, 100);
    TEST_ASSERT_EQUAL_INT(24, sync.data.hourly.count());
    nav.press(Button::Power, 200, {});
    fetch(sync, nav, 200);
    TEST_ASSERT_EQUAL_INT(4, sync.data.agenda.count());
    for (auto theme : {Theme::Swiss, Theme::Retro}) {
        for (auto screen : {Screen::Today, Screen::Weather, Screen::Agenda}) {
            View view{screen};
            if (screen == Screen::Weather) view.offset = 19;
            TEST_ASSERT_TRUE(showInitialView(window, view, theme, &sync.data));
            TEST_ASSERT_TRUE(matches(view, theme, &sync.data));
            TEST_ASSERT_FALSE(matches(View{screen}, theme));
        }
    }

    phase("offline");
    fetch(sync, nav, 61000);
    fetch(sync, nav, 61000);
    TEST_ASSERT_TRUE(sync.data.today.calendar.status == Status::Stale);
    TEST_ASSERT_TRUE(sync.data.today.weather.status == Status::Stale);
    TEST_ASSERT_TRUE(sync.data.hourly.status == Status::Stale);
    // The simulated 61 seconds can cross one forecast boundary.
    TEST_ASSERT_INT_WITHIN(1, 24, sync.data.hourly.count());
    TEST_ASSERT_TRUE(sync.data.hourly.hours.front().time.instant + 3600 > sync.data.instant);
    TEST_ASSERT_TRUE(sync.data.agenda.status == Status::Stale);
    TEST_ASSERT_EQUAL_INT(4, sync.data.agenda.count());
    phase("partial");
    fetch(sync, nav, 72000);
    fetch(sync, nav, 72000);
    TEST_ASSERT_TRUE(sync.data.today.calendar.status == Status::Stale);
    TEST_ASSERT_TRUE(sync.data.today.weather.status == Status::Fresh);
    TEST_ASSERT_EQUAL_INT(4, sync.data.agenda.count());
    phase("empty");
    fetch(sync, nav, 83000);
    fetch(sync, nav, 83000);
    TEST_ASSERT_TRUE(sync.data.today.calendar.status == Status::Fresh);
    TEST_ASSERT_TRUE(sync.data.agenda.status == Status::Fresh);
    TEST_ASSERT_EQUAL_INT(0, sync.data.agenda.count());
    TEST_ASSERT_NULL(sync.data.upcoming());

    Client unauthorized(cert, "wrong", port);
    Sync rejected(unauthorized);
    fetch(rejected, nav, 0);
    TEST_ASSERT_TRUE(rejected.data.date.empty());
    Client untrusted("missing.pem", token, port);
    Sync noTrust(untrusted);
    fetch(noTrust, nav, 0);
    TEST_ASSERT_TRUE(noTrust.data.date.empty());

    phase("stall");
    Navigation slow;
    Sync delayed(client);
    delayed.poll(slow, 0);
    delayed.poll(slow, 1);
    TEST_ASSERT_TRUE(delayed.busy());
    key(SDLK_SPACE);
    key(SDLK_UP);
    key(SDLK_UP);
    key(SDLK_F1);
    key(SDLK_ESCAPE);
    TEST_ASSERT_TRUE(runEventLoop(window, slow, 0, Theme::Retro, &delayed));
    TEST_ASSERT_TRUE(slow.view().screen == Screen::Music);
    TEST_ASSERT_TRUE(slow.view().asleep);
    TEST_ASSERT_FALSE(delayed.busy());
}

int main() {
    UNITY_BEGIN();
    if (std::getenv("MONO_TEST_PORT") && std::getenv("MONO_TEST_CERT")) RUN_TEST(test_fixture_session);
    RUN_TEST(test_screen_readback);
    RUN_TEST(test_sleeping_resets);
    RUN_TEST(test_authoritative_agenda);
    RUN_TEST(test_forecast_expiry);
    RUN_TEST(test_unchanged_dashboard);
    RUN_TEST(test_unchanged_agenda);
    RUN_TEST(test_unchanged_weather);
    RUN_TEST(test_client_lifecycle);
    RUN_TEST(test_exposure_preserves_visible_frame_during_slow_refresh);
    RUN_TEST(test_slow_refresh_finishes_at_latest_destination);
    RUN_TEST(test_keyboard_playback_and_wake);
    RUN_TEST(test_retro_playback_and_wake);
    RUN_TEST(test_morning_before_idle_reset);
    return UNITY_END();
}
