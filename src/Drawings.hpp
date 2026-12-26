#pragma once
// The pictures the plugin shows: the bubble with its text, the point at the end of its line, and the pointer. They look like
// the signs of Blur's own menus. Everything is worked out in memory; Painter.cpp brings it to the screen.

#include <cstdint>
#include <string_view>
#include <vector>

namespace triggers {

/// A picture with light around it. The colours are already multiplied with how solid they are.
struct Drawing {
    int width = 0, height = 0;
    std::vector<std::uint32_t> pixels; ///< alpha, red, green, blue, eight bits each

    // Where the thing itself is in there, without the light around it.
    float left = 0, top = 0, right = 0, bottom = 0;
};

/// What the symbol beside the text shows: a mouse, and what to press on it.
enum class Button { Left, Right, Middle, Wheel };

/// `colour` is red, green, blue; `scale` how many pixels a pixel of a screen with 1080 lines gets.
Drawing drawBubble(std::wstring_view text, Button button, std::uint32_t colour, float scale);
Drawing drawPoint(std::uint32_t colour, float scale); ///< a ring with a dot, at the end of the line
Drawing drawDot(std::uint32_t colour, float scale);   ///< here is something to click
Drawing drawPointer(float scale);                     ///< an arrow. Its tip is at `left` and `top`
Drawing drawAim(float scale);                         ///< a small ring: instead of the arrow, in the middle of the screen
Drawing drawLine(std::uint32_t colour, float scale);  ///< a short piece from left to right, to be stretched

} // namespace triggers
