#include "fixtures.h"
#include <cstdio>
#include <cstdlib>
#include "desktop/client.h"
#include "frame.h"

#include <SDL2/SDL.h>
#include <unity.h>

#include "desktop/simulator.h"
using namespace mono;

static SDL_Window* window;

static bool showInitialView(SDL_Window* window, const View& view, Theme theme = Theme::Swiss, const Cache& data = fixtures()) {
    static uint8_t frame[frameBytes];
    drawView(frame, view, theme, data);
    return presentFrame(window, frame);
}

void setUp() {
    TEST_ASSERT_EQUAL_INT(0, SDL_Init(SDL_INIT_VIDEO));
    window = SDL_CreateWindow("mono test", 0, 0, mono::width, mono::height, SDL_WINDOW_HIDDEN);
    TEST_ASSERT_NOT_NULL(window);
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

static bool matches(const View& view, Theme theme = Theme::Swiss, const Cache& data = fixtures()) {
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
            TEST_ASSERT_TRUE(showInitialView(window, view, theme, data));
            TEST_ASSERT_TRUE(matches(view, theme, data));
        }
    }
}

void test_exposure_preserves_visible_frame_during_slow_refresh() {
    Application app;
    TEST_ASSERT_TRUE(startDisplay(window, app));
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
    TEST_ASSERT_TRUE(runEventLoop(window, app, 2000));
    TEST_ASSERT_TRUE(app.view().screen == Screen::Music);
    TEST_ASSERT_TRUE(matches(View{}));
}

void test_slow_refresh_finishes_at_latest_destination() {
    Application app;
    TEST_ASSERT_TRUE(startDisplay(window, app));
    key(SDLK_SPACE);
    key(SDLK_UP);
    key(SDLK_UP);
    key(SDLK_F1); // Finish Weather and start sleeping Music.
    key(SDLK_F1); // Finish Music without another input.
    key(SDLK_ESCAPE);
    TEST_ASSERT_TRUE(runEventLoop(window, app, 2000));
    TEST_ASSERT_TRUE(app.view().screen == Screen::Music);
    TEST_ASSERT_TRUE(app.view().asleep);
    TEST_ASSERT_TRUE(matches(app.view()));
}

void playbackAndWake(Theme theme) {
    Application app;
    TEST_ASSERT_TRUE(startDisplay(window, app, theme));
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
    TEST_ASSERT_TRUE(runEventLoop(window, app, 0, theme));
    TEST_ASSERT_TRUE(app.poweredOff());
    TEST_ASSERT_FALSE(app.view().asleep);
    TEST_ASSERT_TRUE(app.view().screen == Screen::NowPlaying);
    TEST_ASSERT_TRUE(app.view().playback == Playback::Paused);
    TEST_ASSERT_EQUAL(5, app.view().album);
    TEST_ASSERT_TRUE(matches(app.view(), theme));
}

void test_keyboard_playback_and_wake() {
    playbackAndWake(Theme::Swiss);
}

void test_retro_playback_and_wake() {
    playbackAndWake(Theme::Retro);
}

void test_morning_before_idle_reset() {
    Application app;
    TEST_ASSERT_TRUE(startDisplay(window, app));
    for (int i = 0; i < 20; ++i) key(SDLK_F2);
    key(SDLK_F1);
    key(SDLK_SPACE);
    key(SDLK_SPACE);
    key(SDLK_F3);
    key(SDLK_ESCAPE);
    TEST_ASSERT_TRUE(runEventLoop(window, app, 0));
    TEST_ASSERT_TRUE(app.view().asleep);
    TEST_ASSERT_TRUE(app.view().screen == Screen::Today);
    TEST_ASSERT_TRUE(matches(app.view()));
}

void test_client_lifecycle() {
    TEST_ASSERT_FALSE(Client("test.pem", nullptr).valid());
    TEST_ASSERT_FALSE(Client("test.pem", "bad\nheader").valid());
    Client client("test.pem", "synthetic");
    TEST_ASSERT_TRUE(client.valid());
    TEST_ASSERT_FALSE(client.requestRefresh(Source::Dashboard));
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

static void fetch(Sync& sync, Navigation& nav, uint64_t now, bool refresh = false) {
    sync.poll(nav, now, refresh);
    const auto start = SDL_GetTicks64();
    while (sync.busy() && SDL_GetTicks64() - start < 6000) {
        SDL_Delay(2);
        sync.poll(nav, now);
    }
    TEST_ASSERT_FALSE(sync.busy());
}

static void waitForRefresh(Sync& sync, Navigation& nav, uint64_t& now) {
    // Skip to the first read, then let Sync schedule retries in real time.
    const auto firstRead = now + 1000;
    const auto start = SDL_GetTicks64();
    while (nav.view().refreshing) {
        const auto elapsed = SDL_GetTicks64() - start;
        TEST_ASSERT_TRUE_MESSAGE(elapsed < 20000, "Timed out waiting for provider refresh");
        now = firstRead + elapsed;
        sync.poll(nav, now);
        SDL_Delay(2);
    }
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
    uint64_t now = 110;
    fetch(sync, nav, now, true);
    TEST_ASSERT_TRUE(nav.view().refreshing && sync.data.hourly.status == Status::Stale);
    TEST_ASSERT_TRUE(sync.data.today.calendar.status == Status::Fresh);
    TEST_ASSERT_EQUAL_INT(24, sync.data.hourly.count());
    waitForRefresh(sync, nav, now);
    TEST_ASSERT_TRUE(sync.data.hourly.status == Status::Fresh);
    fetch(sync, nav, now); // Refresh the daily summary from the local cache.
    nav.press(Button::Power, now, {});
    fetch(sync, nav, now);
    fetch(sync, nav, now, true);
    TEST_ASSERT_TRUE(nav.view().refreshing && sync.data.agenda.status == Status::Stale);
    TEST_ASSERT_TRUE(sync.data.today.weather.status == Status::Fresh);
    waitForRefresh(sync, nav, now);
    TEST_ASSERT_TRUE(sync.data.agenda.status == Status::Fresh);
    fetch(sync, nav, now);
    TEST_ASSERT_EQUAL_INT(4, sync.data.agenda.count());
    for (auto theme : {Theme::Swiss, Theme::Retro}) {
        for (auto screen : {Screen::Today, Screen::Weather, Screen::Agenda}) {
            View view{screen};
            if (screen == Screen::Weather) view.offset = 20;
            TEST_ASSERT_TRUE(showInitialView(window, view, theme, sync.data));
            TEST_ASSERT_TRUE(matches(view, theme, sync.data));
            TEST_ASSERT_FALSE(matches(View{screen}, theme));
        }
    }

    phase("offline");
    now += 60000;
    fetch(sync, nav, now);
    fetch(sync, nav, now);
    TEST_ASSERT_TRUE(sync.data.today.calendar.status == Status::Stale);
    TEST_ASSERT_TRUE(sync.data.today.weather.status == Status::Stale);
    TEST_ASSERT_TRUE(sync.data.hourly.status == Status::Stale);
    // The simulated minute can cross one forecast boundary.
    TEST_ASSERT_INT_WITHIN(1, 24, sync.data.hourly.count());
    TEST_ASSERT_TRUE(sync.data.hourly.hours.front().time.instant + 3600 > sync.data.instant);
    TEST_ASSERT_TRUE(sync.data.agenda.status == Status::Stale);
    TEST_ASSERT_EQUAL_INT(4, sync.data.agenda.count());
    phase("partial");
    now += 11000;
    fetch(sync, nav, now);
    fetch(sync, nav, now);
    TEST_ASSERT_TRUE(sync.data.today.calendar.status == Status::Stale);
    TEST_ASSERT_TRUE(sync.data.today.weather.status == Status::Fresh);
    TEST_ASSERT_EQUAL_INT(4, sync.data.agenda.count());
    phase("empty");
    now += 11000;
    fetch(sync, nav, now);
    fetch(sync, nav, now);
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
    Sync delayed(client);
    Application slow(&delayed);
    TEST_ASSERT_TRUE(startDisplay(window, slow, Theme::Retro));
    slow.update(0);
    slow.update(0);
    TEST_ASSERT_TRUE(delayed.busy());
    key(SDLK_SPACE);
    key(SDLK_UP);
    key(SDLK_UP);
    key(SDLK_F1);
    key(SDLK_ESCAPE);
    TEST_ASSERT_TRUE(runEventLoop(window, slow, 0, Theme::Retro));
    TEST_ASSERT_TRUE(slow.view().screen == Screen::Music);
    TEST_ASSERT_TRUE(slow.view().asleep);
    TEST_ASSERT_FALSE(delayed.busy());
}

int main() {
    UNITY_BEGIN();
    if (std::getenv("MONO_TEST_PORT") && std::getenv("MONO_TEST_CERT")) RUN_TEST(test_fixture_session);
    RUN_TEST(test_screen_readback);
    RUN_TEST(test_client_lifecycle);
    RUN_TEST(test_exposure_preserves_visible_frame_during_slow_refresh);
    RUN_TEST(test_slow_refresh_finishes_at_latest_destination);
    RUN_TEST(test_keyboard_playback_and_wake);
    RUN_TEST(test_retro_playback_and_wake);
    RUN_TEST(test_morning_before_idle_reset);
    return UNITY_END();
}
