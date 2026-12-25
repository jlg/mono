#include "frame.h"

#include <Arduino.h>
#include <BoardConfig.h>
#include <FreeInkDisplay.h>
#include <InputManager.h>
#include <XteinkDetect.h>

static constexpr auto pins = BoardConfig::XTEINK_X4_CLASSIC.display;
static freeink::FreeInkDisplay panel(pins.sclk, pins.mosi, pins.cs, pins.dc, pins.rst, pins.busy);
static InputManager keys;

void setup() {
    BoardConfig::holdPowerRails();
    Serial.begin(115200);
    keys.begin();
    // The SDK selects the controller from the panel probe and stock calibration.
    freeink::applyXteinkDisplayController();
    panel.begin();
    auto* frame = panel.getFrameBuffer();
    if (!frame || !panel.getControllerName() || panel.getDisplayWidth() != mono::height ||
        panel.getDisplayHeight() != mono::width || panel.getDisplayWidthBytes() != mono::stride ||
        panel.getBufferSize() != mono::frameBytes) {
        Serial.println("Display initialization failed or unexpected framebuffer geometry");
        return;
    }
    Serial.printf("Display controller: %s\n", panel.getControllerName());
    mono::drawStartup(frame);
    panel.displayBuffer();
}

void loop() {
    keys.update();
    delay(25);
}
