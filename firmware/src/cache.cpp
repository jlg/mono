#include "cache.h"

#include <ctime>

namespace mono {
bool Cache::update(const std::string& body, uint64_t ms) {
    Dashboard next;
    if (!decodeDashboard(body, next)) {
        today.calendar.fail();
        today.weather.fail();
        return false;
    }
    if (next.now.local.substr(0, 10) == date) {
        if (next.calendar.status == Status::Unavailable) {
            next.calendar = today.calendar;
            next.calendar.fail();
            next.current = std::move(today.current);
            next.next = std::move(today.next);
        }
        if (next.weather.status == Status::Unavailable) {
            next.weather = today.weather;
            next.weather.fail();
            next.sky = std::move(today.sky);
            next.low = today.low;
            next.high = today.high;
            next.sunrise = std::move(today.sunrise);
            next.sunset = std::move(today.sunset);
        }
    }
    today = std::move(next);
    synced = ms;
    tick(ms);
    return true;
}

int64_t Cache::localSeconds(uint64_t ms) const {
    int64_t utc = today.now.instant + static_cast<int64_t>((ms - synced) / 1000);
    const auto& change = today.transition;
    return utc + (!change.local.empty() && utc >= change.instant ?
                      change.offset : today.now.offset);
}

uint64_t Cache::untilMorning(uint64_t ms) const {
    const auto now = localSeconds(ms);
    const auto target = ((now - 6*3600) / 86400 + 1)*86400 + 6*3600;
    uint64_t delay = (target - now)*1000 - (ms - synced)%1000;
    // The offset can change between now and the next Lisbon morning.
    return delay + (target - localSeconds(ms + delay))*1000;
}

bool Cache::tick(uint64_t ms) {
    if (today.now.local.empty()) return false;
    auto previous = instant;
    instant = today.now.instant + static_cast<int64_t>((ms - synced) / 1000);
    if (!time.empty() && previous/60 == instant/60 && ms != synced) return false;
    std::time_t local = localSeconds(ms);
    std::tm civil{};
    gmtime_r(&local, &civil);
    char stamp[24];
    std::strftime(stamp, sizeof(stamp), "%Y-%m-%dT%H:%M", &civil);
    date.assign(stamp, 10);
    time.assign(stamp+11, 5);
    if (agenda.date != date) agenda = {};
    if (!hourly.hours.empty() && hourly.hours.back().time.instant + 3600 <= instant) hourly = {};
    if (date != today.now.local.substr(0, 10)) {
        today.calendar = {};
        today.weather = {};
        today.current = {};
        today.next = {};
    }
    return true;
}

const Appointment* Cache::upcoming() const {
    if (today.calendar.status == Status::Stale && agenda.date == date &&
        agenda.updated.instant >= today.calendar.updated.instant) {
        for (const auto& event : agenda.events)
            if (event.end.instant > instant) return &event;
    }
    if (today.current.active(instant)) return &today.current;
    if (today.next.end.instant > instant && !today.next.title.empty()) return &today.next;
    return nullptr;
}
}
