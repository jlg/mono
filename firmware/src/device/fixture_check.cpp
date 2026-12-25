#include "application.h"

// The size check keeps this entry point through --require-defined.
// Neither setup() nor loop() invokes it.
extern "C" bool mono_fixture_check(uint8_t* frame, mono::Theme theme, uint64_t now, mono::Button button) {
    static mono::Application app;
    app.update(now, button);
    return app.beginFrame(frame, theme) && app.finishFrame();
}
