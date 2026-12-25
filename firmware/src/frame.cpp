#include "frame.h"

#include <FreeInkUIDisplayTarget.h>
#include <cstring>

namespace mono {
void drawStartup(uint8_t* frame) {
    using namespace freeink::ui;
    std::memset(frame, 0xff, frameBytes);
    DisplayTarget target(frame, height, width, stride, Orientation::Portrait);

    constexpr char logo[][21] = {
        "####. .##. ###. .##.",
        "#.#.# #..# #..# #..#",
        "#.#.# #..# #..# #..#",
        "#.#.# #..# #..# #..#",
        "#.#.# .##. #..# .##.",
    };
    constexpr int16_t scale = 20;
    int16_t y = (height - 5 * scale) / 2;
    for (const auto& row : logo) {
        int16_t x = (width - 20 * scale) / 2;
        for (char cell : row) {
            if (cell == '#') {
                target.fill({x, y, scale, scale}, Paint::solid(Color::Black));
            }
            x += scale;
        }
        y += scale;
    }
}
}
