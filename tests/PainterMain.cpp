// Shows whole bubbles with Direct3D 9 in a window that nobody sees, and saves the picture: painter_test [folder]

#include "Painter.hpp"

#include <windows.h>

#include <d3d9.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <vector>

using namespace triggers;

namespace {

constexpr int kWidth = 1920, kHeight = 1080;

void save(IDirect3DDevice9* device, IDirect3DSurface9* picture, const std::filesystem::path& file)
{
    IDirect3DSurface9* copy = nullptr;
    D3DLOCKED_RECT bits{};
    if (FAILED(device->CreateOffscreenPlainSurface(kWidth, kHeight, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &copy, nullptr))
        || FAILED(device->GetRenderTargetData(picture, copy)) || FAILED(copy->LockRect(&bits, nullptr, D3DLOCK_READONLY))) {
        std::printf("the picture can't be read\n");
        return;
    }
    const BITMAPINFOHEADER info{sizeof(BITMAPINFOHEADER), kWidth, -kHeight, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    const DWORD before = sizeof(BITMAPFILEHEADER) + sizeof(info);
    const BITMAPFILEHEADER header{0x4D42, before + kWidth * kHeight * 4, 0, 0, before};
    std::ofstream stream(file, std::ios::binary);
    stream.write(reinterpret_cast<const char*>(&header), sizeof(header));
    stream.write(reinterpret_cast<const char*>(&info), sizeof(info));
    for (int row = 0; row < kHeight; ++row)
        stream.write(static_cast<const char*>(bits.pBits) + row * bits.Pitch, kWidth * 4);
    copy->UnlockRect();
    copy->Release();
    std::printf("%s\n", file.string().c_str());
}

} // namespace

int main(int count, char** words)
{
    const std::filesystem::path folder = count > 1 ? words[1] : ".";
    const HWND window = CreateWindowW(L"STATIC", L"", WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, nullptr, nullptr);
    IDirect3D9* const direct3d = Direct3DCreate9(D3D_SDK_VERSION);
    D3DPRESENT_PARAMETERS parameters{};
    parameters.BackBufferWidth = kWidth;
    parameters.BackBufferHeight = kHeight;
    parameters.BackBufferFormat = D3DFMT_X8R8G8B8;
    parameters.SwapEffect = D3DSWAPEFFECT_DISCARD;
    parameters.Windowed = TRUE;
    parameters.hDeviceWindow = window;
    IDirect3DDevice9* device = nullptr;
    if (direct3d == nullptr || FAILED(direct3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &parameters, &device))) {
        std::printf("there is no Direct3D 9 here\n");
        return 0;
    }
    IDirect3DSurface9* picture = nullptr;
    device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &picture);
    constexpr D3DCOLOR kGrounds[] = {0xFF14181E, 0xFF3E6A9C, 0xFFCFD6DE};
    for (int i = 0; i < 3; ++i) {
        const D3DRECT part{i * kWidth / 3, 0, (i + 1) * kWidth / 3, kHeight};
        device->Clear(1, &part, D3DCLEAR_TARGET, kGrounds[i], 1, 0);
    }

    Scene scene;
    constexpr float kShown[] = {0.15f, 0.35f, 0.6f, 1};
    for (int column = 0; column < 3; ++column) {
        const float x = 250.0f + static_cast<float>(column * kWidth / 3);
        for (int row = 0; row < 4; ++row)
            scene.bubbles.push_back({{x, 150.0f + 110 * row}, 1, 1, false, kShown[row], 0, -1, 0x28A8FF, {{Button::Left, "Open door"}}});
        scene.bubbles.push_back({{x, 600}, 1, 1.3f, true, 1, 0, 0.4f, 0x28A8FF, {{Button::Wheel, "Fold mirror"}}});
        scene.bubbles.push_back({{x, 720}, 1, 0.72f, false, 1, 0, 1, 0xFF7A1C, {{Button::Left, "Close bonnet"}}});
        scene.bubbles.push_back({{x, 850}, 1, 1, false, 1, 1, -1, 0x28A8FF, {{Button::Left, "Close boot"}}});
        scene.bubbles.push_back({{x + 230, 850}, 0.5f, 1.3f, false, 1, 0, -1, 0x28A8FF, {{Button::Wheel, "Volume"}}}); // on a steering wheel, say
        // A knob that is turned and pressed.
        scene.bubbles.push_back({{x + 230, 720}, 0.7f, 1.3f, false, 1, 0, -1, 0x28A8FF, {{Button::Wheel, "21.5 \u00b0C"}, {Button::Left, "Recirculate"}}});
        scene.dots.push_back({{x - 60, 950}, 1, 1, 1, 0x28A8FF});
        scene.dots.push_back({{x + 60, 950}, 1, 0.72f, 0.5f, 0x28A8FF});
        scene.dots.push_back({{x + 160, 950}, 0.5f, 1.3f, 1, 0x28A8FF});
    }
    scene.pointer = {960, 980};
    scene.pointerShown = 1;

    device->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
    Painter painter;
    painter.show(scene);
    painter.onPresent(device);
    DWORD after = 0;
    device->GetRenderState(D3DRS_CULLMODE, &after);
    std::printf("%s  what the game had set is as it was\n", after == D3DCULL_CW ? "ok    " : "WRONG ");
    save(device, picture, folder / "painter.bmp");

    picture->Release();
    painter.onReset(); // gives the textures back
    std::printf("%s  nothing is left behind\n", device->Reset(&parameters) == D3D_OK ? "ok    " : "WRONG ");
    device->Release();
    direct3d->Release();
    return 0;
}
