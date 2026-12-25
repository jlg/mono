#pragma once

#include <cstdint>

namespace mono {
constexpr int width = 480;
constexpr int height = 800;
// The landscape panel stores portrait columns from right to left.
constexpr int stride = height / 8;
constexpr int frameBytes = width * stride;
static_assert(frameBytes == 48000);

// The caller owns the packed frame and keeps it unchanged during transfer.
void drawStartup(uint8_t* frame);
struct View;
struct Cache;
enum class Theme { Swiss, Retro };
void drawView(uint8_t* frame, const View& view, Theme theme = Theme::Swiss, const Cache* data = nullptr);

inline bool isWhite(const uint8_t* frame, int x, int y) {
    return frame[(width - 1 - x) * stride + y / 8] & (0x80 >> (y % 8));
}
}
