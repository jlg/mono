#include "cache.h"
#include "frame.h"
#include "navigation.h"
#include "fonts/themes.h"

#include <FreeInkUIDisplayTarget.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>

namespace mono {
namespace {
using namespace freeink::ui;

constexpr int right = width - 24;
constexpr int content = right - 24;
constexpr int action = width / 4;

enum class Icon { Sun, Cloud, Rain, Drop, Sunset, Moon, Shuffle, Refresh, Stale };
struct Album { const char* title; const char* artist; const char* track; };
constexpr Album albums[] = {
    {"Low Tide", "Clara Vale", "Harbour Lights"}, {"Night Bus", "North Loop", "Last Stop"},
    {"Garden Radio", "Mira", "Sunflowers"}, {"Air Mail", "Silver Pine", "Paper Wings"},
    {"Água e Luz", "Inês Silva", "Coração"},
    {"Daybreak", "Nuno Luz", "The First Train Across the River at Dawn"},
};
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
    case Icon::Refresh:
        // Clockwise arrow with an open right edge.
        if (x <= 42 && y <= -5 && x+y >= 3) return true;
        return r >= 28*28 && r <= 40*40 && (x <= 0 || y <= -22 || y >= 12);
    case Icon::Stale: {
        // Mirror the sampled pixel centres so the two Xs match on the Retro grid.
        const int u = x < 0 ? -x-1 : x;
        const int dx = std::abs(u-15), dy = std::abs(y+10);
        if (dx+dy <= 18 && std::abs(dx-dy) <= 5) return true;
        if (y >= 7 && y <= 16 && u <= 23) return true;
        // Leave a white gap where the tongue hangs over the chin.
        if (y > 16) {
            const int v = std::max(0, y-33);
            const int tongue = (x-6)*(x-6) + v*v;
            if (tongue <= 19*19) return tongue <= 13*13 && tongue >= 6*6;
        }
        const int head = u*u + (y+3)*(y+3);
        return head >= 36*36 && head <= 44*44;
    }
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

    void paint(const View& view, const Cache& data);

private:
    DisplayTarget target;
    const bool retro;

    void fill(Rect area, bool white = false) {
        target.fill(area, Paint::solid(white ? Color::White : Color::Black));
    }

    void rule(int y) { fill(box(24, y, content, retro ? 5 : 2)); }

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

    Font titleFont(const char* value, int available) const {
        return target.measureText(Title, value, {}).width <= available ? Title : Body;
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

    void stale(int x, int cy) {
        icon(Icon::Stale, x+24, cy, 48);
        text(box(x+60, cy-24, 164, 48), "Stale", Small);
    }

    void header(const char* title, bool asleep);
    void dashboard(const Cache& data);
    void list(const View& view, const Cache& data);
    void music(int suggestions);
    void playing(const Album& album, bool paused);
};

void ScreenPainter::header(const char* title, bool asleep) {
    if (retro) fill(box(16, 20, width-32, 64));
    text(box(26, 20, right-142, 64), title, retro ? Body : titleFont(title, right-142), Align::Left, retro);
    if (asleep) icon(Icon::Moon, right-99, 52, 32, retro);
    fill(box(right-70, 34, 64, 36), retro);
    fill(box(right-6, 44, 6, 16), retro);
    fill(box(right-66, 38, 56, 28), !retro);
    for (int i = 0; i < 4; ++i) fill(box(right-63 + 13*i, 41, 10, 22), retro);
}

Icon weatherIcon(const std::string& condition) {
    if (condition == "clear") return Icon::Sun;
    if (condition == "rain" || condition == "storm") return Icon::Rain;
    return Icon::Cloud;
}

void ScreenPainter::dashboard(const Cache& data) {
    const auto& d = data.today;
    text(box(0, 83, width, 184), data.time.c_str(), Clock, Align::Center);
    rule(270);
    const auto* event = data.upcoming();
    if (event) {
        text(box(26, 282, 120, 52), event->active(data.instant) ? "NOW" : "NEXT", Body);
        auto range = event->start.time() + " - " + event->end.time();
        text(box(146, 282, right-146, 52), range.c_str(), Body, Align::Right);
        if (retro) fill(box(24, 340, content, 66));
        text(box(32, 340, content-16, 66), event->title.c_str(), Title, Align::Left, retro);
    } else {
        const bool unknown = data.calendarStatus() == Status::Unavailable;
        text(box(26, 326, width-52, 66), unknown ? "Calendar unavailable" : "All done for today", Body);
    }
    if (data.calendarStatus() == Status::Stale) stale(26, 438);
    rule(473);
    if (d.weather.status == Status::Unavailable) {
        text(box(26, 530, width-52, 66), "Weather unavailable", Body);
        return;
    }
    icon(weatherIcon(d.sky.condition), 98, 582, 140);
    auto name = d.sky.condition == "partly_cloudy" ? std::string("partly cloudy") : d.sky.condition;
    text(box(182, 490, right-182, 64), name.c_str(), Body);
    auto range = std::to_string(d.low) + "° / " + std::to_string(d.high) + "°";
    text(box(182, 555, right-182, 64), range.c_str(), Body);
    if (d.weather.status == Status::Stale) stale(182, 649);
    rule(687);
    icon(Icon::Drop, 48, 737, 52);
    text(box(92, 705, 150, 64), (std::to_string(d.sky.rain)+"%").c_str(), Body);
    icon(Icon::Sunset, right-184, 747, 80);
    text(box(right-136, 705, 136, 64), d.sunset.time().c_str(), Body, Align::Right);
}

void ScreenPainter::list(const View& view, const Cache& data) {
    const bool weather = view.screen == Screen::Weather;
    const auto& page = weather ? data.hourly : data.agenda;
    const int count = page.count();
    if (view.refreshing) {
        icon(Icon::Refresh, 50, 126, 48);
        text(box(86, 102, content-250, 48), "Refreshing", Small);
    } else if (page.status == Status::Stale) {
        stale(26, 126);
    } else {
        const char* status = page.status == Status::Unavailable ? "Unavailable" :
                             weather ? "Hourly" : page.date.c_str();
        text(box(26, 102, content-190, 48), status, Small);
    }
    if (!count && page.status != Status::Unavailable)
        text(box(26, 200, width-52, 64), weather ? "No forecast" : "No events today", Body);
    const int pages = pageCount(count);
    if (pages > 1) {
        const int pitch = std::min(18, 192 / pages);
        const int mark = pitch - std::max(1, pitch / 3);
        for (int i = 0; i < pages; ++i) {
            const int h = i <= view.offset / pageStep ? 12 : 3;
            fill(box(right-mark-(pages-1-i)*pitch, 132-h, mark, h));
        }
    }
    for (int i = 0; i < rows && view.offset+i < count; ++i) {
        const int index = view.offset + i;
        const int y = 166 + 120*i;
        rule(y);
        if (weather) {
            const auto& hour = page.hours[index];
            auto temperature = std::to_string(hour.temp) + "°";
            auto rain = std::to_string(hour.rain) + "%";
            text(box(26, y+6, 126, 114), hour.time.time().c_str(), Body);
            icon(weatherIcon(hour.condition), 184, y+62, 68);
            text(box(222, y+6, right-340, 114), temperature.c_str(), Body, Align::Right);
            text(box(right-112, y+6, 112, 114), rain.c_str(), Small, Align::Right);
        } else {
            const auto allDay = page.allDay.size();
            const auto* event = size_t(index) < allDay ? nullptr : &page.events[index-allDay];
            const auto time = event ? event->start.time() : "All day";
            const auto& title = event ? event->title : page.allDay[index];
            const bool now = event && event->active(data.instant);
            if (now && retro) fill(box(24, y, content, 120));
            if (now && !retro) fill(box(24, y+16, 7, 88));
            text(box(42, y+5, 120, now ? 68 : 114), time.c_str(), Small, Align::Left, now && retro);
            if (now) text(box(42, y+61, 110, 42), "NOW", Small, Align::Left, retro);
            text(box(168, y+6, right-178, 112), title.c_str(), Body, Align::Left, now && retro, 2);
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
        text(box(110, y+34, right-110, 72), album.title, titleFont(album.title, right-110));
        text(box(110, y+107, right-110, 54), album.artist, Body);
        text(box(action*i, 700, action, 82), number, Body, Align::Center);
    }
    icon(Icon::Shuffle, width-action/2, 741, 57);
    rule(692);
}

void ScreenPainter::playing(const Album& album, bool paused) {
    // The record is placeholder artwork. Draw directly into the packed frame.
    auto disc = [&](int radius, bool white, bool quadrants = false) {
        int x = 0;
        for (int y = radius; y >= 0; --y) {
            while ((x+1)*(x+1) + y*y <= radius*radius) ++x;
            const int start = quadrants ? 0 : -x;
            fill(box(width/2+start, 270+y, x-start+1, 1), white);
            fill(box(width/2-x, 270-y, x-start+1, 1), white);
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
    if (retro) fill(box(24, 455, content, 74));
    text(box(30, 455, width-60, 74), album.track, Title, align, retro);
    text(box(30, 538, width-60, 62), album.artist, Body, align);
    text(box(30, 609, width-60, 50), album.title, Small, align);
    rule(692);
    if (paused) {
        for (int i = 0; i < 34; ++i) fill(box(action/2-17+i, 719+i/2, 1, 38-i));
    } else {
        fill(box(action/2-17, 719, 12, 38));
        fill(box(action/2+5, 719, 12, 38));
    }
    text(box(3*action, 700, action-12, 82), "Albums", Small, Align::Center);
}

void ScreenPainter::paint(const View& view, const Cache& data) {
    const char* titles[] = {data.date.empty() ? "Today" : data.date.c_str(), "Weather", "Agenda", "Music", "Now playing"};
    header(titles[static_cast<int>(view.screen)], view.asleep);
    switch (view.screen) {
    case Screen::Today: dashboard(data); break;
    case Screen::Weather:
    case Screen::Agenda: list(view, data); break;
    case Screen::Music: music(view.suggestions); break;
    case Screen::NowPlaying: playing(albums[view.album], view.playback == Playback::Paused); break;
    }
}
}

void drawView(uint8_t* frame, const View& view, Theme theme, const Cache& data) {
    std::memset(frame, 0xff, frameBytes);
    ScreenPainter(frame, theme).paint(view, data);
}
}
