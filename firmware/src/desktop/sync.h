#pragma once

#include "cache.h"
#include "client.h"
#include "navigation.h"

namespace mono {
class Sync {
public:
    explicit Sync(Client& client) : client(client) {}
    Cache data;
    void poll(Navigation& nav, uint64_t now, bool refresh = false);
    bool busy() const { return pending; }

private:
    Client& client;
    bool pending = false;
    bool asleep = false;
    uint64_t due = 0;
};
}
