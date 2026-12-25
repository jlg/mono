#include "client.h"
#include "frame.h"
#include "refresh.h"
#include "simulator.h"

#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <cstring>

namespace {
using namespace mono;

// Only the desktop keeps expanded pixels for window exposure during a transfer.
uint32_t pixels[height][width];
uint8_t frame[frameBytes];

void expand() {
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            pixels[y][x] = isWhite(frame, x, y) ? 0xffffffff : 0xff000000;
        }
    }
}

bool present(SDL_Window* window) {
    auto* surface = SDL_GetWindowSurface(window);
    if (!surface) return false;
    if (SDL_LockSurface(surface) != 0) {
        return false;
    }
    const int result = SDL_ConvertPixels(mono::width, mono::height, SDL_PIXELFORMAT_ARGB8888,
                                         pixels, sizeof(pixels[0]), surface->format->format,
                                         surface->pixels, surface->pitch);
    SDL_UnlockSurface(surface);
    return result == 0 && SDL_UpdateWindowSurface(window) == 0;
}

constexpr uint64_t hour = 3600000;
constexpr uint64_t day = 24 * hour;
// The synthetic local clock starts at 09:00. Its first 06:00 is 21 hours later.
uint64_t morningCount(uint64_t ms) {
    return (ms + 3 * hour) / day;
}
}

bool showInitialView(SDL_Window* window, const View& view, Theme theme, const Cache* data) {
    drawView(frame, view, theme, data);
    expand();
    return present(window);
}

bool runEventLoop(SDL_Window* window, Navigation& nav, uint32_t refreshMs, Theme theme, Sync* sync) {
    Refresh transfer;
    const auto start = SDL_GetTicks64();
    uint64_t advance = 0, due = 0, previous = 0;
    while (!nav.poweredOff()) {
        SDL_Event event{};
        const bool received = SDL_WaitEventTimeout(&event, 16);
        const auto key = received && event.type == SDL_KEYDOWN && !event.key.repeat
                             ? event.key.keysym.sym : SDLK_UNKNOWN;
        if (key == SDLK_ESCAPE || (received && event.type == SDL_QUIT)) return true;
        if (key == SDLK_F1) advance += 600000;
        if (key == SDLK_F2) advance += hour;
        const bool synced = sync && !sync->data.date.empty();
        auto now = SDL_GetTicks64() - start + advance;
        if (key == SDLK_F3) {
            auto jump = synced ? sync->data.untilMorning(now) : day - (now + 3*hour) % day;
            advance += jump;
            now += jump;
        }
        bool morning = synced ? sync->data.untilMorning(previous) <= now - previous :
                                morningCount(now) != morningCount(previous);
        nav.tick(now, morning);
        previous = now;

        if (now >= due && transfer.finish()) {
            expand();
            if (!present(window)) return false;
        } else if (received && event.type == SDL_WINDOWEVENT &&
                   event.window.event == SDL_WINDOWEVENT_EXPOSED && !present(window)) {
            return false;
        }

        const auto press = [&](Button button) { nav.press(button, now, transfer.shown()); };
        switch (key) {
        case SDLK_SPACE: press(Button::Power); break;
        case SDLK_UP: press(Button::Up); break;
        case SDLK_DOWN: press(Button::Down); break;
        case SDLK_1: press(Button::First); break;
        case SDLK_2: press(Button::Second); break;
        case SDLK_3: press(Button::Third); break;
        case SDLK_4: press(Button::Fourth); break;
        case SDLK_p: press(Button::LongPower); break;
        }
        if (sync) sync->poll(nav, now, key == SDLK_r);
        if (transfer.begin(nav.view())) {
            drawView(frame, nav.view(), theme, sync ? &sync->data : nullptr);
            due = now + refreshMs;
            if (!refreshMs) {
                transfer.finish();
                expand();
                if (!present(window)) return false;
            }
        }
    }
    return true;
}

#ifndef PIO_UNIT_TESTING
int main(int argc, char** argv) {
    Theme theme = Theme::Swiss;
    bool once = false;
    const char* cert = nullptr;
    uint32_t refreshMs = 0;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--connect") == 0 && i+1 < argc) {
            cert = argv[++i];
            continue;
        }
        if (std::strcmp(argv[i], "--once") == 0) {
            once = true;
            continue;
        }
        if (std::strcmp(argv[i], "--theme") == 0 && i + 1 < argc) {
            const char* value = argv[++i];
            if (std::strcmp(value, "swiss") == 0) {
                theme = Theme::Swiss;
                continue;
            }
            if (std::strcmp(value, "retro") == 0) {
                theme = Theme::Retro;
                continue;
            }
        } else if (std::strcmp(argv[i], "--refresh-ms") == 0 && i + 1 < argc) {
            const char* value = argv[++i];
            const auto* end = value + std::strlen(value);
            auto result = std::from_chars(value, end, refreshMs);
            if (result.ec == std::errc{} && result.ptr == end) continue;
        }
        std::fprintf(stderr, "Usage: %s [--once] [--connect CERT] [--theme swiss|retro] [--refresh-ms N]\n", argv[0]);
        return 2;
    }
    std::unique_ptr<Client> client;
    std::unique_ptr<Sync> sync;
    if (cert) {
        client = std::make_unique<Client>(cert, std::getenv("MONO_DEVICE_KEY"));
        if (!client->valid()) {
            std::fprintf(stderr, "Check MONO_DEVICE_KEY and the fixture certificate path.\n");
            return 2;
        }
        sync = std::make_unique<Sync>(*client);
    }
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr, "SDL initialization failed: %s\n", SDL_GetError());
        return 1;
    }
    auto* window = SDL_CreateWindow("mono", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                    mono::width, mono::height, 0);
    Navigation nav;
    if (once && sync) {
        do {
            sync->poll(nav, SDL_GetTicks64());
            SDL_Delay(5);
        } while (sync->busy());
    }
    const bool ok = window && showInitialView(window, nav.view(), theme, sync ? &sync->data : nullptr) &&
                    (once || runEventLoop(window, nav, refreshMs, theme, sync.get()));
    if (!ok) {
        std::fprintf(stderr, "SDL display failed: %s\n", SDL_GetError());
    }
    SDL_DestroyWindow(window);
    SDL_Quit();
    if (once && sync && sync->data.date.empty()) {
        std::fprintf(stderr, "Dashboard request failed.\n");
        return 1;
    }
    return ok ? 0 : 1;
}
#endif
