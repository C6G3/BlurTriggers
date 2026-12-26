// Draws what the plugin shows into .bmp files, before a dark, a bright and a coloured background, to look at it without the
// game.

#include "Drawings.hpp"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <vector>

using namespace triggers;

namespace {

struct Sheet {
    int width, height;
    std::vector<std::uint32_t> pixels;

    Sheet(int w, int h) : width(w), height(h), pixels(static_cast<std::size_t>(w) * h)
    {
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                pixels[y * w + x] = x < w / 3 ? 0x14181E : x < 2 * w / 3 ? 0xCFD6DE : 0x3E6A9C;
    }

    void put(const Drawing& drawing, int left, int top)
    {
        for (int y = 0; y < drawing.height; ++y)
            for (int x = 0; x < drawing.width; ++x) {
                const int column = left + x, row = top + y;
                if (column < 0 || column >= width || row < 0 || row >= height)
                    continue;
                const std::uint32_t above = drawing.pixels[y * drawing.width + x];
                std::uint32_t& below = pixels[row * width + column];
                std::uint32_t result = 0;
                for (const int shift : {0, 8, 16})
                    result |= std::min(255u, (above >> shift & 255) + (below >> shift & 255) * (255 - (above >> 24)) / 255) << shift;
                below = result;
            }
    }

    void save(const std::filesystem::path& file) const
    {
        const BITMAPINFOHEADER info{sizeof(BITMAPINFOHEADER), width, -height, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
        const DWORD before = sizeof(BITMAPFILEHEADER) + sizeof(info);
        const BITMAPFILEHEADER header{0x4D42, before + static_cast<DWORD>(pixels.size() * 4), 0, 0, before};
        std::ofstream stream(file, std::ios::binary);
        stream.write(reinterpret_cast<const char*>(&header), sizeof(header));
        stream.write(reinterpret_cast<const char*>(&info), sizeof(info));
        stream.write(reinterpret_cast<const char*>(pixels.data()), static_cast<std::streamsize>(pixels.size() * 4));
    }
};

} // namespace

int main(int count, char** words)
{
    const std::filesystem::path folder = count > 1 ? words[1] : ".";
    constexpr float kScale = 1.3f; // as large as the plugin makes them for a screen with 1080 lines
    Sheet sheet(1290, 640);
    for (int column = 0; column < 3; ++column) {
        const int left = 10 + column * 430;
        sheet.put(drawBubble(L"Open door", Button::Left, 0x28A8FF, kScale), left, 4);
        sheet.put(drawBubble(L"Fold mirrors", Button::Wheel, 0x28A8FF, kScale), left, 84);
        sheet.put(drawBubble(L"Close bonnet", Button::Left, 0xFF7A1C, kScale), left, 164);
        sheet.put(drawBubble(L"Radio", Button::Right, 0x4FD84A, kScale), left, 244);
        sheet.put(drawBubble(L"\u00D6ffnen \u2013 caf\u00E9", Button::Middle, 0xE33BC6, kScale), left, 324);
        sheet.put(drawBubble(L"Open boot", Button::Left, 0x28A8FF, 0.72f), left, 410);
        sheet.put(drawPoint(0x28A8FF, kScale), left, 470);
        sheet.put(drawDot(0x28A8FF, kScale), left + 90, 484);
        sheet.put(drawPointer(1.0f), left + 140, 470);
        sheet.put(drawAim(1.0f), left + 185, 480);
        sheet.put(drawPointer(2.5f), left + 10, 525);
        for (int x = 0; x < 40; ++x)
            sheet.put(drawLine(0x28A8FF, kScale), left + 220 + 4 * x, 490);
    }
    const std::filesystem::path file = folder / "drawings.bmp";
    sheet.save(file);
    std::printf("%s\n", file.string().c_str());
    return 0;
}
