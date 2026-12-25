#pragma once

#include <cstdint>

namespace mono {
enum class Screen { Today, Weather, Agenda, Music, NowPlaying };
enum class Playback { Stopped, Playing, Paused };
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
    Playback playback = Playback::Stopped;
    bool asleep = false;
    unsigned revision = 0;
    bool refreshing = false;
};

constexpr int rows = 5;
constexpr int pageStep = rows - 1;
// The first page holds five rows. Every later page adds up to four.
constexpr int pageCount(int count) {
    if (count <= 0) return 0;
    if (count <= rows) return 1;
    return 1 + (count - rows + pageStep - 1) / pageStep;
}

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
    void noteInput(uint64_t now) { idleReset = false; lastInput = now; }
    void setRefreshing(bool active) {
        if (current.refreshing != active) {
            current.refreshing = active;
            redraw();
        }
    }
    void redraw() { ++current.revision; }

private:
    void go(Screen screen);
    int forecastRows = 0, eventRows = 0;
    Timing timing;
    View current;
    uint64_t lastInput = 0;
    uint64_t navigateUntil = 0;
    bool off = false, idleReset = false;
};
}
