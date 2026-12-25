#pragma once

#include <cstdint>

namespace mono {
enum class Screen { Today, Weather, Agenda, Music, NowPlaying };
enum class Button { Power, Up, Down, First, Second, Third, Fourth, LongPower };

struct Timing {
    uint32_t navigationMs = 1000;
    uint32_t sleepMs = 600000;
    uint32_t resetMs = 3600000;
};

struct View {
    Screen screen = Screen::Today;
    int offset = 0;
    int suggestions = 0;
    int album = 0;
    bool paused = false;
    bool asleep = false;
    unsigned revision = 0;
};

constexpr int rows = 5;
constexpr int weatherCount = 10;
constexpr int agendaCount = 8;
constexpr int albumCount = 6;

class Navigation {
public:
    // Monotonic milliseconds since startup. The clock adapter signals each local morning.
    explicit Navigation(Timing timing = {}) : timing(timing) {}
    void tick(uint64_t now, bool morning = false);
    void press(Button button, uint64_t now, const View& visible);
    const View& view() const { return current; }
    bool poweredOff() const { return off; }
    void setRows(int forecast, int events, int elapsedHours = 0);
    void redraw() { ++current.revision; }

private:
    void go(Screen screen);
    int forecastRows = weatherCount, eventRows = agendaCount;
    Timing timing;
    View current;
    uint64_t lastInput = 0;
    uint64_t navigateUntil = 0;
    bool off = false, idleReset = false;
};
}
