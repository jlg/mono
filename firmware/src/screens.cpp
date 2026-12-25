#include "frame.h"
#include "navigation.h"

#include <FreeInkUIDisplayTarget.h>
#include <cstring>
#include <iterator>

namespace mono {
namespace {
using namespace freeink::ui;

struct Hour { const char* time; const char* condition; const char* temperature; const char* rain; };
constexpr Hour forecast[] = {
    {"09:00", "Sunny", "16 C", "0%"},
    {"10:00", "Sunny", "17 C", "0%"},
    {"11:00", "Cloudy", "18 C", "10%"},
    {"12:00", "Cloudy", "19 C", "20%"},
    {"13:00", "Showers", "19 C", "60%"},
    {"14:00", "Showers", "18 C", "50%"},
    {"15:00", "Cloudy", "18 C", "20%"},
    {"16:00", "Sunny", "17 C", "0%"},
    {"17:00", "Sunny", "16 C", "0%"},
    {"18:00", "Clear", "14 C", "0%"},
};
constexpr const char* events[] = {
    "All day         Book fair", "09:30           Studio meeting", "10:30           Coffee with Ana",
    "11:15           Design review", "12:30           Lunch", "14:00           Workshop",
    "16:00           Piano lesson", "18:30           Dinner",
};
struct Album { const char* title; const char* artist; const char* track; };
constexpr Album albums[] = {
    {"Low Tide", "Clara Vale", "Harbour Lights"}, {"Night Bus", "North Loop", "Last Stop"},
    {"Garden Radio", "Mira", "Sunflowers"}, {"Air Mail", "Silver Pine", "Paper Wings"},
    {"Still Water", "Dune Club", "Salt Lake"}, {"Daybreak", "Nuno Luz", "First Train"},
};
static_assert(std::size(forecast) == weatherCount && std::size(events) == agendaCount);
static_assert(std::size(albums) == albumCount);

void label(DisplayTarget& target, int y, const char* value, bool bold = false, int x = 32, int w = 464) {
    TextStyle style;
    style.bold = bold;
    target.text({int16_t(x), int16_t(y), int16_t(w), 40}, value, style);
}

void moon(DisplayTarget& target) {
    for (int16_t y = -14; y <= 14; ++y) {
        for (int16_t x = -14; x <= 14; ++x) {
            if (x*x + y*y <= 196 && (x-7)*(x-7) + (y+5)*(y+5) > 169) {
                target.fill({int16_t(480+x), int16_t(49+y), 1, 1}, Paint::solid(Color::Black));
            }
        }
    }
}
}

void drawView(uint8_t* frame, const View& view) {
    std::memset(frame, 0xff, frameBytes);
    DisplayTarget target(frame, height, width, stride, Orientation::Portrait);
    constexpr const char* titles[] = {"TODAY", "WEATHER", "AGENDA", "MUSIC", "NOW PLAYING"};
    label(target, 32, titles[static_cast<int>(view.screen)], true);
    target.fill({32, 90, 464, 3}, Paint::solid(Color::Black));
    if (view.asleep) moon(target);

    switch (view.screen) {
    case Screen::Today:
        label(target, 138, "Lisbon    /    09:00");
        label(target, 240, "UP NEXT", true);
        label(target, 300, events[1]);
        target.fill({32, 405, 464, 1}, Paint::solid(Color::Black));
        label(target, 460, "Sunny     16 C", true);
        label(target, 530, "12 to 19 C     /     Rain 60%");
        label(target, 600, "Sunset at 18:12");
        break;
    case Screen::Weather:
    case Screen::Agenda:
        for (int i = 0; i < rows; ++i) {
            const int index = view.offset + i;
            const int y = 145 + i * 120;
            if (view.screen == Screen::Weather) {
                const auto& hour = forecast[index];
                label(target, y, hour.time, false, 32, 96);
                label(target, y, hour.condition, false, 148, 150);
                label(target, y, hour.temperature, false, 310, 90);
                label(target, y, hour.rain, false, 420, 76);
            } else {
                label(target, y, events[index]);
            }
            target.fill({32, int16_t(217 + i * 120), 464, 1}, Paint::solid(Color::Black));
        }
        break;
    case Screen::Music:
        for (int i = 0; i < 3; ++i) {
            const auto& album = albums[3 * view.suggestions + i];
            const char number[] = {char('1' + i), 0};
            label(target, 157 + 180 * i, number, true);
            label(target, 157 + 180 * i, album.title, true, 96, 400);
            label(target, 207 + 180 * i, album.artist, false, 96, 400);
            label(target, 723, number, true, i * 132 + 58, 60);
        }
        label(target, 723, "Redraw", true, 410, 118);
        break;
    case Screen::NowPlaying: {
        const auto& album = albums[view.album];
        label(target, 180, view.paused ? "PAUSED" : "PLAYING");
        label(target, 290, album.track, true);
        label(target, 355, album.artist);
        label(target, 420, album.title);
        label(target, 723, view.paused ? "Resume" : "Pause", true, 16, 120);
        label(target, 723, "Albums", true, 410, 118);
        break;
    }
    }
}
}
