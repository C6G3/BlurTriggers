#pragma once
// What the player does with the mouse and the keys. Windows tells the game's window about both, and the plugin reads along
// there. (The game has asked for every movement of the mouse itself: "raw input".)

#include <windows.h>

#include <mutex>
#include <vector>

namespace triggers {

class Input {
public:
    /// Everything that Windows tells the game's window.
    void hear(UINT message, WPARAM wParam, LPARAM lParam);

    struct News {
        float right = 0, down = 0; ///< steps of the mouse. Not while its right button is down: then it turns the camera
        float wheel = 0;           ///< notches, away from the player
        bool left = false, middle = false;
        bool rightClick = false;   ///< short, and without turning anything
        std::vector<int> keys;     ///< that were pressed: virtual key codes of Windows
        std::vector<int> cameUp;   ///< of these keys, and of VK_LBUTTON and VK_MBUTTON of the mouse. Each once
        std::vector<int> held;     ///< what is down now
    };
    /// What has happened since the last call.
    News take();

private:
    void hearMouse(const RAWMOUSE& mouse, DWORD time);
    void setDown(int code, bool isDown);

    std::mutex m_mutex;
    News m_news;
    bool m_rightDown = false;
    DWORD m_rightSince = 0;
    long m_rightMoved = 0;   ///< steps since it went down
    bool m_hasPlace = false; ///< for mice that say where they are and not how far they moved, as in a remote session
    long m_x = 0, m_y = 0;
};

} // namespace triggers
