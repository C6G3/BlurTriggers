#include "Scripts.hpp"

#include "Log.hpp"

#include <windows.h>

namespace triggers {
namespace {

const char* nameOf(Event event)
{
    switch (event) {
    case Event::Left: return "left";
    case Event::Right: return "right";
    case Event::Middle: return "middle";
    case Event::Wheel: return "wheel";
    case Event::Release: return "release";
    default: return "key";
    }
}

void __cdecl complain(const char* text) { failure("{}", text); }

} // namespace

bool runScript(const Click& click)
{
    using Run = void(__cdecl*)(int car, const char* script, const char* function, const char* part, const char* event, float amount, const char* trigger,
                               void(__cdecl* complain)(const char* text));
    const HMODULE plugin = GetModuleHandleW(L"BlurScriptHook.asi");
    const auto run = plugin != nullptr ? reinterpret_cast<Run>(GetProcAddress(plugin, "BlurScriptHookTrigger")) : nullptr;
    if (run == nullptr)
        return false;
    run(static_cast<int>(click.car), click.script.c_str(), click.function.c_str(), click.part.c_str(), nameOf(click.event), click.amount, click.trigger.c_str(), &complain);
    return true;
}

} // namespace triggers
