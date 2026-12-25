#include "sync.h"

#include <algorithm>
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
    // The refresh indicator covers the status until the manual check finishes.
    return std::make_tuple(view.refreshing ? Status::Stale : page.status, page.date,
                           pageCount(page.count()), view.offset, std::move(visible));
}
}

void Sync::finish(uint64_t now, const Response& response) {
    pending = false;
    if (source == Source::Dashboard) {
        data.update(response.status == 200 ? response.body : "", now);
        if (data.today.calendar.status != Status::Fresh && data.agenda.status == Status::Fresh) {
            data.agenda.fail();
            agenda.due = 0;
        }
        if (data.today.weather.status != Status::Fresh && data.hourly.status == Status::Fresh) {
            data.hourly.fail();
            hourly.due = 0;
        }
        bool fresh = data.today.calendar.status == Status::Fresh && data.today.weather.status == Status::Fresh;
        dashboardDue = now + (fresh ? 60000 : 10000);
        return;
    }

    const bool calendar = source == Source::Agenda;
    auto& cached = calendar ? data.agenda : data.hourly;
    auto& detail = calendar ? agenda : hourly;
    if (detail.requesting) {
        detail.requesting = false;
        cached.fail();
        if (response.status == 202 && response.body.empty()) {
            (calendar ? data.today.calendar : data.today.weather).fail();
            detail.deadline = now + 20000;
            detail.due = now + 1000;
            detail.delay = 2000;
        } else {
            detail.due = now + 10000;
        }
        return;
    }
    bool complete = false;
    if (response.status == 410 && !snapshot.cursor().empty() && !restarted) {
        snapshot = {};
        restarted = true;
        pending = client.start(source);
    } else if (response.status == 200 && snapshot.append(source, response.body)) {
        // An accepted refresh can still be running. Do not fetch continuations of stale pages.
        if (detail.active() && snapshot.status() != Status::Fresh) {
            snapshot = {};
            detail.due = now + detail.delay;
            detail.delay = std::min<uint64_t>(4000, 2*detail.delay);
            return;
        }
        if (!snapshot.cursor().empty()) pending = client.start(source, snapshot.cursor());
        else complete = snapshot.status() != Status::Unavailable;
    }
    if (pending) return;
    if (complete) {
        auto next = snapshot.take();
        if (calendar && !data.date.empty() && next.date != data.date) complete = false;
        else {
            cached = std::move(next);
            if (!calendar) data.expireHours();
        }
    }
    if (!complete) cached.fail();
    snapshot = {};
    if (detail.active() && complete) dashboardDue = 0;
    detail.deadline = 0;
    detail.due = now + (cached.status == Status::Fresh ? 60000 : 10000);
}

void Sync::cancel() {
    client.cancel();
    pending = false;
    snapshot = {};
}

void Sync::schedule(Navigation& nav, uint64_t now, bool refresh) {
    const auto screen = nav.view().screen;
    for (auto target : {Source::Agenda, Source::Hourly}) {
        const bool calendar = target == Source::Agenda;
        auto& detail = calendar ? agenda : hourly;
        if (detail.deadline && now >= detail.deadline) {
            if (pending && source == target) cancel();
            detail.deadline = 0;
            detail.due = now + 10000;
        }
        if (!refresh || screen != (calendar ? Screen::Agenda : Screen::Weather) ||
            detail.active() || now < detail.debounce) continue;

        // Discard any older read that could report this provider as fresh.
        if (pending && (source == target || source == Source::Dashboard)) cancel();
        detail.requesting = true;
        detail.debounce = now + 2000;
        nav.noteInput(now);
    }
}

std::optional<Source> Sync::nextSource(Screen screen, uint64_t now) const {
    if (agenda.requesting) return Source::Agenda;
    if (hourly.requesting) return Source::Hourly;
    if (now >= dashboardDue) return Source::Dashboard;
    if (now >= agenda.due && (screen == Screen::Agenda || agenda.active())) return Source::Agenda;
    if (now >= hourly.due && (screen == Screen::Weather || hourly.active())) return Source::Hourly;
    return {};
}

void Sync::poll(Navigation& nav, uint64_t now, bool refresh) {
    const auto screen = nav.view().screen;
    if (nav.view().asleep) {
        if (pending) cancel();
        agenda = hourly = {};
        nav.setRefreshing(false);
        // Navigation requests the sleeping reset frame. Leave other sleeping frames alone.
        if (screen == Screen::Today && data.clockChanged(now)) data.tick(now);
        asleep = true;
        return;
    }
    if (asleep) dashboardDue = 0;
    asleep = false;
    schedule(nav, now, refresh);
    auto feedback = [&] {
        nav.setRefreshing((screen == Screen::Agenda && agenda.active()) ||
                          (screen == Screen::Weather && hourly.active()));
    };
    feedback();
    Response result;
    bool ready = false;
    if (pending) {
        ready = client.poll(result);
    } else if (auto target = nextSource(screen, now)) {
        source = *target;
        const bool post = agenda.requesting || hourly.requesting;
        restarted = false;
        pending = post ? client.requestRefresh(source) : client.start(source);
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
            feedback();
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
