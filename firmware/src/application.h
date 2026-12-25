#pragma once

#include "frame.h"
#include "refresh.h"
#include "sync.h"
#include <optional>

namespace mono {
class Application {
public:
    explicit Application(Sync* sync = nullptr) : sync(sync) { nav.redraw(); }

    // Use elapsed milliseconds from one monotonic clock, including time asleep.
    void update(uint64_t now, std::optional<Button> button = {}, bool manualRefresh = false);
    uint64_t untilMorning(uint64_t now) const;
    const View& view() const { return nav.view(); }
    bool poweredOff() const { return nav.poweredOff(); }

    // After a successful draw the adapter owns the frame until it reports completion.
    bool beginFrame(uint8_t* frame, Theme theme);
    bool finishFrame() { return transfer.finish(); }

private:
    Navigation nav;
    Refresh transfer;
    Sync* sync;
    uint64_t previous = 0;
};
}
