#pragma once

#include "navigation.h"
#include "frame.h"
#include <SDL2/SDL.h>

bool showInitialView(SDL_Window* window, const mono::View& view, mono::Theme theme = mono::Theme::Swiss);
bool runEventLoop(SDL_Window* window, mono::Navigation& nav, uint32_t refreshMs, mono::Theme theme = mono::Theme::Swiss);
