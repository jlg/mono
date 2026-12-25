#include "cache.h"
#include "frame.h"
#include "navigation.h"
#include "fonts/themes.h"

#include <FreeInkUIDisplayTarget.h>
#include <cstdlib>
#include <cstring>
#include <iterator>

namespace mono {
namespace {
using namespace freeink::ui;

enum class Icon { Sun, Cloud, Rain, Drop, Sunset, Moon, Shuffle };
struct Hour { const char* time; Icon icon; const char* temperature; const char* rain; };
constexpr Hour forecast[] = {
    {"09:00", Icon::Sun, "16°", "0%"},
    {"10:00", Icon::Sun, "17°", "0%"},
    {"11:00", Icon::Cloud, "18°", "10%"},
    {"12:00", Icon::Cloud, "19°", "20%"},
    {"13:00", Icon::Rain, "19°", "60%"},
    {"14:00", Icon::Rain, "18°", "50%"},
    {"15:00", Icon::Cloud, "18°", "20%"},
    {"16:00", Icon::Sun, "17°", "0%"},
    {"17:00", Icon::Sun, "16°", "0%"},
    {"18:00", Icon::Moon, "14°", "0%"},
};
struct Event { const char* time; const char* title; };
constexpr Event events[] = {
    {"All day", "Book fair"}, {"09:00", "Studio meeting"}, {"10:30", "Coffee with Ana"},
    {"11:15", "Reunião de planeamento em São João da Madeira"},
    {"12:30", "Lunch"}, {"14:00", "Workshop"}, {"16:00", "Piano lesson"}, {"18:30", "Dinner"},
};
constexpr int active = 1;
struct Album { const char* title; const char* artist; const char* track; };
constexpr Album albums[] = {
    {"Low Tide", "Clara Vale", "Harbour Lights"}, {"Night Bus", "North Loop", "Last Stop"},
    {"Garden Radio", "Mira", "Sunflowers"}, {"Air Mail", "Silver Pine", "Paper Wings"},
    {"Água e Luz", "Inês Silva", "Coração"},
    {"Daybreak", "Nuno Luz", "The First Train Across the River at Dawn"},
};
static_assert(std::size(forecast) == weatherCount && std::size(events) == agendaCount);
static_assert(std::size(albums) == albumCount);

enum Font : FontId { Small, Body, Title, Clock };
using Align = TextAlign;

Rect box(int x, int y, int w, int h) {
    return {int16_t(x), int16_t(y), int16_t(w), int16_t(h)};
}

// Icons use coordinates from -50 to 50. Retro samples them on a coarser grid.
bool ink(Icon icon, int x, int y) {
    const int a = std::abs(x), b = std::abs(y);
    const int r = x*x + y*y;
    switch (icon) {
    case Icon::Shuffle: {
        // Leave a gap in the descending path where the two arrows cross.
        const int bend = x + 6;
        if (x >= 26 && std::abs(b-22) <= 45-x) return true;
        if (std::abs(bend) >= 22) return x <= 32 && std::abs(b-22) <= 5;
        return std::abs(y+bend) <= 7 ||
               (std::abs(y+bend) >= 18 && std::abs(y-bend) <= 7);
    }
    case Icon::Sun:
    case Icon::Sunset:
        if (icon == Icon::Sunset && y >= 0) return y < 8 || (y >= 16 && y < 23 && a < 36);
        return (r >= 20*20 && r <= 27*27) ||
               (r >= 33*33 && (a <= 3 || b <= 3 || std::abs(a-b) <= 4) && r <= 50*50);
    case Icon::Moon:
        return r < 48*48 && (x-21)*(x-21) + (y+15)*(y+15) > 42*42;
    case Icon::Drop:
        if (y < 0) return std::abs(2*a - y - 53) <= 7 && y > -48;
        return x*x + (y-13)*(y-13) <= 33*33 && x*x + (y-13)*(y-13) >= 25*25;
    case Icon::Rain:
        if (y > 17) {
            const int dx = std::abs(x + (y-30)/3);
            return y < 46 && (dx <= 4 || std::abs(dx-25) <= 4);
        }
        [[fallthrough]];
    case Icon::Cloud: {
        const int v = y + (icon == Icon::Rain ? 10 : 0);
        auto cloud = [&](int inset) {
            return (a <= 26 && v >= 0 && v <= 22-inset) ||
                   (a-26)*(a-26) + v*v <= (22-inset)*(22-inset) ||
                   x*x + (v+12)*(v+12) <= (26-inset)*(26-inset);
        };
        return cloud(0) && !cloud(8);
    }
    }
    return false;
}

class ScreenPainter {
public:
    ScreenPainter(uint8_t* frame, Theme theme)
        : target(frame, height, width, stride, Orientation::Portrait), retro(theme == Theme::Retro) {
        target.setFont(Small, retro ? fonts::retroSmall : fonts::swissSmall);
        target.setFont(Body, retro ? fonts::retroBody : fonts::swissBody);
        target.setFont(Title, retro ? fonts::retroTitle : fonts::swissTitle);
        target.setFont(Clock, retro ? fonts::retroClock : fonts::swissClock);
    }

    void paint(const View& view, const Cache* data);

private:
    DisplayTarget target;
    const bool retro;

    void fill(Rect area, bool white = false) {
        target.fill(area, Paint::solid(white ? Color::White : Color::Black));
    }

    void rule(int y) { fill(box(24, y, 480, retro ? 5 : 2)); }

    void text(Rect area, const char* value, Font font, Align align = Align::Left,
              bool white = false, uint8_t lines = 1) {
        TextStyle style;
        style.font = font;
        style.align = align;
        style.color = white ? Color::White : Color::Black;
        style.maxLines = lines;
        const auto clip = target.clipRect();
        target.setClipRect(area);
        target.text(area, value, style);
        target.setClipRect(clip);
    }

    void icon(Icon shape, int cx, int cy, int size, bool white = false) {
        const int step = retro ? size / 20 + 1 : 1;
        for (int y = 0; y < size; y += step) {
            for (int x = 0; x < size; x += step) {
                if (ink(shape, (2*x+step)*50/size-50, (2*y+step)*50/size-50)) {
                    fill(box(cx-size/2+x, cy-size/2+y, step, step), white);
                }
            }
        }
    }

    void header(const char* title, bool asleep);
    void today();
    void dashboard(const Cache& data);
    void list(const View& view, const Cache* data);
    void music(int suggestions);
    void playing(const Album& album, bool paused);
};

void ScreenPainter::header(const char* title, bool asleep) {
    if (retro) fill(box(16, 20, 496, 64));
    text(box(26, 20, 362, 64), title, retro ? Body : Title, Align::Left, retro);
    if (asleep) icon(Icon::Moon, 405, 52, 32, retro);
    fill(box(434, 34, 64, 36), retro);
    fill(box(498, 44, 6, 16), retro);
    fill(box(438, 38, 56, 28), !retro);
    for (int i = 0; i < 4; ++i) fill(box(441 + 13*i, 41, 10, 22), retro);
}

Icon weatherIcon(const std::string& condition) {
    if (condition == "clear") return Icon::Sun;
    if (condition == "rain" || condition == "storm") return Icon::Rain;
    return Icon::Cloud;
}

void ScreenPainter::dashboard(const Cache& data) {
    const auto& d = data.today;
    text(box(20, 83, 488, 184), data.time.c_str(), Clock, Align::Center);
    rule(270);
    const auto* event = data.upcoming();
    if (event) {
        text(box(26, 282, 120, 52), event->active(data.instant) ? "NOW" : "NEXT", Body);
        auto range = event->start.time() + " - " + event->end.time();
        text(box(158, 282, 346, 52), range.c_str(), Body, Align::Right);
        if (retro) fill(box(24, 340, 480, 66));
        text(box(32, 340, 468, 66), event->title.c_str(), Title, Align::Left, retro);
    } else {
        const bool unknown = d.calendar.status == Status::Unavailable || !d.next.title.empty();
        text(box(26, 326, 476, 66), unknown ? "Calendar unavailable" : "All done for today", Body);
    }
    if (d.calendar.status == Status::Stale)
        text(box(26, 410, 476, 48), "Calendar - stale", Small);
    rule(473);
    if (d.weather.status == Status::Unavailable) {
        text(box(26, 530, 476, 66), "Weather unavailable", Body);
        return;
    }
    icon(weatherIcon(d.sky.condition), 114, 582, 156);
    auto name = d.sky.condition == "partly_cloudy" ? std::string("partly cloudy") : d.sky.condition;
    text(box(214, 490, 290, 64), name.c_str(), Body);
    auto range = std::to_string(d.low) + "° / " + std::to_string(d.high) + "°";
    text(box(214, 555, 290, 64), range.c_str(), Body);
    if (d.weather.status == Status::Stale)
        text(box(214, 620, 290, 48), "Weather - stale", Small);
    rule(687);
    icon(Icon::Drop, 48, 737, 52);
    text(box(92, 705, 150, 64), (std::to_string(d.sky.rain)+"%").c_str(), Body);
    icon(Icon::Sunset, 320, 747, 80);
    text(box(368, 705, 136, 64), d.sunset.time().c_str(), Body, Align::Right);
}

void ScreenPainter::today() {
    text(box(20, 83, 488, 184), forecast[0].time, Clock, Align::Center);
    rule(270);
    text(box(26, 282, 120, 52), "NOW", Body);
    text(box(172, 282, 332, 52), "09:00 - 10:00", Body, Align::Right);
    if (retro) fill(box(24, 340, 480, 66));
    text(box(retro ? 32 : 24, 340, 468, 66), events[active].title, Title, Align::Left, retro);
    text(box(26, 410, 476, 48), "São João", Body);
    rule(473);
    icon(forecast[0].icon, 114, 582, 156);
    text(box(236, 486, 268, 70), forecast[0].temperature, Title);
    text(box(236, 554, 268, 55), "Lisbon", Body);
    text(box(236, 611, 268, 55), "12° / 19°", Body);
    rule(687);
    icon(Icon::Drop, 48, 737, 52);
    text(box(92, 705, 150, 64), "60%", Body);
    icon(Icon::Sunset, 320, 747, 80);
    text(box(368, 705, 136, 64), "18:12", Body, Align::Right);
}

void ScreenPainter::list(const View& view, const Cache* data) {
    const bool weather = view.screen == Screen::Weather;
    const Page* page = data ? (weather ? &data->hourly : &data->agenda) : nullptr;
    const int count = page ? page->count() : (weather ? weatherCount : agendaCount);
    if (page) {
        const char* status = page->status == Status::Unavailable ? "Unavailable" :
                             page->status == Status::Stale ? "Stale" :
                             weather ? "Hourly" : page->date.c_str();
        text(box(26, 102, 282, 48), status, Small);
        if (!count && page->status != Status::Unavailable)
            text(box(26, 200, 476, 64), weather ? "No forecast" : "No events today", Body);
        if (count) {
            auto position = std::to_string(view.offset+1) + " / " + std::to_string(count);
            text(box(320, 102, 184, 48), position.c_str(), Small, Align::Right);
        }
    } else {
        text(box(26, 102, 260, 48), weather ? "Lisbon" : "Thu 24 Dec", Small);
        for (int i = 0; i < count; ++i)
            fill(box(504-18*(count-i), 126, 12, i >= view.offset && i < view.offset+rows ? 10 : 2));
    }
    for (int i = 0; i < rows && view.offset+i < count; ++i) {
        const int index = view.offset + i;
        const int y = 166 + 120*i;
        rule(y);
        if (weather) {
            std::string time, temp, rain;
            Hour hour;
            if (page) {
                const auto& item = page->hours[index];
                time = item.time.time();
                temp = std::to_string(item.temp)+"°";
                rain = std::to_string(item.rain)+"%";
                hour = {time.c_str(), weatherIcon(item.condition), temp.c_str(), rain.c_str()};
            } else hour = forecast[index];
            text(box(26, y+6, 126, 114), hour.time, Body);
            icon(hour.icon, 210, y+62, 68);
            text(box(268, y+6, 100, 114), hour.temperature, Body, Align::Right);
            text(box(392, y+6, 112, 114), hour.rain, Small, Align::Right);
        } else {
            Event event;
            std::string time;
            bool now = false;
            if (!page) {
                event = events[index];
                now = index == active;
            } else if (size_t(index) < page->allDay.size()) {
                event = {"All day", page->allDay[index].c_str()};
            } else {
                const auto& item = page->events[index-page->allDay.size()];
                time = item.start.time();
                event = {time.c_str(), item.title.c_str()};
                now = item.active(data->instant);
            }
            if (now && retro) fill(box(24, y, 480, 120));
            if (now && !retro) fill(box(24, y+16, 7, 88));
            text(box(42, y+5, 120, now ? 68 : 114), event.time, Small, Align::Left, now && retro);
            if (now) text(box(42, y+61, 110, 42), "NOW", Small, Align::Left, retro);
            text(box(184, y+6, 310, 112), event.title, Body, Align::Left, now && retro, 2);
        }
    }
    rule(766);
}

void ScreenPainter::music(int suggestions) {
    for (int i = 0; i < 3; ++i) {
        const auto& album = albums[3*suggestions + i];
        const char number[] = {char('1' + i), 0};
        const int y = 110 + 194*i;
        rule(y);
        if (retro) fill(box(24, y+60, 64, 74));
        text(box(24, y+60, 64, 74), number, Title, Align::Center, retro);
        text(box(110, y+34, 394, 72), album.title, Title);
        text(box(110, y+107, 394, 54), album.artist, Body);
        text(box(132*i, 700, 132, 82), number, Body, Align::Center);
    }
    icon(Icon::Shuffle, 462, 741, 57);
    rule(692);
}

void ScreenPainter::playing(const Album& album, bool paused) {
    // The record is placeholder artwork. Draw directly into the packed frame.
    auto disc = [&](int radius, bool white, bool quadrants = false) {
        int x = 0;
        for (int y = radius; y >= 0; --y) {
            while ((x+1)*(x+1) + y*y <= radius*radius) ++x;
            const int start = quadrants ? 0 : -x;
            fill(box(264+start, 270+y, x-start+1, 1), white);
            fill(box(264-x, 270-y, x-start+1, 1), white);
        }
    };
    disc(158, false);
    for (int radius = 146; radius >= 86; radius -= 15) {
        disc(radius, true, true);
        disc(radius-3, false, true);
    }
    disc(50, true);
    disc(7, false);
    const auto align = retro ? Align::Center : Align::Left;
    if (retro) fill(box(24, 455, 480, 74));
    text(box(30, 455, 468, 74), album.track, Title, align, retro);
    text(box(30, 538, 468, 62), album.artist, Body, align);
    text(box(30, 609, 468, 50), album.title, Small, align);
    rule(692);
    if (paused) {
        for (int i = 0; i < 34; ++i) fill(box(48+i, 719+i/2, 1, 38-i));
    } else {
        fill(box(49, 719, 12, 38));
        fill(box(71, 719, 12, 38));
    }
    text(box(396, 700, 120, 82), "Albums", Small, Align::Center);
}

void ScreenPainter::paint(const View& view, const Cache* data) {
    constexpr const char* titles[] = {"Thu 24 Dec", "Weather", "Agenda", "Music", "Now playing"};
    if (data && view.screen == Screen::Today) {
        header(data->date.empty() ? "Today" : data->date.c_str(), view.asleep);
        dashboard(*data);
        return;
    }
    header(titles[static_cast<int>(view.screen)], view.asleep);
    switch (view.screen) {
    case Screen::Today: today(); break;
    case Screen::Weather:
    case Screen::Agenda: list(view, data); break;
    case Screen::Music: music(view.suggestions); break;
    case Screen::NowPlaying: playing(albums[view.album], view.paused); break;
    }
}
}

void drawView(uint8_t* frame, const View& view, Theme theme, const Cache* data) {
    std::memset(frame, 0xff, frameBytes);
    ScreenPainter(frame, theme).paint(view, data);
}
}
