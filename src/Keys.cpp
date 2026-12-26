#include "Keys.hpp"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <string>

namespace triggers {
namespace {

struct NamedKey {
    std::string_view name;
    int code;
};

constexpr NamedKey kNamedKeys[] = {
    {"BACKSPACE", VK_BACK}, {"TAB", VK_TAB}, {"ENTER", VK_RETURN}, {"SHIFT", VK_SHIFT}, {"CTRL", VK_CONTROL},
    {"ALT", VK_MENU}, {"CAPSLOCK", VK_CAPITAL}, {"SPACE", VK_SPACE}, {"PAGEUP", VK_PRIOR}, {"PAGEDOWN", VK_NEXT},
    {"END", VK_END}, {"HOME", VK_HOME}, {"LEFT", VK_LEFT}, {"UP", VK_UP}, {"RIGHT", VK_RIGHT}, {"DOWN", VK_DOWN},
    {"INSERT", VK_INSERT}, {"DELETE", VK_DELETE}, {"MULTIPLY", VK_MULTIPLY}, {"ADD", VK_ADD},
    {"SUBTRACT", VK_SUBTRACT}, {"DECIMAL", VK_DECIMAL}, {"DIVIDE", VK_DIVIDE}, {"TILDE", VK_OEM_3},
    {"MINUS", VK_OEM_MINUS}, {"PLUS", VK_OEM_PLUS}, {"COMMA", VK_OEM_COMMA}, {"PERIOD", VK_OEM_PERIOD},
    {"MOUSE3", VK_MBUTTON}, {"MOUSE4", VK_XBUTTON1}, {"MOUSE5", VK_XBUTTON2},
};

/// Longer than a press: the key is being held. The count of Windows begins at 0 again after 49 days, which this survives.
bool isLong(Key::Time since, Key::Time now) { return static_cast<long>(now - since) > 350; }

} // namespace

int keyCode(std::string_view name)
{
    std::string upper(name);
    std::ranges::transform(upper, upper.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    if (upper.size() == 1 && std::isalnum(static_cast<unsigned char>(upper[0])))
        return upper[0]; // letters and digits are their own code
    const auto numbered = [&](std::string_view prefix, int first, int count, int start) {
        if (!upper.starts_with(prefix) || upper.size() == prefix.size() || upper.size() > prefix.size() + 2)
            return 0;
        int number = 0;
        for (const char c : upper.substr(prefix.size())) {
            if (!std::isdigit(static_cast<unsigned char>(c)))
                return 0;
            number = number * 10 + (c - '0');
        }
        return number >= start && number < start + count ? first + number - start : 0;
    };
    if (const int code = numbered("F", VK_F1, 24, 1))
        return code;
    if (const int code = numbered("NUMPAD", VK_NUMPAD0, 10, 0))
        return code;
    const auto* found = std::ranges::find(kNamedKeys, std::string_view(upper), &NamedKey::name);
    return found != std::end(kNamedKeys) ? found->code : 0;
}

void Key::press(Time time)
{
    if (m_down)
        return;
    m_down = true;
    m_held = false;
    m_since = time;
}

void Key::release(Time time)
{
    if (!m_down)
        return;
    m_down = false;
    if (m_held || isLong(m_since, time))
        m_letGo = true;
    else
        ++m_presses;
}

void Key::forget() { *this = Key(); }

Key::News Key::take(Time now)
{
    m_held = m_held || (m_down && isLong(m_since, now));
    const News news{m_presses, m_down && m_held, m_letGo};
    m_presses = 0;
    m_letGo = false;
    return news;
}

} // namespace triggers
