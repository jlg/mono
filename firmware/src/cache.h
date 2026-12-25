#pragma once

#include "api.h"

namespace mono {
struct Cache {
    Dashboard today;
    Page agenda, hourly;
    int64_t instant = 0;
    std::string date, time;

    bool update(const std::string& body, uint64_t ms);
    void tick(uint64_t ms);
    bool clockChanged(uint64_t ms) const;
    void expireHours();
    Status calendarStatus() const;
    const Appointment* upcoming() const;
    int64_t localSeconds(uint64_t ms) const;
    uint64_t untilMorning(uint64_t ms) const;

private:
    bool useAgenda() const;
    uint64_t synced = 0;
};
}
