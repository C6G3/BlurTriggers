#pragma once
// Runs a function of a Lua script, with the help of another plugin: BlurScriptHook (0.10 or newer).

#include "Triggers.hpp"

#include <cstdint>
#include <string>

namespace triggers {

struct Click {
    std::uint32_t car;    ///< its number. The script can be one that an add-on car brings along
    std::string script;   ///< the name of the file
    std::string function; ///< in there
    std::string part;     ///< "Door Left", or nothing
    Event event;
    float amount;         ///< how far the wheel was turned, less than 0 towards the player; 1 for a click, and 0 when it comes up again
    std::string trigger;  ///< its name
};

/// False when there is no plugin that could do it. When there is no such script or function, the log will say so.
bool runScript(const Click& click);

} // namespace triggers
