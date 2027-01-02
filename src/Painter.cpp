#include "Painter.hpp"

#include "Hook.hpp"
#include "Log.hpp"
#include "game/Addresses.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace triggers {
namespace {

Painter* g_painter = nullptr;

HRESULT(WINAPI* g_present)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*) = nullptr;
HRESULT(WINAPI* g_presentChain)(IDirect3DSwapChain9*, const RECT*, const RECT*, HWND, const RGNDATA*, DWORD) = nullptr;
HRESULT(WINAPI* g_reset)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*) = nullptr;

/// Holds a COM object and gives it back at the end.
template <class T>
class Com {
public:
    Com() = default;
    Com(const Com&) = delete;
    Com& operator=(const Com&) = delete;
    ~Com()
    {
        if (m_object != nullptr)
            m_object->Release();
    }
    T* get() const { return m_object; }
    T* operator->() const { return m_object; }
    T** put() { return &m_object; }

private:
    T* m_object = nullptr;
};

/// The device the game draws with, null until it has one.
IDirect3DDevice9* gameDevice()
{
    const char* display = *reinterpret_cast<const char* const*>(blur::address::kDisplay);
    return display != nullptr ? *reinterpret_cast<IDirect3DDevice9* const*>(display + blur::address::kDeviceInDisplay) : nullptr;
}

/// The place of a function in the table every COM object starts with.
std::uintptr_t virtualFunction(void* object, int index) { return reinterpret_cast<std::uintptr_t>((*static_cast<void***>(object))[index]); }

HRESULT WINAPI onPresent(IDirect3DDevice9* device, const RECT* source, const RECT* target, HWND window, const RGNDATA* dirty)
{
    g_painter->onPresent(device);
    return g_present(device, source, target, window, dirty);
}

HRESULT WINAPI onPresentChain(IDirect3DSwapChain9* chain, const RECT* source, const RECT* target, HWND window, const RGNDATA* dirty, DWORD flags)
{
    Com<IDirect3DDevice9> device;
    if (SUCCEEDED(chain->GetDevice(device.put())))
        g_painter->onPresent(device.get());
    return g_presentChain(chain, source, target, window, dirty, flags);
}

HRESULT WINAPI onReset(IDirect3DDevice9* device, D3DPRESENT_PARAMETERS* parameters)
{
    g_painter->onReset();
    return g_reset(device, parameters);
}

std::wstring wide(const std::string& text)
{
    std::wstring result(static_cast<std::size_t>(MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), static_cast<int>(result.size()));
    return result;
}

// How to make a drawing out of its name.
constexpr std::string_view kPoint = "\1point", kDot = "\1dot", kPointer = "\1pointer", kAim = "\1aim", kLine = "\1line";

Drawing makeSign(const std::string& name, std::uint32_t colour, float scale)
{
    return name == kPoint ? drawPoint(colour, scale)
         : name == kDot   ? drawDot(colour, scale)
         : name == kLine  ? drawLine(colour, scale)
         : name == kAim   ? drawAim(scale)
                          : drawPointer(scale);
}

/// The first letter says which symbol, the rest is the text.
Drawing makeBubble(const std::string& name, std::uint32_t colour, float scale)
{
    return drawBubble(wide(name.substr(1)), static_cast<Button>(name[0] - 'a'), colour, scale);
}

/// 0 below `from`, 1 above `to`, and slower towards the end.
float eased(float from, float to, float value)
{
    const float left = 1 - std::clamp((value - from) / (to - from), 0.0f, 1.0f);
    return 1 - left * left * left;
}

} // namespace

Painter::Painter() { g_painter = this; }

void Painter::begin()
{
    if (m_hooked)
        return;
    IDirect3DDevice9* const device = gameDevice();
    if (device == nullptr)
        return;
    m_hooked = true;
    bool drawing = hook(virtualFunction(device, 17), &triggers::onPresent, g_present) && hook(virtualFunction(device, 16), &triggers::onReset, g_reset);
    Com<IDirect3DSwapChain9> chain;
    if (SUCCEEDED(device->GetSwapChain(0, chain.put())))
        drawing = hook(virtualFunction(chain.get(), 3), &onPresentChain, g_presentChain) && drawing;
    if (!drawing)
        failure("The plugin can't draw on the game's picture.");
}

void Painter::show(Scene scene)
{
    const std::lock_guard lock(m_mutex);
    m_scene = std::move(scene);
    m_sceneTime = GetTickCount();
    m_hasScene = !m_scene.bubbles.empty() || !m_scene.dots.empty() || m_scene.pointerShown > 0;
}

void Painter::onReset()
{
    const std::lock_guard lock(m_mutex);
    forgetTextures();
}

void Painter::forgetTextures()
{
    for (auto& [key, texture] : m_textures)
        if (texture.texture != nullptr)
            texture.texture->Release();
    m_textures.clear();
}

void Painter::onPresent(IDirect3DDevice9* device)
{
    const std::lock_guard lock(m_mutex);
    if (m_isDrawing || m_failed)
        return;
    if (device != m_device) { // the game made itself a new one
        forgetTextures();
        m_device = device;
    }
    Com<IDirect3DSurface9> picture;
    D3DSURFACE_DESC size{};
    if (FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, picture.put())) || FAILED(picture->GetDesc(&size)))
        return;
    m_width = static_cast<float>(size.Width);
    m_height = static_cast<float>(size.Height);
    constexpr DWORD kPatience = 250; // milliseconds: a menu is open, or the race is over
    if (!m_hasScene || GetTickCount() - m_sceneTime > kPatience || device->TestCooperativeLevel() != D3D_OK)
        return;

    m_isDrawing = true;
    // Whatever the game was drawing on last: afterwards everything is as it was. (Without Capture() some drivers only keep half of the shaders' registers.)
    Com<IDirect3DStateBlock9> state;
    Com<IDirect3DSurface9> oldTarget, oldDepth;
    if (SUCCEEDED(device->CreateStateBlock(D3DSBT_ALL, state.put())) && SUCCEEDED(state->Capture())) {
        device->GetRenderTarget(0, oldTarget.put());
        device->GetDepthStencilSurface(oldDepth.put());
        device->SetRenderTarget(0, picture.get());
        device->SetDepthStencilSurface(nullptr);
        const bool ownScene = SUCCEEDED(device->BeginScene());
        draw(device, m_scene);
        if (ownScene)
            device->EndScene();
        device->SetRenderTarget(0, oldTarget.get());
        device->SetDepthStencilSurface(oldDepth.get());
        state->Apply();
    }
    m_isDrawing = false;
}

void Painter::draw(IDirect3DDevice9* device, const Scene& scene)
{
    D3DVIEWPORT9 whole{0, 0, static_cast<DWORD>(m_width.load()), static_cast<DWORD>(m_height.load()), 0, 1};
    device->SetViewport(&whole);
    device->SetVertexShader(nullptr);
    device->SetPixelShader(nullptr);
    device->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
    constexpr std::pair<D3DRENDERSTATETYPE, DWORD> kStates[] = {
        {D3DRS_ZENABLE, FALSE}, {D3DRS_ZWRITEENABLE, FALSE}, {D3DRS_ALPHATESTENABLE, FALSE}, {D3DRS_STENCILENABLE, FALSE},
        {D3DRS_SCISSORTESTENABLE, FALSE}, {D3DRS_CULLMODE, D3DCULL_NONE}, {D3DRS_FILLMODE, D3DFILL_SOLID}, {D3DRS_LIGHTING, FALSE},
        {D3DRS_FOGENABLE, FALSE}, {D3DRS_SRGBWRITEENABLE, FALSE}, {D3DRS_COLORWRITEENABLE, 0x7}, {D3DRS_CLIPPING, TRUE},
        {D3DRS_CLIPPLANEENABLE, 0}, {D3DRS_ALPHABLENDENABLE, TRUE}, {D3DRS_SEPARATEALPHABLENDENABLE, FALSE}, {D3DRS_BLENDOP, D3DBLENDOP_ADD},
        {D3DRS_SRCBLEND, D3DBLEND_ONE}, {D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA}};
    for (const auto& [name, value] : kStates)
        device->SetRenderState(name, value);
    constexpr std::pair<D3DTEXTURESTAGESTATETYPE, DWORD> kStage[] = {
        {D3DTSS_COLOROP, D3DTOP_MODULATE}, {D3DTSS_COLORARG1, D3DTA_TEXTURE}, {D3DTSS_COLORARG2, D3DTA_DIFFUSE},
        {D3DTSS_ALPHAOP, D3DTOP_MODULATE}, {D3DTSS_ALPHAARG1, D3DTA_TEXTURE}, {D3DTSS_ALPHAARG2, D3DTA_DIFFUSE},
        {D3DTSS_TEXCOORDINDEX, 0}, {D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE}, {D3DTSS_RESULTARG, D3DTA_CURRENT}};
    for (const auto& [name, value] : kStage)
        device->SetTextureStageState(0, name, value);
    device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    device->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    constexpr std::pair<D3DSAMPLERSTATETYPE, DWORD> kSampler[] = {
        {D3DSAMP_MINFILTER, D3DTEXF_LINEAR}, {D3DSAMP_MAGFILTER, D3DTEXF_LINEAR}, {D3DSAMP_MIPFILTER, D3DTEXF_NONE},
        {D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP}, {D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP}, {D3DSAMP_SRGBTEXTURE, FALSE}};
    for (const auto& [name, value] : kSampler)
        device->SetSamplerState(0, name, value);

    drawScene(scene);
}

void Painter::drawScene(const Scene& scene)
{
    const float unit = m_height / 1080; // sizes are those of a screen with 1080 lines
    if (m_textures.size() > 60)         // texts that nobody needs any more
        forgetTextures();

    for (const Scene::Dot& dot : scene.dots) {
        const Texture& texture = textureOf(std::string(kDot), &makeSign, dot.colour, unit * dot.scale * kLargest);
        const float scale = dot.size / kLargest;
        const float half = static_cast<float>(texture.drawing.width) / 2 * scale;
        sprite(texture, dot.point.x - half, dot.point.y - half, scale, dot.shown);
    }
    for (const Scene::Bubble& bubble : scene.bubbles)
        drawBubble(bubble, unit * bubble.scale);
    if (scene.pointerShown > 0) {
        const Texture& texture = textureOf(std::string(scene.isAim ? kAim : kPointer), &makeSign, 0, unit * scene.pointerSize);
        const Drawing& sign = texture.drawing;
        const float left = scene.isAim ? static_cast<float>(sign.width) / 2 : sign.left, top = scene.isAim ? static_cast<float>(sign.height) / 2 : sign.top;
        sprite(texture, scene.pointer.x - left, scene.pointer.y - top, 1, scene.pointerShown);
    }
}

void Painter::drawBubble(const Scene::Bubble& bubble, float unit)
{
    const float made = unit * kLargest, scale = bubble.size / kLargest, step = unit * bubble.size;
    const float way = bubble.toTheLeft ? -1.0f : 1.0f;

    // First the point, then the line grows out of it, and at last comes the text.
    const float point = eased(0, 0.3f, bubble.shown), up = eased(0.05f, 0.45f, bubble.shown), across = eased(0.35f, 0.8f, bubble.shown);
    const float text = eased(0.45f, 1, bubble.shown);
    const Texture& lineTexture = textureOf(std::string(kLine), &makeSign, bubble.colour, made);
    const Texture& pointTexture = textureOf(std::string(kPoint), &makeSign, bubble.colour, made);
    std::vector<const Texture*> rows;
    float wide = 0;
    for (const auto& [button, words] : bubble.rows) {
        rows.push_back(&textureOf(std::string(1, static_cast<char>('a' + static_cast<int>(button))) + words, &makeBubble, bubble.colour, made));
        wide = std::max(wide, (rows.back()->drawing.right - rows.back()->drawing.left) * scale);
    }
    const Picture::Pixel elbow{bubble.point.x + way * 34 * step, bubble.point.y - 50 * step};
    const Picture::Pixel from{bubble.point.x + way * 5 * step, bubble.point.y - 7.3f * step}; // at the edge of the ring
    line(lineTexture, from, {from.x + (elbow.x - from.x) * up, from.y + (elbow.y - from.y) * up}, scale, point, point);
    if (up > 0.99f) {
        const float grown = across * (wide + 3 * step), fading = std::min(grown, 14 * step);
        const auto along = [&](float pixels) { return Picture::Pixel{elbow.x + way * pixels, elbow.y}; };
        const bool isBar = bubble.amount >= 0; // then the line fills up while the part opens
        const float solid = isBar ? 0.5f : 1;
        line(lineTexture, elbow, along(grown), scale, solid, solid);
        line(lineTexture, along(grown), along(grown + fading), scale, solid, 0);
        if (isBar && bubble.amount > 0.01f)
            line(lineTexture, elbow, along(grown * bubble.amount), scale, 1, 1);
    }
    const float half = static_cast<float>(pointTexture.drawing.width) / 2 * scale * (0.5f + 0.5f * point);
    sprite(pointTexture, bubble.point.x - half, bubble.point.y - half, scale * (0.5f + 0.5f * point), point, bubble.pressed);

    float below = elbow.y + 8 * step;
    for (const Texture* const row : rows) {
        const Drawing& sign = row->drawing;
        const float width = (sign.right - sign.left) * scale, height = (sign.bottom - sign.top) * scale;
        const float left = bubble.toTheLeft ? elbow.x - 3 * step - width : elbow.x + 3 * step;
        const bool isFirst = row == rows.front();
        const float top = isFirst ? elbow.y - 8 * step - height + (1 - text) * 7 * step : below - (1 - text) * 7 * step;
        sprite(*row, left - sign.left * scale, top - sign.top * scale, scale, text, 0.6f * bubble.pressed);
        if (!isFirst)
            below += height + 5 * step;
    }
}

const Painter::Texture& Painter::textureOf(const std::string& name, Drawing (*make)(const std::string&, std::uint32_t, float), std::uint32_t colour, float scale)
{
    Texture& texture = m_textures[{name, colour, static_cast<int>(std::lround(scale * 1000))}];
    if (texture.texture != nullptr || texture.drawing.width != 0)
        return texture;

    texture.drawing = make(name, colour, scale);
    const UINT width = static_cast<UINT>(texture.drawing.width), height = static_cast<UINT>(texture.drawing.height);
    const bool made = SUCCEEDED(m_device->CreateTexture(width, height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &texture.texture, nullptr))
                   || SUCCEEDED(m_device->CreateTexture(width, height, 1, D3DUSAGE_DYNAMIC, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &texture.texture, nullptr));
    D3DLOCKED_RECT target{};
    if (made && SUCCEEDED(texture.texture->LockRect(0, &target, nullptr, 0))) {
        for (UINT row = 0; row < height; ++row)
            std::memcpy(static_cast<char*>(target.pBits) + row * target.Pitch, texture.drawing.pixels.data() + row * width, width * sizeof(std::uint32_t));
        texture.texture->UnlockRect(0);
    }
    else if (!std::exchange(m_failed, true))
        failure("Direct3D has no room for the plugin's pictures ({} x {}). There will be no bubbles.", width, height);
    texture.drawing.pixels = {};
    return texture;
}

/// `corners` go around: upper left, upper right, lower right, lower left. How solid it is can be different at both ends.
/// `light` makes it brighter than it is.
void Painter::quad(const Texture& texture, const Picture::Pixel (&corners)[4], float solidLeft, float solidRight, float light)
{
    if (texture.texture == nullptr || std::max(solidLeft, solidRight) <= 0.003f)
        return;
    const auto byte = [](float value) { return static_cast<DWORD>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255)); };
    const auto covering = [&](float solid) { return D3DCOLOR_ARGB(byte(solid), byte(solid), byte(solid), byte(solid)); };
    const auto adding = [&](float solid) { return D3DCOLOR_ARGB(0, byte(solid * light), byte(solid * light), byte(solid * light)); }; // covers nothing
    const auto draw = [&](D3DCOLOR left, D3DCOLOR right) {
        const auto corner = [&](int i, D3DCOLOR colour, float u, float v) { return Corner{corners[i].x - 0.5f, corners[i].y - 0.5f, 0, 1, colour, u, v}; };
        const Corner fan[] = {corner(0, left, 0, 0), corner(1, right, 1, 0), corner(2, right, 1, 1), corner(3, left, 0, 1)};
        m_device->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, fan, sizeof(Corner));
    };
    m_device->SetTexture(0, texture.texture);
    draw(covering(solidLeft), covering(solidRight));
    if (light > 0)
        draw(adding(solidLeft), adding(solidRight));
}

void Painter::sprite(const Texture& texture, float left, float top, float scale, float solid, float light)
{
    const float right = left + static_cast<float>(texture.drawing.width) * scale, bottom = top + static_cast<float>(texture.drawing.height) * scale;
    quad(texture, {{left, top}, {right, top}, {right, bottom}, {left, bottom}}, solid, solid, light);
}

void Painter::line(const Texture& texture, Picture::Pixel from, Picture::Pixel to, float scale, float solidFrom, float solidTo)
{
    const float distance = std::hypot(to.x - from.x, to.y - from.y);
    if (distance < 0.5f)
        return;
    const float half = static_cast<float>(texture.drawing.height) / 2 * scale;
    const float x = -(to.y - from.y) / distance * half, y = (to.x - from.x) / distance * half; // across the line
    quad(texture, {{from.x - x, from.y - y}, {to.x - x, to.y - y}, {to.x + x, to.y + y}, {from.x + x, from.y + y}}, solidFrom, solidTo, 0);
}

} // namespace triggers
