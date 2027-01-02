#pragma once
// Every place in Blur.exe that the plugin touches. Blur.exe is always loaded at 0x00400000, so these addresses never move.
// They belong to one build of the game: GameCheck.cpp compares the code at each of them before the plugin changes anything.

#include <cstdint>

namespace blur::address {

/// The cameras, once per picture: afterwards every camera is where the picture is taken from (cameras in ECX, seconds).
inline constexpr std::uintptr_t kShowCameras = 0x00409710;

/// The car behind the number that a camera keeps (pointer to the number, cdecl), or null.
inline constexpr std::uintptr_t kVehicle = 0x00410080;

/// Here stands the address of the object that has the race in it, see ownVehicle(). It knows how fast time goes there, too: the slow motion
/// after a wreck is less than 1.
inline constexpr std::uintptr_t kClock = 0x011AA04C;
inline constexpr std::uintptr_t kSpeedInClock = 0xCB0;

/// Here stands the address of the list of all drivers, see driverOf().
inline constexpr std::uintptr_t kDrivers = 0x01132CD4;

/// The list of all cars, and a function that finds one by its number (list in ECX), or null.
inline constexpr std::uintptr_t kCarList = 0x01222130;
inline constexpr std::uintptr_t kFindCar = 0x004809E0;

/// Gets a drawn car ready for the next picture (drawn car in ECX). Here the game itself loosens and fastens parts.
inline constexpr std::uintptr_t kReadyCar = 0x006FEBD0;

/// Lets a part swing between two angles, by the game's physics (part in ECX, radians, radians), and fastens it again (part
/// in ECX). The makers used both for doors that open in their films. Nothing happens to a part without a hinge.
inline constexpr std::uintptr_t kLetSwing = 0x00711540;
inline constexpr std::uintptr_t kFasten = 0x007115D0;

/// Draws a part, or leaves it out (part in ECX, whether, 0).
inline constexpr std::uintptr_t kShowPart = 0x00709660;

/// What Windows tells the game's window (window in ECX, handle, message, two numbers).
inline constexpr std::uintptr_t kWindowMessage = 0x0084AE70;

/// The rules of a race, with its grid; and the network: whether it runs, and where the objects of it are: all of it, its session, and its halves
/// for races and for parties.
inline constexpr std::uintptr_t kRules = 0x0111EDBC;
inline constexpr std::uintptr_t kNetRunning = 0x011B4528;
inline constexpr std::uintptr_t kNetwork = 0x011B452C;
inline constexpr std::uintptr_t kNetSession = 0x011B4530;
inline constexpr std::uintptr_t kNetRace = 0x011B4550;
inline constexpr std::uintptr_t kNetParty = 0x011B4554;

/// Once per picture, between receiving and sending (the network's half for races in ECX, seconds).
inline constexpr std::uintptr_t kNetStep = 0x00B3EAF0;

/// Sends a message once to a player (player in ECX, message, for the party or for the race, network). It says whether he is connected.
inline constexpr std::uintptr_t kSendOnce = 0x00B42320;

/// Such a message has come from another PC (the network's half for races in ECX, message, its kind, from where, the sender's number, another
/// thing). It says whether anybody knew what to do with it. The game's kinds are below 0x22, and with others it does nothing.
inline constexpr std::uintptr_t kHearOnce = 0x00B33E00;

/// Here stands the address of the object that shows the pictures, null until the game has started. It keeps the game's
/// IDirect3DDevice9.
inline constexpr std::uintptr_t kDisplay = 0x01143798;
inline constexpr std::uintptr_t kDeviceInDisplay = 0xC60;

} // namespace blur::address
