#include "frame.h"

#include <SDL2/SDL.h>
#include <cstdio>
#include <cstring>

static bool showStartup(SDL_Window* window) {
    auto* surface = SDL_GetWindowSurface(window);
    if (!surface) {
        return false;
    }

    static uint8_t frame[mono::frameBytes];
    static uint32_t pixels[mono::height][mono::width];
    mono::drawStartup(frame);
    for (int y = 0; y < mono::height; ++y) {
        for (int x = 0; x < mono::width; ++x) {
            pixels[y][x] = mono::isWhite(frame, x, y) ? 0xffffffff : 0xff000000;
        }
    }

    if (SDL_LockSurface(surface) != 0) {
        return false;
    }
    const int result = SDL_ConvertPixels(mono::width, mono::height, SDL_PIXELFORMAT_ARGB8888,
                                         pixels, sizeof(pixels[0]), surface->format->format,
                                         surface->pixels, surface->pitch);
    SDL_UnlockSurface(surface);
    return result == 0 && SDL_UpdateWindowSurface(window) == 0;
}

bool runEventLoop(SDL_Window* window) {
    while (true) {
        SDL_Event event;
        if (!SDL_WaitEvent(&event)) {
            return false;
        }
        if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_EXPOSED &&
            !showStartup(window)) {
            return false;
        }
        if (event.type == SDL_QUIT || (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE)) {
            break;
        }
    }
    return true;
}

#ifndef PIO_UNIT_TESTING
int main(int argc, char** argv) {
    const bool once = argc == 2 && std::strcmp(argv[1], "--once") == 0;
    if (argc > 1 && !once) {
        std::fprintf(stderr, "Usage: %s [--once]\n", argv[0]);
        return 2;
    }
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr, "SDL initialization failed: %s\n", SDL_GetError());
        return 1;
    }
    auto* window = SDL_CreateWindow("mono", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                    mono::width, mono::height, 0);
    const bool ok = window && showStartup(window) && (once || runEventLoop(window));
    if (!ok) {
        std::fprintf(stderr, "SDL display failed: %s\n", SDL_GetError());
    }
    SDL_DestroyWindow(window);
    SDL_Quit();
    return ok ? 0 : 1;
}
#endif
