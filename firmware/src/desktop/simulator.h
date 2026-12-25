#pragma once

#include "navigation.h"
#include "sync.h"
#include "frame.h"
#include <SDL2/SDL.h>

bool showInitialView(SDL_Window* window, const mono::View& view, mono::Theme theme = mono::Theme::Swiss, const mono::Cache* data = nullptr);
bool runEventLoop(SDL_Window* window, mono::Navigation& nav, uint32_t refreshMs, mono::Theme theme = mono::Theme::Swiss, mono::Sync* sync = nullptr);
