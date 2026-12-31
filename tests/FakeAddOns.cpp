// Plays the part of BlurAddOns.asi for triggers_test: the tree with the files of all add-ons, as far as this plugin asks for it. The add-ons are the
// folders in the folder that Open() names. Car 7 is that of "chiron". (The real tree has tests of its own.)

#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

std::filesystem::path g_addOns; ///< empty: the tree is closed, as in an online session
std::map<std::string, std::filesystem::path> g_mounted;

struct Found {
    std::string place, addOn;
    std::filesystem::path file;
};

std::optional<Found> fileAt(const std::string& place)
{
    std::error_code ignored;
    const std::size_t first = place.find('\\'), second = first == std::string::npos ? first : place.find('\\', first + 1);
    if (g_addOns.empty() || first == std::string::npos)
        return std::nullopt;
    if (second != std::string::npos) {
        const std::string kind = place.substr(0, first), addOn = place.substr(first + 1, second - first - 1), file = (kind == "addons" ? "" : kind + "\\") + place.substr(second + 1);
        if (std::filesystem::is_regular_file(g_addOns / addOn / file, ignored)) {
            const std::size_t end = file.find('\\');
            return Found{end == std::string::npos ? "addons\\" + addOn + "\\" + file : file.substr(0, end) + "\\" + addOn + file.substr(end), addOn, g_addOns / addOn / file};
        }
    }
    const auto base = g_mounted.find(place.substr(0, first));
    return base != g_mounted.end() && std::filesystem::is_regular_file(base->second / place.substr(first + 1), ignored)
        ? std::optional(Found{place, "", base->second / place.substr(first + 1)}) : std::nullopt;
}

int given(std::string_view content, char* buffer, int room)
{
    if (buffer != nullptr)
        std::copy_n(content.data(), std::min<std::size_t>(content.size(), static_cast<std::size_t>(room)), buffer);
    return static_cast<int>(content.size());
}

} // namespace

/// `folder`: that with the add-ons. Null: an online session begins.
extern "C" __declspec(dllexport) void __cdecl Open(const wchar_t* folder) { g_addOns = folder != nullptr ? folder : L""; }

extern "C" __declspec(dllexport) int __cdecl BlurFilesMount(const char* where, const wchar_t* folder)
{
    g_mounted[where] = folder;
    return 1;
}

extern "C" __declspec(dllexport) int __cdecl BlurFilesOfCar(int car, char* name, int room) { return car == 7 && !g_addOns.empty() ? given("chiron", name, room) : -1; }

extern "C" __declspec(dllexport) int __cdecl BlurFilesFind(const char* own, const char* kind, const char* name, char* place, int room)
{
    std::string wanted(name);
    std::ranges::replace(wanted, '/', '\\');
    const std::string first(own), folder = std::string(kind) + "\\";
    if (wanted.find("..") != std::string::npos)
        return -1;
    std::vector<std::string> places;
    if (!first.empty())
        places = {"addons\\" + first + "\\" + folder + wanted, "addons\\" + first + "\\" + wanted};
    if (!wanted.starts_with(folder))
        places.push_back(folder + wanted);
    places.insert(places.end(), {wanted, "addons\\" + wanted});
    for (const std::string& one : places)
        if (const std::optional<Found> found = fileAt(one))
            return given(found->place, place, room);
    return -1;
}

extern "C" __declspec(dllexport) int __cdecl BlurFilesRead(const char* place, char* buffer, int room)
{
    const std::optional<Found> found = fileAt(place);
    std::ifstream file(found ? found->file : std::filesystem::path(), std::ios::binary);
    return found ? given(std::string(std::istreambuf_iterator<char>(file), {}), buffer, room) : -1;
}

/// Only what whyNot() asks for: whether there is an add-on, and who has a file of this kind.
extern "C" __declspec(dllexport) int __cdecl BlurFilesList(const char* folder, char* places, int room)
{
    std::string all, wanted(folder);
    std::ranges::replace(wanted, '/', '\\');
    std::error_code ignored;
    if (!g_addOns.empty())
        for (const auto& entry : std::filesystem::recursive_directory_iterator(g_addOns, ignored))
            if (entry.is_regular_file(ignored))
                for (const std::string& whole = "addons\\" + entry.path().lexically_relative(g_addOns).string(); const std::string& place : {whole, fileAt(whole)->place})
                    if ((wanted.empty() || place.starts_with(wanted + "\\")) && all.find(place + "\n") == std::string::npos)
                        all += place + "\n";
    return given(all, places, room);
}
