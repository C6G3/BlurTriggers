#include "Drawings.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <span>
#include <string>

namespace triggers {
namespace {

struct Colour {
    float red = 0, green = 0, blue = 0;

    friend Colour operator*(const Colour& c, float f) { return {c.red * f, c.green * f, c.blue * f}; }
};

constexpr Colour kWhite{0.93f, 1, 0.98f}; // the game's own white is a little green

Colour colourOf(std::uint32_t rgb)
{
    return {static_cast<float>(rgb >> 16 & 255) / 255, static_cast<float>(rgb >> 8 & 255) / 255, static_cast<float>(rgb & 255) / 255};
}

/// The same colour as light: blue goes towards cyan, red towards orange.
Colour lit(const Colour& c)
{
    const auto brighter = [](float value) { return 1 - std::pow(1 - value, 1.8f); };
    return {brighter(c.red), brighter(c.green), brighter(c.blue)};
}

Colour mixed(const Colour& a, const Colour& b, float share)
{
    return {a.red + (b.red - a.red) * share, a.green + (b.green - a.green) * share, a.blue + (b.blue - a.blue) * share};
}

/// 0 below `from`, 1 above `to`, and soft in between.
float soft(float from, float to, float value)
{
    const float share = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
    return share * share * (3 - 2 * share);
}

/// How far a point is from the edge of a shape: less than 0 inside.
struct RoundedBox {
    float left, top, right, bottom, radius;

    float operator()(float x, float y) const
    {
        const float halfWidth = (right - left) / 2, halfHeight = (bottom - top) / 2;
        const float round = std::min({radius, halfWidth, halfHeight});
        const float outsideX = std::abs(x - (left + right) / 2) - halfWidth + round;
        const float outsideY = std::abs(y - (top + bottom) / 2) - halfHeight + round;
        return std::hypot(std::max(outsideX, 0.0f), std::max(outsideY, 0.0f)) + std::min(std::max(outsideX, outsideY), 0.0f) - round;
    }
};

struct Ring {
    float x, y, radius, halfWidth; ///< the middle of its line is `radius` away. Without a radius it is a filled circle

    float operator()(float px, float py) const { return std::abs(std::hypot(px - x, py - y) - radius) - halfWidth; }
};

/// A shape with straight edges and round corners.
struct Polygon {
    struct Corner {
        float x, y;
    };
    std::span<const Corner> corners;
    float radius;

    float operator()(float x, float y) const
    {
        float nearest = 1e9f, side = 1;
        for (std::size_t i = 0, before = corners.size() - 1; i < corners.size(); before = i++) {
            const Corner &from = corners[i], &to = corners[before];
            const float edgeX = to.x - from.x, edgeY = to.y - from.y, wayX = x - from.x, wayY = y - from.y;
            const float along = std::clamp((wayX * edgeX + wayY * edgeY) / (edgeX * edgeX + edgeY * edgeY), 0.0f, 1.0f);
            nearest = std::min(nearest, std::hypot(wayX - edgeX * along, wayY - edgeY * along));
            const bool below = y >= from.y, above = y < to.y, left = edgeX * wayY > edgeY * wayX;
            if (below == above && above == left) // the way out to one side crosses this edge
                side = -side;
        }
        return side * nearest - radius;
    }
};

class Canvas {
public:
    Canvas(float width, float height) : m_width(static_cast<int>(std::ceil(width))), m_height(static_cast<int>(std::ceil(height))), m_pixels(m_width * m_height) {}

    /// Paints one colour over what is there; `cover` says for the middle of each pixel how much of it, 0 to 1.
    template <class Cover, class Paint>
    void paint(const Cover& cover, const Paint& paint)
    {
        for (int row = 0; row < m_height; ++row)
            for (int column = 0; column < m_width; ++column) {
                const float x = static_cast<float>(column) + 0.5f, y = static_cast<float>(row) + 0.5f;
                if (const float share = std::clamp(cover(x, y), 0.0f, 1.0f); share > 0)
                    lay(m_pixels[row * m_width + column], paint(x, y), share);
            }
    }

    template <class Shape>
    void fill(const Shape& shape, const Colour& colour, float solid = 1)
    {
        paint([&](float x, float y) { return solid * (0.5f - shape(x, y)); }, [&](float, float) { return colour; });
    }

    /// Light around a shape. Below it stays dark, so it is only seen outside.
    template <class Shape>
    void glow(const Shape& shape, const Colour& colour, float reach, float strength)
    {
        paint([&](float x, float y) { const float away = std::max(shape(x, y), 0.0f) / reach; return strength * std::exp(-4 * away * away) * (1 - soft(0.7f, 1, away)); },
              [&](float, float) { return colour; });
    }

    Drawing finished() const
    {
        const auto byte = [](float value) { return static_cast<std::uint32_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255)); };
        Drawing drawing;
        drawing.width = m_width;
        drawing.height = m_height;
        drawing.right = static_cast<float>(m_width);
        drawing.bottom = static_cast<float>(m_height);
        drawing.pixels.reserve(m_pixels.size());
        for (const Pixel& pixel : m_pixels)
            drawing.pixels.push_back(byte(pixel.solid) << 24 | byte(pixel.colour.red) << 16 | byte(pixel.colour.green) << 8 | byte(pixel.colour.blue));
        return drawing;
    }

private:
    struct Pixel {
        Colour colour; ///< multiplied with `solid`
        float solid = 0;
    };

    static void lay(Pixel& pixel, const Colour& colour, float share)
    {
        const float left = 1 - share;
        pixel.colour = {colour.red * share + pixel.colour.red * left, colour.green * share + pixel.colour.green * left,
                        colour.blue * share + pixel.colour.blue * left};
        pixel.solid = share + pixel.solid * left;
    }

    int m_width, m_height;
    std::vector<Pixel> m_pixels;
};

/// Letters, as how much of each pixel they cover.
class Letters {
public:
    Letters(std::wstring_view text, float height)
    {
        // Windows draws them four times as large; the average of 16 of its pixels gives soft and even edges.
        const HDC dc = CreateCompatibleDC(nullptr);
        const HFONT font = CreateFontW(-static_cast<int>(std::lround(height * kFine)), 0, 0, 0, FW_HEAVY, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                       OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Arial Black");
        const HGDIOBJ oldFont = SelectObject(dc, font);
        SetTextCharacterExtra(dc, static_cast<int>(std::lround(height * kFine * 0.02f)));
        SIZE size{};
        const int count = static_cast<int>(text.size());
        GetTextExtentPoint32W(dc, text.data(), count, &size);
        m_width = std::clamp<int>(size.cx / kFine + 2, 1, 2000);
        m_height = std::clamp<int>(size.cy / kFine + 1, 1, 400);

        BITMAPINFO info{};
        info.bmiHeader = {sizeof(BITMAPINFOHEADER), m_width * kFine, -m_height * kFine, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
        void* bits = nullptr;
        const HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        m_cover.resize(static_cast<std::size_t>(m_width) * m_height);
        if (bitmap != nullptr) {
            const HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
            SetTextColor(dc, RGB(255, 255, 255));
            SetBkMode(dc, TRANSPARENT);
            TextOutW(dc, kFine / 2, 0, text.data(), count);
            GdiFlush();
            const auto* pixels = static_cast<const std::uint32_t*>(bits);
            for (int y = 0; y < m_height * kFine; ++y)
                for (int x = 0; x < m_width * kFine; ++x)
                    m_cover[y / kFine * m_width + x / kFine] += static_cast<float>(pixels[y * m_width * kFine + x] >> 8 & 255) / (255.0f * kFine * kFine);
            SelectObject(dc, oldBitmap);
            DeleteObject(bitmap);
        }
        SelectObject(dc, oldFont);
        DeleteObject(font);
        DeleteDC(dc);
    }

    float width() const { return static_cast<float>(m_width); }
    float height() const { return static_cast<float>(m_height); }
    float cover(float x, float y) const
    {
        const int column = static_cast<int>(std::floor(x)), row = static_cast<int>(std::floor(y));
        return column >= 0 && column < m_width && row >= 0 && row < m_height ? m_cover[row * m_width + column] : 0;
    }

private:
    static constexpr int kFine = 4;
    int m_width = 0, m_height = 0;
    std::vector<float> m_cover;
};

/// A mouse from above. What to press on it is white.
void drawMouse(Canvas& canvas, const RoundedBox& body, Button button, const Colour& colour, float scale)
{
    const Colour dark = colour * 0.22f;
    const float middle = (body.left + body.right) / 2, waist = body.top + (body.bottom - body.top) * 0.44f, gap = 0.9f * scale;
    canvas.paint([&](float x, float y) { return 0.5f - body(x, y); },
                 [&](float, float y) { return mixed(colour, lit(colour), soft(body.top, body.bottom, y)); });

    const bool isRight = button == Button::Right;
    const auto half = [&](float x, float y) { // one of the two buttons
        const float side = isRight ? middle + gap - x : x - middle + gap;
        return std::max({body(x, y) + 1.6f * scale, side, y - waist + gap});
    };
    if (button == Button::Left || button == Button::Right)
        canvas.fill(half, kWhite);
    const auto lines = [&](float x, float y) { // between the buttons, and below them
        const float across = std::max(std::abs(y - waist) - gap / 2, body(x, y));
        const float along = std::max({std::abs(x - middle) - gap / 2, y - waist, body(x, y)});
        return std::min(across, along);
    };
    canvas.fill(lines, dark, 0.85f);

    const RoundedBox wheel{middle - 2 * scale, body.top + 4.2f * scale, middle + 2 * scale, waist - 2.2f * scale, 2 * scale};
    const bool isWheel = button == Button::Wheel || button == Button::Middle;
    canvas.fill([&](float x, float y) { return wheel(x, y) - scale; }, dark);
    canvas.fill(wheel, isWheel ? kWhite : colour);
    if (button == Button::Wheel) // up and down
        for (const float way : {-1.0f, 1.0f}) {
            const float tip = (body.top + body.bottom) / 2 + way * ((body.bottom - body.top) / 2 + 6.5f * scale);
            canvas.fill([&](float x, float y) {
                const float from = (tip - y) * way; // how far from the tip, towards the mouse
                return std::max({-from, from - 4 * scale, (std::abs(x - middle) - from) * 0.7f});
            }, lit(colour));
        }
}

} // namespace

Drawing drawBubble(std::wstring_view text, Button button, std::uint32_t rgb, float scale)
{
    const Colour colour = colourOf(rgb);
    const float glow = 15 * scale, high = 32 * scale, mouseWide = 20 * scale, gap = 7 * scale, padding = 13 * scale;
    const Letters letters(text, 17.5f * scale);
    const float pillWide = letters.width() + 2 * padding;
    Canvas canvas(2 * glow + mouseWide + gap + pillWide, 2 * glow + high);

    const RoundedBox mouse{glow, glow + scale, glow + mouseWide, glow + high - scale, mouseWide / 2};
    const RoundedBox pill{glow + mouseWide + gap, glow, glow + mouseWide + gap + pillWide, glow + high, 7 * scale};
    canvas.glow([&](float x, float y) { return std::min(mouse(x, y), pill(x, y)); }, colour, glow, 0.62f);

    // Dark at the top and at both ends, bright along the lower edge.
    canvas.paint([&](float x, float y) { return 0.94f * (0.5f - pill(x, y)); },
                 [&](float x, float y) {
                     const float down = (y - pill.top) / high;
                     const float end = std::min(x - pill.left, pill.right - x) / (22 * scale);
                     const float light = (0.34f + 0.38f * soft(0.05f, 0.8f, down)) * (0.72f + 0.28f * soft(0, 1, end)) + 0.42f * soft(0.8f, 1, down);
                     return colour * light;
                 });
    canvas.fill([&](float x, float y) { return std::abs(pill(x, y) + 0.7f * scale) - 0.6f * scale; }, colour, 0.75f);

    const float textLeft = pill.left + padding, textTop = pill.top + (high - letters.height()) / 2 - 0.3f * scale;
    canvas.paint([&](float x, float y) { return letters.cover(x - textLeft, y - textTop); }, [&](float, float) { return lit(colour); });
    drawMouse(canvas, mouse, button, colour, scale);

    Drawing drawing = canvas.finished();
    drawing.left = mouse.left;
    drawing.top = pill.top;
    drawing.right = pill.right;
    drawing.bottom = pill.bottom;
    return drawing;
}

Drawing drawPoint(std::uint32_t rgb, float scale)
{
    const Colour colour = colourOf(rgb);
    const float middle = 22 * scale;
    Canvas canvas(2 * middle, 2 * middle);
    const Ring ring{middle, middle, 7 * scale, 1.3f * scale};
    canvas.glow(ring, colour, 14 * scale, 0.7f);
    canvas.fill(ring, lit(colour));
    canvas.fill(Ring{middle, middle, 0, 3 * scale}, kWhite);
    return canvas.finished();
}

Drawing drawDot(std::uint32_t rgb, float scale)
{
    const Colour colour = colourOf(rgb);
    const float middle = 12 * scale;
    Canvas canvas(2 * middle, 2 * middle);
    const Ring dot{middle, middle, 0, 2.6f * scale};
    canvas.glow(dot, colour, 9 * scale, 0.7f);
    canvas.fill(dot, lit(colour));
    return canvas.finished();
}

Drawing drawPointer(float scale)
{
    const float left = 5 * scale, top = 5 * scale;
    Polygon::Corner corners[] = {{0, 0}, {2, 27.5f}, {8.8f, 20.5f}, {18.2f, 19}};
    for (Polygon::Corner& corner : corners)
        corner = {left + corner.x * scale, top + corner.y * scale};
    const Polygon arrow{corners, 1.4f * scale}, outline{corners, 3.1f * scale};
    Canvas canvas(left + 24 * scale, top + 33 * scale);
    canvas.fill(outline, {0.02f, 0.06f, 0.12f}, 0.9f); // dark, so that one sees it before the sky, too
    canvas.paint([&](float x, float y) { return 0.5f - arrow(x, y); },
                 [&](float, float y) { return mixed(kWhite, lit(colourOf(0x28A8FF)), 0.75f * soft(0.25f, 1, (y - top) / (27.5f * scale))); });
    Drawing drawing = canvas.finished();
    drawing.left = left;
    drawing.top = top;
    return drawing;
}

Drawing drawAim(float scale)
{
    const float middle = 16 * scale;
    Canvas canvas(2 * middle, 2 * middle);
    const Ring ring{middle, middle, 6 * scale, 0.9f * scale};
    canvas.glow(ring, {0.02f, 0.06f, 0.12f}, 6 * scale, 0.55f); // dark, so that one sees it before the sky, too
    canvas.fill(ring, kWhite);
    canvas.fill(Ring{middle, middle, 0, 1.5f * scale}, kWhite);
    return canvas.finished();
}

Drawing drawLine(std::uint32_t rgb, float scale)
{
    const Colour colour = colourOf(rgb);
    const float middle = 9 * scale;
    Canvas canvas(4, 2 * middle);
    const auto line = [&](float, float y) { return std::abs(y - middle) - 1.1f * scale; };
    canvas.glow(line, colour * 0.25f, 5 * scale, 0.4f); // dark, so that one sees it before the sky, too
    canvas.glow(line, colour, 8 * scale, 0.5f);
    canvas.fill(line, mixed(colour, lit(colour), 0.5f));
    return canvas.finished();
}

} // namespace triggers
