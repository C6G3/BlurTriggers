#include "Triggers.hpp"

#include <algorithm>
#include <cmath>

namespace triggers {

Opening usualOpening(PartName part, const std::optional<Action>& action)
{
    const auto turned = [](float degrees) { return Action{Action::Kind::Open, degrees, {}}; };
    const PartSounds clicks{"click.wav", "click.wav", ""}, motor{"", "", "small motor.wav"};
    Opening how{turned(30), 0.8f, clicks};
    switch (part.kind) {
    case kDoor: how = {turned(65), 0.8f, {"door open.wav", "door close.wav", ""}}; break;
    case kBonnet: how = {turned(55), 1, {"bonnet open.wav", "bonnet close.wav", ""}}; break;
    case kBoot: how = {turned(60), 1, {"boot open.wav", "boot close.wav", ""}}; break;
    case kMirror: how = {turned(60), 0.6f, motor}; break;
    case kWindow: how = {{Action::Kind::Slide, 0, {0, -0.33f, 0}}, 1.6f, {"", "", "window.wav"}}; break;
    default: break;
    }
    if (!action)
        return how;
    if (action->kind == Action::Kind::Slide && how.action.kind != Action::Kind::Slide)
        how.sounds = motor;
    if (action->kind != Action::Kind::Slide && how.action.kind == Action::Kind::Slide)
        how.sounds = clicks;
    how.action = *action;
    return how;
}

bool Command::listensTo(Event event) const
{
    return event == Event::Key ? key != 0 : std::ranges::find(buttons, event) != buttons.end();
}

const Command* Trigger::commandFor(Event event) const
{
    if (listensTo(event))
        return this;
    const auto found = std::ranges::find_if(more, [event](const Command& command) { return command.listensTo(event); });
    return found != more.end() ? &*found : nullptr;
}

std::optional<Picture::Pixel> Picture::pixelOf(const Vec3& world) const
{
    constexpr float kNear = 0.05f;
    const Vec3 seen = camera.toLocal(world);
    if (seen.z < kNear)
        return std::nullopt;
    const float scale = height / 2 / std::tan(fieldOfView / 2) / seen.z;
    return Pixel{width / 2 + seen.x * scale, height / 2 - seen.y * scale};
}

Vec3 Picture::through(Pixel pixel) const
{
    const float scale = std::tan(fieldOfView / 2) / (height / 2);
    const Vec3 local{(pixel.x - width / 2) * scale, (height / 2 - pixel.y) * scale, 1};
    return normalized(camera.axes.toWorld(local), camera.axes.forward);
}

int handleAt(const std::vector<Handle>& handles, const Picture& picture, Picture::Pixel pointer, int current)
{
    constexpr float kLetsGo = 1.35f;
    const Vec3 direction = picture.through(pointer);
    int nearest = -1;
    float least = 1;
    for (int i = 0; i < static_cast<int>(handles.size()); ++i) {
        const Handle& handle = handles[i];
        const std::optional<Picture::Pixel> pixel = picture.pixelOf(handle.place);
        if (!handle.isInSight || !pixel || pixel->x < 0 || pixel->y < 0 || pixel->x > picture.width || pixel->y > picture.height)
            continue;
        const Vec3 way = handle.place - picture.camera.place;
        const float reach = std::min(handle.reach, 0.2f * length(way)); // what is at arm's length would fill the screen otherwise
        float share = length(way - direction * dot(way, direction)) / std::max(reach, 0.001f);
        if (i == current)
            share /= kLetsGo;
        if (share < least) {
            least = share;
            nearest = i;
        }
    }
    return nearest;
}

bool isInCabin(const Vec3& camera)
{
    return std::abs(camera.x) < 0.85f && camera.y > -0.2f && camera.y < 1.5f && std::abs(camera.z) < 1.4f;
}

void Pointer::update(const Settings& settings, const Picture& picture, float right, float down, bool isBusy, float seconds)
{
    const bool moves = right != 0 || down != 0;
    m_still = moves ? 0 : m_still + seconds;
    if (settings.middle)
        m_x = m_y = 0.5f;
    else {
        const float step = settings.speed * picture.height / 1080; // on a large screen as fast as on a small one
        m_x = std::clamp(m_x + right * step / picture.width, 0.0f, 1.0f);
        m_y = std::clamp(m_y + down * step / picture.height, 0.0f, 1.0f);
    }
    m_awake = settings.middle || settings.hideAfter == 0 || m_still < settings.hideAfter * (isBusy ? 3 : 1);
    m_shown = faded(m_shown, m_awake, seconds, m_awake ? 0.08f : 0.35f);
}

float faded(float value, bool isThere, float seconds, float duration)
{
    const float step = seconds / std::max(duration, 0.001f);
    return std::clamp(value + (isThere ? step : -step), 0.0f, 1.0f);
}

} // namespace triggers
