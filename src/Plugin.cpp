// BlurTriggers.asi: a plugin for Blur (2010, PC) that lets one open doors and lids with the mouse, and click what else has a
// trigger. An .asi file is an ordinary DLL; the ASI loader (dinput8.dll) loads it into the game and calls InitializeASI().

#include "Game.hpp"
#include "GameCheck.hpp"
#include "Guard.hpp"
#include "Hook.hpp"
#include "Log.hpp"
#include "resource.h"
#include "version.h"

#include <windows.h>

#include <cctype>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

namespace {

HMODULE g_module = nullptr;
triggers::Game* g_game = nullptr; ///< never deleted: the game calls into it until the very end

void(__fastcall* g_showCameras)(blur::Cameras*, void*, float) = nullptr;
void(__fastcall* g_readyCar)(blur::DrawnCar*, void*) = nullptr;
LRESULT(__fastcall* g_windowMessage)(void*, void*, HWND, UINT, WPARAM, LPARAM) = nullptr;
void(__fastcall* g_netStep)(blur::NetRace*, void*, float) = nullptr;
bool(__fastcall* g_hearOnce)(blur::NetRace*, void*, const blur::NetMessage*, std::uint32_t, const void*, std::uint32_t, void*) = nullptr;

/// After a mistake the plugin does nothing more, and the game goes on without it.
template <class Callable>
void carefully(const char* what, Callable&& callable)
{
    triggers::Crash crash;
    if (g_game == nullptr || triggers::runGuarded(callable, crash))
        return;
    g_game = nullptr;
    triggers::failure("{} went wrong ({}). The plugin is switched off until the next start.", what, crash.describe());
}

void __fastcall onShowCameras(blur::Cameras* cameras, void* unused, float seconds)
{
    g_showCameras(cameras, unused, seconds);
    carefully("The picture", [&] { g_game->onCameras(*cameras, seconds); });
}

void __fastcall onReadyCar(blur::DrawnCar* car, void* unused)
{
    carefully("A part of the car", [&] { g_game->onReadyCar(car); });
    g_readyCar(car, unused);
}

void __fastcall onNetStep(blur::NetRace* race, void* unused, float seconds)
{
    g_netStep(race, unused, seconds);
    carefully("The network", [&] { g_game->onNetwork(seconds); });
}

bool __fastcall onHearOnce(blur::NetRace* race, void* unused, const blur::NetMessage* message, std::uint32_t kind, const void* from, std::uint32_t sender, void* more)
{
    bool isOurs = false;
    carefully("A message of another player", [&] { isOurs = g_game->onMessage(*message, static_cast<std::uint8_t>(kind), static_cast<std::uint8_t>(sender)); });
    return isOurs || g_hearOnce(race, unused, message, kind, from, sender, more);
}

LRESULT __fastcall onWindowMessage(void* window, void* unused, HWND handle, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (g_game != nullptr)
        g_game->onWindowMessage(handle, message, wParam, lParam);
    return g_windowMessage(window, unused, handle, message, wParam, lParam);
}

/// Something that is inside the plugin's file. See plugin.rc.
std::string_view partOfPlugin(const wchar_t* name, const wchar_t* type)
{
    const HRSRC place = FindResourceW(g_module, name, type);
    const HGLOBAL data = place != nullptr ? LoadResource(g_module, place) : nullptr;
    return data != nullptr ? std::string_view(static_cast<const char*>(LockResource(data)), SizeofResource(g_module, place)) : std::string_view();
}

/// DOOR_OPEN in there is "door open.wav" for everybody else.
BOOL CALLBACK rememberSound(HMODULE, const wchar_t* type, wchar_t* name, LONG_PTR sounds)
{
    std::string file;
    for (const wchar_t* letter = name; *letter != 0; ++letter)
        file += *letter == L'_' ? ' ' : static_cast<char>(std::tolower(static_cast<unsigned char>(*letter)));
    reinterpret_cast<triggers::BuiltIn*>(sounds)->emplace(file + ".wav", partOfPlugin(name, type));
    return TRUE;
}

void start()
{
    wchar_t file[MAX_PATH];
    GetModuleFileNameW(g_module, file, MAX_PATH);
    const std::filesystem::path plugin(file);
    triggers::openLog(std::filesystem::path(plugin).replace_extension(L".log"));
    triggers::info("BlurTriggers {}", TRIGGERS_VERSION);
    if (!triggers::isKnownGame())
        return;
    triggers::BuiltIn sounds;
    EnumResourceNamesW(g_module, L"WAVE", &rememberSound, reinterpret_cast<LONG_PTR>(&sounds));
    const triggers::Files files(plugin, sounds);
    files.createSettings(partOfPlugin(MAKEINTRESOURCEW(ID_SETTINGS), RT_RCDATA));
    g_game = new triggers::Game(files);
    if (MH_Initialize() == MH_OK && triggers::hook(blur::address::kWindowMessage, &onWindowMessage, g_windowMessage)
        && triggers::hook(blur::address::kReadyCar, &onReadyCar, g_readyCar)
        && triggers::hook(blur::address::kNetStep, &onNetStep, g_netStep)
        && triggers::hook(blur::address::kHearOnce, &onHearOnce, g_hearOnce)
        && triggers::hook(blur::address::kShowCameras, &onShowCameras, g_showCameras)) {
        triggers::info("ready");
        return;
    }
    g_game = nullptr;
    triggers::failure("The plugin can't step into the game's functions. It stays off.");
}

void startOnce()
{
    static std::once_flag once;
    std::call_once(once, start);
}

DWORD WINAPI startLater(void*)
{
    startOnce();
    return 0;
}

} // namespace

// For scripts: BlurScriptHook makes Lua functions of these, car.open("Door Left") and so on. Parts are called as in
// BlurTriggers.ini. From any thread. They return 1; 0 when the player's car hasn't got the part, or when there is no car now;
// -1 when there is no such part, or when the rest makes no sense.

/// `action`: "open 65", "slide 0 -0.3 0" or "loosen 65". Empty: as such a part usually opens, or when `amount` is 0, back the way
/// it came. `amount`: 0 is shut, 1 as far as the action goes. `seconds`: 0: as usual. `sound`: null is the usual one. When it
/// slides, one hears it all the way; otherwise when it begins to open, or when it falls shut.
extern "C" __declspec(dllexport) int __cdecl BlurTriggersMove(const char* part, const char* action, float amount, float seconds, const char* sound)
{
    int answer = 0;
    carefully("A script", [&] {
        const std::optional<triggers::PartName> name = triggers::partNamed(part);
        const std::optional<triggers::Action> wanted = *action != 0 ? triggers::actionFrom(action) : triggers::Action{};
        if (!name || !wanted) {
            answer = -1;
            return;
        }
        triggers::Opening how = triggers::usualOpening(*name, *action != 0 ? wanted : std::nullopt);
        if (*action == 0 && amount == 0) // back the way it came
            how.action = {};
        how.seconds = seconds > 0 ? seconds : how.seconds;
        if (sound != nullptr)
            how.sounds = {sound, sound, ""};
        answer = g_game->move(*name, how, amount);
    });
    return answer;
}

/// What the plugin itself does when somebody clicks on such a part, or turns the wheel there by so many notches.
extern "C" __declspec(dllexport) int __cdecl BlurTriggersUse(const char* part, int isWheel, float notches)
{
    int answer = 0;
    carefully("A script", [&] {
        const std::optional<triggers::PartName> name = triggers::partNamed(part);
        answer = name ? g_game->use(*name, isWheel != 0, notches) : -1;
    });
    return answer;
}

/// How far the part is open, and where it is going: 0 to 1.
extern "C" __declspec(dllexport) int __cdecl BlurTriggersPosition(const char* part, float* amount, float* aim)
{
    int answer = 0;
    carefully("A script", [&] {
        const std::optional<triggers::PartName> name = triggers::partNamed(part);
        const auto position = name ? g_game->positionOf(*name) : std::nullopt;
        answer = !name ? -1 : position ? 1 : 0;
        *amount = position ? position->amount : 0;
        *aim = position ? position->aim : 0;
    });
    return answer;
}

/// Plays a clip that the car brings along, "roof.cycle", from where it is up to `amount`: 1 is its end, 0 its beginning. `seconds` for all of it;
/// 0: as long as it is. `sound` is heard for as long as it moves something; null: none. 1; 0 when the car has no such clip.
extern "C" __declspec(dllexport) int __cdecl BlurTriggersAnimate(const char* clip, float amount, float seconds, const char* sound)
{
    int answer = 0;
    carefully("A script", [&] { answer = g_game->animate(clip, amount, seconds, sound != nullptr ? sound : "") ? 1 : 0; });
    return answer;
}

/// How far a clip has been played, and where it is going: 0 to 1.
extern "C" __declspec(dllexport) int __cdecl BlurTriggersAnimation(const char* clip, float* amount, float* aim)
{
    int answer = 0;
    carefully("A script", [&] {
        const auto position = g_game->positionOf(std::string(clip));
        answer = position ? 1 : 0;
        *amount = position ? position->amount : 0;
        *aim = position ? position->aim : 0;
    });
    return answer;
}

/// `sound` is the name of a .wav file. It comes from where the part is.
extern "C" __declspec(dllexport) int __cdecl BlurTriggersSound(const char* sound, const char* part, float volume)
{
    int answer = 0;
    carefully("A script", [&] {
        const std::optional<triggers::PartName> name = triggers::partNamed(part);
        answer = name ? g_game->play(sound, *name, volume) : -1;
    });
    return answer;
}

/// Ultimate ASI Loader calls this right after loading the file.
extern "C" __declspec(dllexport) void InitializeASI() { startOnce(); }

BOOL WINAPI DllMain(HMODULE module, DWORD reason, void*)
{
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        DisableThreadLibraryCalls(module);
        // Nothing big may happen in here. Other loaders only load the file, so a thread starts the
        // plugin if InitializeASI() isn't called.
        if (const HANDLE thread = CreateThread(nullptr, 0, &startLater, nullptr, 0, nullptr))
            CloseHandle(thread);
    }
    return TRUE;
}
