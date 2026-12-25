#pragma once

#include "api.h"

namespace mono {
struct Cache {
    Dashboard today;
    Page agenda, hourly;
    int64_t instant = 0;
    std::string date, time;

    bool update(const std::string& body, uint64_t ms);
    bool tick(uint64_t ms);
    const Appointment* upcoming() const;
    int64_t localSeconds(uint64_t ms) const;
    uint64_t untilMorning(uint64_t ms) const;

private:
    uint64_t synced = 0;
};
}
