#include "application.h"
#include "fixtures.h"

namespace mono {
Application::Application(Sync* sync) : sync(sync), data(sync ? sync->data : fixtures()) {
    nav.setRows(data.hourly.count(), data.agenda.count());
    nav.redraw();
}

uint64_t Application::untilMorning(uint64_t now) const {
    if (sync && !sync->data.date.empty()) return sync->data.untilMorning(now);
    // Standalone time starts at 09:00, three hours after the morning reset.
    constexpr uint64_t hour = 3600000, day = 24 * hour;
    return day - (now + 3*hour) % day;
}

void Application::update(uint64_t now, std::optional<Button> button, bool manualRefresh) {
    nav.tick(now, untilMorning(previous) <= now - previous);
    previous = now;
    if (button) nav.press(*button, now, transfer.shown());
    if (sync && !nav.poweredOff()) {
        const auto& visible = transfer.shown();
        sync->poll(nav, now, manualRefresh && !visible.asleep && visible.screen == nav.view().screen);
    }
}

bool Application::beginFrame(uint8_t* frame, Theme theme) {
    if (nav.poweredOff() || !transfer.begin(nav.view())) return false;
    drawView(frame, nav.view(), theme, data);
    return true;
}
}
