#include "sync.h"

namespace mono {
void Sync::finish(Navigation& nav, uint64_t now, const Response& response) {
    pending = false;
    if (source == Source::Dashboard) {
        auto calendar = data.today.calendar.status, weather = data.today.weather.status;
        bool ok = data.update(response.status == 200 ? response.body : "", now);
        bool fresh = data.today.calendar.status == Status::Fresh && data.today.weather.status == Status::Fresh;
        dashboardDue = now + (fresh ? 60000 : 10000);
        if (nav.view().screen == Screen::Today &&
            (ok || calendar != data.today.calendar.status || weather != data.today.weather.status))
            nav.redraw();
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
    auto previous = cached.status;
    if (complete) cached = snapshot.take();
    else cached.fail();
    snapshot = {};
    due = now + (cached.status == Status::Fresh ? 60000 : 10000);
    if (nav.view().screen == (agenda ? Screen::Agenda : Screen::Weather) &&
        (complete || cached.status != previous)) nav.redraw();
}

void Sync::poll(Navigation& nav, uint64_t now, bool refresh) {
    auto screen = nav.view().screen;
    if (nav.view().asleep) {
        if (pending) client.cancel();
        snapshot = {};
        pending = false;
        asleep = true;
        return;
    }
    if (data.tick(now) && (screen == Screen::Today || screen == Screen::Agenda)) nav.redraw();
    if (refresh || asleep) dashboardDue = agendaDue = hourlyDue = 0;
    asleep = false;
    Response result;
    if (pending) {
        if (client.poll(result)) finish(nav, now, result);
    } else {
        if (now >= dashboardDue) source = Source::Dashboard;
        else if (screen == Screen::Agenda && now >= agendaDue) source = Source::Agenda;
        else if (screen == Screen::Weather && now >= hourlyDue) source = Source::Hourly;
        else return;
        restarted = false;
        pending = client.start(source);
        if (!pending) finish(nav, now, result);
    }
    nav.setRows(data.hourly.count(), data.agenda.count());
}
}
