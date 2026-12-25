#include "sync.h"

#include <array>
#include <tuple>

namespace mono {
namespace {
// Compare only fields that affect the current screen. Ignore sync timestamps and hidden rows.
auto dashboardFields(const Cache& data) {
    const auto& d = data.today;
    const auto* event = data.upcoming();
    return std::make_tuple(data.date, data.time, data.calendarStatus(),
        event && event->active(data.instant), event ? event->title : "",
        event ? event->start.time() : "", event ? event->end.time() : "",
        d.weather.status, d.sky.condition, d.sky.rain, d.low, d.high, d.sunset.time());
}

auto detailFields(const Cache& data, const View& view) {
    bool weather = view.screen == Screen::Weather;
    const auto& page = weather ? data.hourly : data.agenda;
    using Row = std::tuple<std::string, std::string, bool, int, int>;
    std::array<Row, rows> visible{};
    for (int i = 0; i < rows && view.offset+i < page.count(); ++i) {
        size_t index = view.offset+i;
        if (weather) {
            const auto& h = page.hours[index];
            visible[i] = {h.time.time(), h.condition, false, h.temp, h.rain};
        } else if (index < page.allDay.size()) {
            visible[i] = {"All day", page.allDay[index], false, 0, 0};
        } else {
            const auto& e = page.events[index-page.allDay.size()];
            visible[i] = {e.start.time(), e.title, e.active(data.instant), 0, 0};
        }
    }
    return std::make_tuple(page.status, page.date, pageCount(page.count()), view.offset, std::move(visible));
}
}

void Sync::finish(uint64_t now, const Response& response) {
    pending = false;
    if (source == Source::Dashboard) {
        data.update(response.status == 200 ? response.body : "", now);
        if (data.today.calendar.status != Status::Fresh && data.agenda.status == Status::Fresh) {
            data.agenda.fail();
            agendaDue = 0;
        }
        if (data.today.weather.status != Status::Fresh && data.hourly.status == Status::Fresh) {
            data.hourly.fail();
            hourlyDue = 0;
        }
        bool fresh = data.today.calendar.status == Status::Fresh && data.today.weather.status == Status::Fresh;
        dashboardDue = now + (fresh ? 60000 : 10000);
        return;
    }

    bool agenda = source == Source::Agenda;
    auto& cached = agenda ? data.agenda : data.hourly;
    auto& due = agenda ? agendaDue : hourlyDue;
    bool complete = false;
    if (response.status == 410 && !snapshot.cursor().empty() && !restarted) {
        snapshot = {};
        restarted = true;
        pending = client.start(source);
    } else if (response.status == 200 && snapshot.append(source, response.body)) {
        if (!snapshot.cursor().empty()) pending = client.start(source, snapshot.cursor());
        else complete = true;
    }
    if (pending) return;
    if (complete) {
        auto next = snapshot.take();
        if (agenda && !data.date.empty() && next.date != data.date) complete = false;
        else {
            cached = std::move(next);
            if (!agenda) data.expireHours();
        }
    }
    if (!complete) cached.fail();
    snapshot = {};
    due = now + (cached.status == Status::Fresh ? 60000 : 10000);
}

void Sync::poll(Navigation& nav, uint64_t now, bool refresh) {
    const auto screen = nav.view().screen;
    if (nav.view().asleep) {
        if (pending) {
            client.cancel();
            snapshot = {};
            pending = false;
        }
        // Navigation requests the sleeping reset frame. Leave other sleeping frames alone.
        if (screen == Screen::Today && data.clockChanged(now)) data.tick(now);
        asleep = true;
        return;
    }
    if (refresh || asleep) dashboardDue = agendaDue = hourlyDue = 0;
    asleep = false;
    Response result;
    bool ready = false;
    if (pending) {
        ready = client.poll(result);
    } else if (now >= dashboardDue || (screen == Screen::Agenda && now >= agendaDue) ||
               (screen == Screen::Weather && now >= hourlyDue)) {
        source = now >= dashboardDue ? Source::Dashboard :
                 screen == Screen::Agenda ? Source::Agenda : Source::Hourly;
        restarted = false;
        pending = client.start(source);
        ready = !pending;
    }
    if (!ready && !data.clockChanged(now)) return;

    auto apply = [&] {
        int count = data.hourly.count();
        data.tick(now);
        int elapsed = count - data.hourly.count();
        if (ready) {
            bool dashboard = source == Source::Dashboard;
            finish(now, result);
            if (dashboard) elapsed = count - data.hourly.count();
        }
        nav.setRows(data.hourly.count(), data.agenda.count(), elapsed);
    };
    if (screen == Screen::Today) {
        auto before = dashboardFields(data);
        apply();
        if (before != dashboardFields(data)) nav.redraw();
    } else if (screen == Screen::Agenda || screen == Screen::Weather) {
        auto before = detailFields(data, nav.view());
        auto revision = nav.view().revision;
        apply();
        if (revision == nav.view().revision && before != detailFields(data, nav.view())) nav.redraw();
    } else {
        apply();
    }
}
}
