#include "navigation.h"

#include <algorithm>

namespace mono {
void Navigation::setRows(int forecast, int events, int elapsedHours) {
    forecastRows = forecast;
    eventRows = events;
    int count = current.screen == Screen::Weather ? forecastRows : eventRows;
    int offset = current.offset - (current.screen == Screen::Weather ? elapsedHours : 0);
    offset = std::clamp(offset, 0, std::max(0, count - rows));
    if (current.offset != offset) {
        current.offset = offset;
        redraw();
    }
}

void Navigation::go(Screen screen) {
    current.screen = screen;
    current.offset = 0;
    ++current.revision;
}

void Navigation::tick(uint64_t now, bool morning) {
    if (off) return;
    const auto idle = now - lastInput;
    if (idle >= timing.sleepMs && !current.asleep) {
        current.asleep = true;
        navigateUntil = 0;
        ++current.revision;
    }
    if (morning || (!idleReset && idle >= timing.resetMs)) {
        idleReset = true;
        navigateUntil = 0;
        if (current.screen != Screen::Today || current.asleep) go(Screen::Today);
    }
}

void Navigation::press(Button button, uint64_t now, const View& visible) {
    if (off) return;
    tick(now);
    if (button == Button::LongPower) {
        off = true;
        return;
    }
    if (current.asleep) {
        if (button == Button::Power) {
            idleReset = false;
            lastInput = now;
            current.asleep = false;
            ++current.revision;
        }
        return;
    }
    idleReset = false;
    lastInput = now;
    const bool arrow = button == Button::Up || button == Button::Down;
    if (button == Button::Power || (arrow && now < navigateUntil)) {
        const int index = static_cast<int>(std::min(current.screen, Screen::Music));
        go(static_cast<Screen>((index + (button == Button::Up ? 3 : 1)) % 4));
        navigateUntil = now + timing.navigationMs;
        return;
    }
    if (arrow) {
        const int count = current.screen == Screen::Weather ? forecastRows :
                          current.screen == Screen::Agenda ? eventRows : 0;
        if (count <= rows) return;
        const int next = std::clamp(current.offset + (button == Button::Up ? -1 : 1), 0, count - rows);
        if (next != current.offset) {
            current.offset = next;
            ++current.revision;
        }
        return;
    }

    // A redraw can change the pending suggestions before the new labels are visible.
    if (visible.asleep || visible.screen != current.screen) return;
    if (current.screen == Screen::Music) {
        if (button == Button::Fourth) {
            current.suggestions ^= 1;
            ++current.revision;
        } else {
            const int slot = static_cast<int>(button) - static_cast<int>(Button::First);
            current.album = visible.suggestions * 3 + slot;
            current.paused = false;
            go(Screen::NowPlaying);
        }
    } else if (current.screen == Screen::NowPlaying && visible.album == current.album) {
        if (button == Button::First) {
            current.paused = !visible.paused;
            ++current.revision;
        } else if (button == Button::Fourth) {
            go(Screen::Music);
        }
    }
}
}
