#include "cache.h"

#include <algorithm>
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

bool Cache::clockChanged(uint64_t ms) const {
    return !today.now.local.empty() && instant != today.now.instant + static_cast<int64_t>((ms - synced) / 1000);
}

void Cache::expireHours() {
    auto& hours = hourly.hours;
    auto first = std::find_if(hours.begin(), hours.end(), [&](const Forecast& hour) {
        return hour.time.instant + 3600 > instant;
    });
    if (first == hours.begin()) return;
    if (first == hours.end()) hourly = {};
    else hours.erase(hours.begin(), first);
}

void Cache::tick(uint64_t ms) {
    if (today.now.local.empty()) return;
    auto previous = instant;
    instant = today.now.instant + static_cast<int64_t>((ms - synced) / 1000);
    expireHours();
    if (!time.empty() && previous/60 == instant/60 && ms != synced) return;
    std::time_t local = localSeconds(ms);
    std::tm civil{};
    gmtime_r(&local, &civil);
    char stamp[24];
    std::strftime(stamp, sizeof(stamp), "%Y-%m-%dT%H:%M", &civil);
    date.assign(stamp, 10);
    time.assign(stamp+11, 5);
    if (agenda.date != date) agenda = {};
    if (date != today.now.local.substr(0, 10)) {
        today.calendar = {};
        today.weather = {};
        today.current = {};
        today.next = {};
    }
}

bool Cache::useAgenda() const {
    return today.calendar.status != Status::Fresh && agenda.status != Status::Unavailable &&
           agenda.cursor.empty() && agenda.date == date && agenda.updated.instant >= today.calendar.updated.instant;
}

Status Cache::calendarStatus() const {
    if (useAgenda()) return agenda.status;
    // A dashboard only knows one future event. Its end tells us nothing about later events.
    if (!upcoming() && !today.next.title.empty()) return Status::Unavailable;
    return today.calendar.status;
}

const Appointment* Cache::upcoming() const {
    if (useAgenda()) {
        for (const auto& event : agenda.events)
            if (event.end.instant > instant) return &event;
        return nullptr;
    }
    if (today.current.active(instant)) return &today.current;
    if (today.next.end.instant > instant && !today.next.title.empty()) return &today.next;
    return nullptr;
}
}
