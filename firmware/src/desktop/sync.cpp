#include "sync.h"

namespace mono {
void Sync::poll(Navigation& nav, uint64_t now, bool refresh) {
    if (nav.view().asleep) {
        if (pending) client.cancel();
        pending = false;
        asleep = true;
        return;
    }
    bool changed = data.tick(now);
    if (refresh || asleep) due = 0;
    asleep = false;
    Response result;
    if (!pending && now >= due) pending = client.start(Source::Dashboard);
    if (pending ? client.poll(result) : now >= due) {
        pending = false;
        bool ok = data.update(result.status == 200 ? result.body : "", now);
        due = now + (ok && data.today.calendar.status == Status::Fresh &&
                     data.today.weather.status == Status::Fresh ? 60000 : 10000);
        changed = true;
    }
    if (changed && nav.view().screen == Screen::Today) nav.redraw();
}
}
