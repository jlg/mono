#pragma once

#include "api.h"

namespace mono {
// Stage complete snapshots separately from the visible cache.
class Snapshot {
public:
    bool append(Source source, const std::string& body);
    const std::string& cursor() const { return staged.cursor; }
    Status status() const { return staged.status; }
    Page take() { return std::move(staged); }

private:
    Page staged;
    std::vector<std::string> seen;
};
}
