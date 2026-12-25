#pragma once

#include "cache.h"
#include "transport.h"
#include "navigation.h"
#include "snapshot.h"

namespace mono {
class Sync {
public:
    explicit Sync(Transport& client) : client(client) {}
    Cache data;
    void poll(Navigation& nav, uint64_t now, bool refresh = false);
    bool busy() const { return pending; }

private:
    Transport& client;
    bool pending = false, asleep = false, restarted = false;
    Source source = Source::Dashboard;
    Snapshot snapshot;
    uint64_t dashboardDue = 0, agendaDue = 0, hourlyDue = 0;

    void finish(uint64_t now, const Response& response);
};
}
