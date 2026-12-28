#pragma once
// Shows bubbles, dots and the pointer on the finished picture of the game, with its own Direct3D 9.

#include "Drawings.hpp"
#include "Triggers.hpp"

#include <windows.h>

#include <d3d9.h>

#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <tuple>
#include <vector>

namespace triggers {

/// What there is to see besides the game.
struct Scene {
    struct Bubble {
        Picture::Pixel point;   ///< what it points to
        float scale = 1;        ///< what this trigger has chosen
        float size = 1;         ///< times that: the farther away, the smaller. Up to Painter::kLargest
        bool toTheLeft = false; ///< of the point
        float shown = 0;        ///< 0 to 1
        float pressed = 0;      ///< 1 right after a click, then less and less
        float amount = -1;      ///< how far the part is open, 0 to 1. Less than 0: there is nothing to show
        std::uint32_t colour = 0;
        struct Row {
            Button button;
            std::string text;   ///< UTF-8
        };
        std::vector<Row> rows;  ///< what can be done here. The first one stands on the line, the others below it
    };
    struct Dot {
        Picture::Pixel point;
        float scale = 1, size = 1, shown = 0;
        std::uint32_t colour = 0;
    };

    std::vector<Bubble> bubbles;
    std::vector<Dot> dots;
    Picture::Pixel pointer;
    float pointerShown = 0, pointerSize = 1;
    bool isAim = false; ///< a small ring instead of the arrow
};

class Painter {
public:
    static constexpr float kLargest = 1.3f;

    Painter();
    Painter(const Painter&) = delete;
    Painter& operator=(const Painter&) = delete;

    /// Steps into the drawing as soon as the game has a Direct3D 9 device. Call it now and then.
    void begin();

    /// What the next pictures show. When nothing new comes for a moment, as in a menu, it all goes away.
    void show(Scene scene);

    /// Of the game's picture, in pixels. 0 as long as there was none.
    float width() const { return m_width; }
    float height() const { return m_height; }

    // Direct3D calls these.
    void onPresent(IDirect3DDevice9* device);
    void onReset();

private:
    struct Texture {
        IDirect3DTexture9* texture = nullptr;
        Drawing drawing; ///< without its pixels
    };
    struct Corner {
        float x, y, z, w;
        D3DCOLOR colour;
        float u, v;
    };

    void draw(IDirect3DDevice9* device, const Scene& scene);
    void drawScene(const Scene& scene);
    void drawBubble(const Scene::Bubble& bubble, float unit);
    const Texture& textureOf(const std::string& name, Drawing (*make)(const std::string& name, std::uint32_t colour, float scale), std::uint32_t colour, float scale);
    void quad(const Texture& texture, const Picture::Pixel (&corners)[4], float solidLeft, float solidRight, float light);
    void sprite(const Texture& texture, float left, float top, float scale, float solid, float light = 0);
    void line(const Texture& texture, Picture::Pixel from, Picture::Pixel to, float scale, float solidFrom, float solidTo);
    void forgetTextures();

    std::mutex m_mutex; ///< the picture is shown by another thread than the one that works it out
    Scene m_scene;
    DWORD m_sceneTime = 0;
    bool m_hasScene = false;

    IDirect3DDevice9* m_device = nullptr;
    std::map<std::tuple<std::string, std::uint32_t, int>, Texture> m_textures;
    std::atomic<float> m_width = 0, m_height = 0;
    bool m_hooked = false, m_isDrawing = false, m_failed = false;
};

} // namespace triggers
