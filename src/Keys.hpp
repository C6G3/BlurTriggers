#pragma once
// Names of keys ("F5", "C", "NUMPAD3") with their Windows virtual key codes, and telling a short press from holding.

#include <string_view>

namespace triggers {

/// 0 when there is no such key. Upper and lower case are the same.
int keyCode(std::string_view name);

/// One key. When the game shows few pictures per second, a press begins and ends between two of them. So this goes by the
/// times on the messages of Windows, not by how the key stands when somebody looks.
class Key {
public:
    using Time = unsigned long; ///< milliseconds, as Windows counts them

    void press(Time time);
    void release(Time time);
    void forget(); ///< all of that was meant for something else

    struct News {
        int presses = 0;    ///< short ones, which have ended
        bool held = false;  ///< down for longer than that
        bool letGo = false; ///< it was held and has come up
    };
    /// What has happened since the last call.
    News take(Time now);

private:
    Time m_since = 0;
    bool m_down = false, m_held = false, m_letGo = false;
    int m_presses = 0;
};

} // namespace triggers
