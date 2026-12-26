#include "Input.hpp"

#include <cstdlib>
#include <utility>

namespace triggers {

void Input::hear(UINT message, WPARAM wParam, LPARAM lParam)
{
    const std::lock_guard lock(m_mutex);
    switch (message) {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if ((HIWORD(lParam) & KF_REPEAT) == 0 && m_news.keys.size() < 16)
            m_news.keys.push_back(static_cast<int>(wParam));
        break;
    case WM_KILLFOCUS: // from now on, nobody says when something comes up
        m_rightDown = false;
        break;
    case WM_INPUT: {
        if (GET_RAWINPUT_CODE_WPARAM(wParam) != RIM_INPUT) // another program is in front
            break;
        RAWINPUT input;
        UINT size = sizeof(input);
        const UINT read = GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT, &input, &size, sizeof(RAWINPUTHEADER));
        if (read != static_cast<UINT>(-1) && input.header.dwType == RIM_TYPEMOUSE)
            hearMouse(input.data.mouse, static_cast<DWORD>(GetMessageTime()));
        break;
    }
    default:
        break;
    }
}

void Input::hearMouse(const RAWMOUSE& mouse, DWORD time)
{
    long right = mouse.lLastX, down = mouse.lLastY;
    if ((mouse.usFlags & MOUSE_MOVE_ABSOLUTE) != 0) {
        right = m_hasPlace ? (mouse.lLastX - m_x) / 32 : 0;
        down = m_hasPlace ? (mouse.lLastY - m_y) / 32 : 0;
        m_x = mouse.lLastX;
        m_y = mouse.lLastY;
        m_hasPlace = true;
    }

    const USHORT buttons = mouse.usButtonFlags;
    if ((buttons & RI_MOUSE_RIGHT_BUTTON_DOWN) != 0) {
        m_rightDown = true;
        m_rightSince = time;
        m_rightMoved = 0;
    }
    if (m_rightDown)
        m_rightMoved += std::abs(right) + std::abs(down);
    else {
        m_news.right += static_cast<float>(right);
        m_news.down += static_cast<float>(down);
    }
    if ((buttons & RI_MOUSE_RIGHT_BUTTON_UP) != 0) {
        constexpr DWORD kShort = 300; // milliseconds
        constexpr long kStill = 8;    // steps: nobody holds a mouse quite still
        if (m_rightDown && time - m_rightSince < kShort && m_rightMoved < kStill)
            m_news.rightClick = true;
        m_rightDown = false;
    }
    m_news.left = m_news.left || (buttons & RI_MOUSE_LEFT_BUTTON_DOWN) != 0;
    m_news.middle = m_news.middle || (buttons & RI_MOUSE_MIDDLE_BUTTON_DOWN) != 0;
    if ((buttons & RI_MOUSE_WHEEL) != 0)
        m_news.wheel += static_cast<float>(static_cast<short>(mouse.usButtonData)) / WHEEL_DELTA;
}

Input::News Input::take()
{
    const std::lock_guard lock(m_mutex);
    return std::exchange(m_news, {});
}

} // namespace triggers
