#include "frame.h"

#include <SDL2/SDL.h>
#include <unity.h>

bool runEventLoop(SDL_Window* window);

static SDL_Window* window;

void setUp() {
    TEST_ASSERT_EQUAL_INT(0, SDL_Init(SDL_INIT_VIDEO));
    window = SDL_CreateWindow("mono test", 0, 0, mono::width, mono::height, SDL_WINDOW_HIDDEN);
    TEST_ASSERT_NOT_NULL(window);
}

void tearDown() {
    SDL_DestroyWindow(window);
    SDL_Quit();
}

void test_exposure_restores_startup_screen() {
    auto* surface = SDL_GetWindowSurface(window);
    TEST_ASSERT_NOT_NULL(surface);
    const auto white = SDL_MapRGB(surface->format, 255, 255, 255);
    TEST_ASSERT_EQUAL_INT(0, SDL_FillRect(surface, nullptr, white));

    SDL_Event event{};
    event.type = SDL_WINDOWEVENT;
    event.window.windowID = SDL_GetWindowID(window);
    event.window.event = SDL_WINDOWEVENT_EXPOSED;
    TEST_ASSERT_EQUAL_INT(1, SDL_PushEvent(&event));
    event.type = SDL_QUIT;
    TEST_ASSERT_EQUAL_INT(1, SDL_PushEvent(&event));
    TEST_ASSERT_TRUE(runEventLoop(window));

    // The top left of the wordmark should be black again.
    surface = SDL_GetWindowSurface(window);
    TEST_ASSERT_NOT_NULL(surface);
    TEST_ASSERT_EQUAL_INT(4, surface->format->BytesPerPixel);
    const auto* pixels = static_cast<const Uint32*>(surface->pixels);
    TEST_ASSERT_EQUAL_UINT32(SDL_MapRGB(surface->format, 0, 0, 0), pixels[346 * surface->pitch / 4 + 64]);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_exposure_restores_startup_screen);
    return UNITY_END();
}
