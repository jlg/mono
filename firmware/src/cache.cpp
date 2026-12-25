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

int64_t Cache::localSeconds() const {
    const auto& change = today.transition;
    return instant + (!change.local.empty() && instant >= change.instant ?
                      change.offset : today.now.offset);
}

bool Cache::tick(uint64_t ms) {
    if (today.now.local.empty()) return false;
    auto previous = instant;
    instant = today.now.instant + static_cast<int64_t>((ms - synced) / 1000);
    if (!time.empty() && previous/60 == instant/60 && ms != synced) return false;
    std::time_t local = localSeconds();
    std::tm civil{};
    gmtime_r(&local, &civil);
    char stamp[24];
    std::strftime(stamp, sizeof(stamp), "%Y-%m-%dT%H:%M", &civil);
    date.assign(stamp, 10);
    time.assign(stamp+11, 5);
    if (date != today.now.local.substr(0, 10)) {
        today.calendar = {};
        today.weather = {};
        today.current = {};
        today.next = {};
    }
    return true;
}

const Appointment* Cache::upcoming() const {
    if (today.current.active(instant)) return &today.current;
    if (today.next.end.instant > instant && !today.next.title.empty()) return &today.next;
    return nullptr;
}
}
