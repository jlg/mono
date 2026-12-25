#pragma once

#include "cache.h"
#include "transport.h"
#include "navigation.h"
#include "snapshot.h"
#include <optional>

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
    uint64_t dashboardDue = 0;
    struct Detail {
        uint64_t due = 0, deadline = 0, debounce = 0;
        bool requesting = false;
        uint64_t delay = 0;

        bool active() const { return requesting || deadline != 0; }
    };
    Detail agenda, hourly;

    void cancel();
    std::optional<Source> nextSource(Screen screen, uint64_t now) const;
    void schedule(Navigation& nav, uint64_t now, bool refresh);

    void finish(uint64_t now, const Response& response);
};
}
