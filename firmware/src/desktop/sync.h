#pragma once

#include "cache.h"
#include "client.h"
#include "navigation.h"
#include "snapshot.h"

namespace mono {
class Sync {
public:
    explicit Sync(Client& client) : client(client) {}
    Cache data;
    void poll(Navigation& nav, uint64_t now, bool refresh = false);
    bool busy() const { return pending; }

private:
    Client& client;
    bool pending = false, asleep = false, restarted = false;
    Source source = Source::Dashboard;
    Snapshot snapshot;
    uint64_t dashboardDue = 0, agendaDue = 0, hourlyDue = 0;

    void finish(Navigation& nav, uint64_t now, const Response& response);
};
}
