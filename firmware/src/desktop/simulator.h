#pragma once

#include "application.h"
#include <SDL2/SDL.h>

bool presentFrame(SDL_Window* window, const uint8_t* frame);
bool startDisplay(SDL_Window* window, mono::Application& app, mono::Theme theme = mono::Theme::Swiss);
bool runEventLoop(SDL_Window* window, mono::Application& app, uint32_t refreshMs, mono::Theme theme = mono::Theme::Swiss);
