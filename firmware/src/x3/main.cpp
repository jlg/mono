#include "frame.h"

#include <Arduino.h>
#include <FreeInkDisplay.h>
#include <InputManager.h>

// Legacy constructor pins match the FreeInk XTEINK_X3 board profile.
static freeink::FreeInkDisplay panel(8, 10, 21, 4, 5, 6);
static InputManager keys;

void setup() {
    panel.setDisplayX3();
    keys.begin();
    panel.begin();
    auto* frame = panel.getFrameBuffer();
    if (frame && panel.getDisplayWidth() == mono::height && panel.getDisplayHeight() == mono::width) {
        mono::drawStartup(frame);
        panel.displayBuffer();
    }
}

void loop() {
    keys.update();
    delay(25);
}
