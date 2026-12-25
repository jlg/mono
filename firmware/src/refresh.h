#pragma once

#include "navigation.h"

namespace mono {
// Draw once on begin(). Keep the packed frame untouched until finish() succeeds.
class Refresh {
public:
    bool begin(const View& requested) {
        if (busy || visible.revision == requested.revision) return false;
        pending = requested;
        busy = true;
        return true;
    }

    bool finish() {
        if (!busy) return false;
        visible = pending;
        busy = false;
        return true;
    }

    const View& shown() const { return visible; }

private:
    View visible;
    View pending;
    bool busy = false;
};
}
