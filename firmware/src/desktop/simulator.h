#pragma once

#include "navigation.h"
#include <SDL2/SDL.h>

bool showInitialView(SDL_Window* window, const mono::View& view);
bool runEventLoop(SDL_Window* window, mono::Navigation& nav, uint32_t refreshMs);
