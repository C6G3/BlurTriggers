// Tries everything that works without the game: the parts and how they open, clips, which trigger the pointer is at, the pointer
// itself, the settings and the sounds. With a folder, triggers_test [folder] also reads every .cycle in there.

#include "AddOn.hpp"
#include "Car.hpp"
#include "Clip.hpp"
#include "Input.hpp"
#include "Parts.hpp"
#include "Settings.hpp"
#include "Shared.hpp"
#include "Together.hpp"
#include "Triggers.hpp"
#include "WavSounds.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <tuple>

using namespace triggers;

namespace {

int g_failed = 0;

void check(bool good, const char* what)
{
    std::printf("%s  %s\n", good ? "ok    " : "WRONG ", what);
    if (!good)
        ++g_failed;
}

bool alike(float a, float b, float slack = 1e-3f) { return std::abs(a - b) <= slack; }
bool alike(const Vec3& a, const Vec3& b, float slack = 1e-3f) { return length(a - b) <= slack; }

PartName named(const char* text) { return partNamed(text).value_or(PartName{}); }

/// Settings out of one file.
Settings fromJson(const std::string& text, const settings::Complain& complain) { return settingsFrom({{"test.json", text}}, complain); }

std::string contentOf(const std::filesystem::path& file)
{
    std::ifstream stream(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), {}};
}

void names()
{
    check(named("Door Left") == PartName{kDoor, 5} && named("e_door_left") == PartName{kDoor, 5}, "a part has the game's name or a plain one");
    check(named("wing backleft") == PartName{12, 3} && named("Bonnet") == PartName{kBonnet, 0}, "small letters are fine, and a part without a side");
    check(!partNamed("Door Upwards") && !partNamed("Sunroof") && !partNamed(""), "what isn't a part is none");
    check(nameOf({kDoor, 6}) == "Door Right" && partNamed(nameOf({22, 1})) == PartName{22, 1}, "a name leads back to its part");
    const std::vector<PartName> doors = otherNames({kDoor, 5});
    check(doors.size() == 2 && doors[1] == PartName{kDoor, 1}, "some cars say \"front left\" where others say \"left\"");
}

/// Where a point of a part is when the part is open.
Vec3 opened(const char* part, const Box& box, const std::optional<Line>& ofGame, float degrees, const Vec3& point)
{
    return Way{usualHinge(named(part), box, ofGame), degrees, {}}.moved(point, 1);
}

void hinges()
{
    // The left door of the Dodge Challenger, with the hinge the game has for it.
    const Box left{{-0.95f, -0.11f, -0.61f}, {-0.73f, 0.72f, 0.80f}};
    const Line ofGame{{-0.933f, 0.44f, 0.79f}, {-0.2f, 0.8f, 0}};
    const Vec3 end{-0.95f, 0.3f, -0.6f};
    const Vec3 open = opened("Door Left", left, ofGame, 65, end);
    check(open.x < -1.9f && alike(open.y, end.y), "a left door opens to the left, and doesn't droop");
    check(opened("Door Left", left, std::nullopt, 65, end).x < -1.9f, "... also when the game has no hinge for it");
    const Box right{{0.73f, -0.11f, -0.61f}, {0.95f, 0.72f, 0.80f}};
    check(opened("Door Right", right, Line{{0.92f, 0.44f, 0.79f}, {-0.2f, -0.8f, 0.6f}}, 65, {0.95f, 0.3f, -0.6f}).x > 1.9f, "a right door opens to the right");
    const Vec3 front{-0.94f, 0.3f, 0.79f};
    for (const std::optional<Line>& hinge : {std::optional(ofGame), std::optional<Line>(), std::optional(Line{{-1.2f, 0.4f, 0.55f}, {-0.2f, 0.8f, 0}})})
        check(length(opened("Door Left", left, hinge, 65, front) - front) < 0.05f, "... and its front edge stays at the body, also when the game's hinge is somewhere else");

    // The rat rod's doors hang at the back.
    const Box rat{{-0.79f, -0.25f, -0.80f}, {-0.50f, 0.88f, 0.12f}};
    const Line atTheBack{{-0.89f, 0.49f, -0.92f}, {-0.2f, -0.8f, 0}};
    check(opened("Door Left", rat, atTheBack, 65, {-0.7f, 0.3f, 0.1f}).x < -1.4f, "a door that hangs at the back opens at the front");
    check(usualPoint(named("Door Left"), rat, atTheBack).z > -0.2f && usualPoint(named("Door Left"), left, ofGame).z < -0.2f, "the point is where the handle is");
    const Vec3 inside = usualPoint(named("Door Left"), left, ofGame, true);
    check(inside.x > -0.9f && inside.z > 0 && inside.y > 0.3f, "... and another one is inside, ahead of the seat");

    const Box bonnet{{-0.7f, 0.35f, 0.70f}, {0.7f, 0.63f, 1.94f}};
    check(opened("Bonnet", bonnet, std::nullopt, 55, {0, 0.4f, 1.9f}).y > 1.2f, "a bonnet goes up at the front");
    const Line corvette{{0, 0.36f, 1.93f}, {1, 0, 0}};
    check(opened("Bonnet", bonnet, corvette, 55, {0, 0.6f, 0.75f}).y > 1.2f, "a Corvette's goes up at the back");
    const Box boot{{-0.7f, 0.4f, -2.3f}, {0.7f, 0.85f, -1.6f}};
    check(opened("Boot", boot, std::nullopt, 60, {0, 0.5f, -2.25f}).y > 1.0f, "a boot goes up at the back");

    const Box mirror{{-1.1f, 0.55f, 0.35f}, {-0.8f, 0.7f, 0.55f}};
    const Vec3 folded = opened("Mirror Left", mirror, std::nullopt, 60, {-1.1f, 0.6f, 0.45f});
    check(folded.x > -1.05f && folded.z < 0.3f, "a mirror folds back, towards the window");

    // Two paddles behind a steering wheel that leans to the front by 19 degrees.
    const auto pulled = [](const char* part, const Box& box, const Vec3& point) { return Way{usualHinge(named(part), box, std::nullopt, 19), 10, {}}.moved(point, 1) - point; };
    const Box paddle{{-0.29f, 0.35f, 0.56f}, {-0.25f, 0.46f, 0.60f}}, leftPaddle{{-0.53f, 0.35f, 0.56f}, {-0.49f, 0.46f, 0.60f}};
    const Vec3 outer = pulled("PaddleShift Right", paddle, {-0.25f, 0.405f, 0.58f}), inner = pulled("PaddleShift Right", paddle, {-0.29f, 0.405f, 0.58f});
    check(outer.z < -0.013f && inner.z < -0.007f && outer.z < inner.z, "the driver pulls a paddle to him, and its outer edge the furthest");
    check(outer.y > 0.004f && std::abs(outer.x) < 0.003f, "... along the steering column");
    const Vec3 other = pulled("PaddleShift Left", leftPaddle, {-0.53f, 0.405f, 0.58f});
    check(alike(other.z, outer.z) && alike(other.y, outer.y) && alike(other.x, -outer.x), "... and the left one in the same way");

    const Way window{std::nullopt, 0, {0, -0.3f, 0}};
    check(alike(window.moved(Vec3{1, 2, 3}, 0.5f), {1, 1.85f, 3}), "a part slides in a straight line");
}

/// A side window goes down into its door, and doesn't come out of the trim there.
void windows()
{
    // The one of the Chiron on the right: 29 cm high, and its top is 19 cm further in than its lower edge.
    const Box right{{0.644f, 0.460f, -0.380f}, {0.831f, 0.748f, 0.824f}}, left{{-0.831f, 0.460f, -0.380f}, {-0.644f, 0.748f, 0.824f}};
    const Way way = wayIntoTheDoor(named("Window FrontRight"), right);
    const Vec3 edge{0.831f, 0.460f, 0.2f}, top{0.644f, 0.748f, 0.2f};
    check(alike(way.moved(edge, 0), edge) && alike(way.moved(top, 0), top), "shut it is where it was");
    const Vec3 lowered = way.moved(edge, 1), upper = way.moved(top, 1);
    check(upper.y < edge.y && upper.y > edge.y - 0.03f && std::abs(upper.x - lowered.x) < 0.03f, "open it is in the door up to its top, and stands upright");
    check(std::abs(upper.x - edge.x) < 0.03f && alike(lowered.z, edge.z), "... right below the slot it came through");
    bool staysInTheSlot = true;
    for (float amount = 0.1f; amount < 1; amount += 0.1f) {
        const Vec3 below = way.moved(edge, amount), above = way.moved(top, amount);
        const float share = (edge.y - below.y) / (above.y - below.y);
        staysInTheSlot = staysInTheSlot && share > 0 && share < 1 && std::abs(below.x + (above.x - below.x) * share - edge.x) < 0.04f;
    }
    check(staysInTheSlot, "... and on its way it goes through that slot all the time");
    const Way other = wayIntoTheDoor(named("Window Left"), left);
    for (const float amount : {0.5f, 1.0f}) {
        const Vec3 one = way.moved(top, amount), opposite = other.moved(Vec3{-top.x, top.y, top.z}, amount);
        check(alike(one.x, -opposite.x) && alike(one.y, opposite.y), "the left one does the same on its side");
    }
    const Way upright = wayIntoTheDoor(named("Window Left"), {{-0.8f, 0.4f, 0}, {-0.8f, 0.8f, 1}});
    check(alike(upright.moved(Vec3{-0.8f, 0.8f, 0}, 1), {-0.8f, 0.4f, 0}), "glass that stands upright goes straight down");
    check(usualOpening(named("Window Left")).action.kind == Action::Kind::Lower && usualOpening(named("Window BackRight")).action.kind == Action::Kind::Lower
              && usualOpening(named("Window Front")).action.kind == Action::Kind::Slide,
          "that is for the windows in the doors");
    check(usualOpening(named("Window Left"), actionFrom("slide 0 -0.3 0")).sounds.move == "window.wav" && usualOpening(named("Window Left"), actionFrom("open 20")).sounds.open == "click.wav",
          "a script can still move one in its own way");
}

void motion()
{
    Motion motion;
    check(motion.isAtRest() && motion.amount() == 0, "a part is shut at first");
    motion.moveTo(1);
    float furthest = 0;
    for (int i = 0; i < 24; ++i) {
        motion.update(1.0f / 60, 0.8f);
        furthest = std::max(furthest, motion.amount());
    }
    check(motion.amount() > 0.5f && motion.amount() < 1, "after 0.4 of 0.8 seconds it is more than half open");
    for (int i = 0; i < 120; ++i) {
        motion.update(1.0f / 60, 0.8f);
        furthest = std::max(furthest, motion.amount());
    }
    check(motion.isAtRest() && motion.amount() == 1 && furthest > 1.005f && furthest < 1.05f, "it goes a little too far, comes back and rests");
    motion.moveTo(0);
    for (int i = 0; i < 24; ++i)
        motion.update(1.0f / 60, 0.8f);
    check(motion.amount() > 0.5f && motion.amount() < 0.9f, "it falls shut: slowly at first");
    float least = 1, bounce = 0;
    for (int i = 0; i < 60; ++i) {
        motion.update(1.0f / 60, 0.8f);
        if (least == 0)
            bounce = std::max(bounce, motion.amount());
        least = std::min(least, motion.amount());
    }
    check(motion.isAtRest() && motion.amount() == 0 && least >= 0 && bounce < 0.03f, "... and shut it is shut, after a tiny bounce");

    Motion window;
    window.moveTo(1);
    for (int i = 0; i < 48; ++i)
        window.update(1.0f / 60, 1.6f, Motion::Drive::Motor);
    check(alike(window.amount(), 0.5f, 0.01f), "a motor takes a window half the way in half the time");
    for (int i = 0; i < 49; ++i)
        window.update(1.0f / 60, 1.6f, Motion::Drive::Motor);
    check(window.isAtRest() && window.amount() == 1, "... and stops at its end");

    Motion slow, fast;
    slow.moveTo(1);
    fast.moveTo(1);
    for (int i = 0; i < 7; ++i)
        slow.update(1.0f / 14, 0.8f);
    for (int i = 0; i < 60; ++i)
        fast.update(1.0f / 120, 0.8f);
    check(alike(slow.amount(), fast.amount(), 0.01f), "14 or 120 pictures per second make no difference");
    fast.moveTo(7);
    check(fast.aim() == 1, "nothing opens further than it can");
}

void picking()
{
    Picture picture;
    picture.camera.place = {-5, 1, 0}; // to the left of the car, looking at it
    picture.camera.axes = {{0, 0, -1}, {0, 1, 0}, {1, 0, 0}};
    picture.fieldOfView = 65 * kRadians;
    const Vec3 door{-0.9f, 0.3f, -0.2f};
    const std::optional<Picture::Pixel> pixel = picture.pixelOf(door);
    check(pixel && pixel->x > 960 && pixel->y > 540, "what is lower and to the right is there on the screen");
    const Vec3 through = picture.through(*pixel);
    check(alike(normalized(door - picture.camera.place, {}), through), "a pixel leads back to the place");
    check(!picture.pixelOf({-9, 1, 0}), "what is behind the camera isn't on the screen");

    std::vector<Handle> handles(3);
    handles[0] = {true, door};
    handles[1] = {false, {0.9f, 0.3f, -0.2f}}; // the other door, behind this one
    handles[2] = {true, {-0.7f, 0.5f, 1.5f}};
    check(handleAt(handles, picture, *pixel, -1) == 0, "the pointer is at the door on this side");
    handles[0].isInSight = false;
    check(handleAt(handles, picture, *picture.pixelOf(handles[1].place), -1) == -1, "one can't reach what isn't in sight");
    handles[0].isInSight = true;
    check(handleAt(handles, picture, {200, 200}, -1) == -1, "far away from everything there is nothing");
    std::vector<Handle> close(2);
    close[0] = {true, picture.camera.place + Vec3{0.4f, 0, 0.05f}}; // at arm's length
    close[1] = {true, picture.camera.place + Vec3{0.4f, 0, 0.6f}};  // beside the picture, but with the pointer in its reach
    const Picture::Pixel middle = *picture.pixelOf(close[0].place);
    check(handleAt(close, picture, middle, -1) == 0 && handleAt(close, picture, {middle.x + 450, middle.y}, -1) == -1, "what is close doesn't fill the screen");
    check(!picture.pixelOf(close[1].place) || handleAt({close[1]}, picture, {1, 540}, -1) == -1, "... and what is beside the picture can't be used");
    const std::optional<Picture::Pixel> beside = picture.pixelOf(door + Vec3{0, 0.4f, 0});
    check(handleAt(handles, picture, *beside, -1) == -1 && handleAt(handles, picture, *beside, 0) == 0, "a bubble that is there stays a little longer");
}

void sight()
{
    const Box cabin = cabinFrom({{-0.95f, -0.11f, -0.61f}, {-0.73f, 0.72f, 0.80f}}, 0.97f);
    const auto sees = [&](const char* part, const Vec3& point, const Vec3& camera) { return !isHidden(named(part), point, camera, cabin); };
    const Vec3 door{-0.93f, 0.3f, -0.3f}, bonnet{0, 0.45f, 1.7f}, boot{0, 0.6f, -2.1f};
    const Vec3 behind{0, 1.3f, -4.9f}, before{0, 1.2f, 5}, right{5, 1, 0}, left{-5, 1, 0}, above{0, 6, 0};
    check(sees("Bonnet", bonnet, before) && sees("Bonnet", bonnet, right) && sees("Bonnet", bonnet, left) && !sees("Bonnet", bonnet, behind), "a bonnet is seen from the front and the sides, not from behind");
    check(sees("Boot", boot, behind) && sees("Boot", boot, right) && sees("Boot", boot, left) && !sees("Boot", boot, before), "a boot is seen from behind and the sides, not from the front");
    check(sees("Door Left", door, left) && !sees("Door Left", door, right) && !sees("Door Left", door, behind) && sees("Door Left", door, {-3, 1.2f, -4}), "a left door is seen from the left, also from the back at an angle");
    check(sees("Bonnet", bonnet, above) && sees("Boot", boot, above) && !sees("Door Left", {-0.93f, 0.3f, 0}, {4, 6, 0}), "from above one sees both lids");
    check(isInReachFromInside(named("Door Left")) && !isInReachFromInside(named("Boot")), "from the seats one reaches a door, but no boot");
    check(isInCabin({-0.4f, 0.8f, 0.2f}) && !isInCabin({0, 1.3f, -5}), "the driver sits in the cabin, the camera behind the car doesn't");
    check(!sees("Bonnet", bonnet, {0, 3, -9}) && !sees("Boot", boot, {0, 3, 9}), "a lid is hidden from the far end also from high above it");
    check(onFarSide(named("Mirror Right"), {0.95f, 0.5f, 0.7f}, {-3, 1, 0}) && !onFarSide(named("Door Left"), door, {0, 1.2f, -4}),
          "a mirror on the far side is behind the car; from straight behind nothing is on the far side");
    const Box panel{{-0.5f, -0.5f, -0.5f}, {0.5f, 0.5f, 0.5f}};
    check(crossesPanel({-2, 0, 0}, {2, 0, 0}, panel) && !crossesPanel({2, 0, 0}, {0.6f, 0, 0}, panel), "a panel hides what is behind it, and nothing in front of it");
    check(!crossesPanel({2, 0, 0}, {0.48f, 0, 0}, panel), "a point just under the surface is still seen from that side");
}

void pointer()
{
    const Pointer::Settings settings;
    const Picture picture;
    Pointer pointer;
    check(!pointer.isAwake() && pointer.shown() == 0, "without a movement there is no pointer");
    pointer.update(settings, picture, 100, 50, false, 0.016f);
    const Picture::Pixel place = pointer.pixel(picture);
    check(pointer.isAwake() && alike(place.x, 1060, 0.1f) && alike(place.y, 590, 0.1f), "it wakes up, and goes as far as the mouse");
    for (int i = 0; i < 220; ++i)
        pointer.update(settings, picture, 0, 0, false, 0.016f);
    check(!pointer.isAwake() && pointer.shown() == 0, "three seconds later it is gone");
    pointer.update(settings, picture, 0, 1, true, 0.016f);
    for (int i = 0; i < 220; ++i)
        pointer.update(settings, picture, 0, 0, true, 0.016f);
    check(pointer.isAwake(), "at a trigger it stays longer");
    for (int i = 0; i < 100; ++i)
        pointer.update(settings, picture, -500, 0, false, 0.016f);
    check(pointer.pixel(picture).x == 0, "it can't leave the screen");
    Pointer::Settings always;
    always.hideAfter = 0;
    for (int i = 0; i < 1000; ++i)
        pointer.update(always, picture, 0, 0, false, 0.016f);
    check(pointer.isAwake() && pointer.shown() == 1 && !pointer.isInUse(), "whoever wants it to stay always has it, but not the dots");
}

void readingSettings()
{
    std::vector<std::string> complaints;
    const auto complain = [&](const std::string& complaint) { complaints.push_back(complaint); };
    const Settings read = fromJson(R"json({
        "pointer": { "hide_after": 5, "speed": "fast", "dots": false }, // a comment
        "something else": { "a": 1 }, "cars": { "steering_wheel": false }, "trace": true,
        "triggers": { "My knob": {
            "point": [-0.3, 0.5, 0.6], "text": "Loud | Quiet", "script": "radio.lua", "function": "volume()", "button": ["Wheel", "left"],
            "bubble": { "colour": "#FF8000", "size": 0.5 }, "cars": ["Chiron", 77], "key": "E", "view": "inside", "volume": 3 } }
    })json", complain);
    check(read.pointer.hideAfter == 5 && read.pointer.speed == 1 && complaints.size() == 3 && complaints[0].starts_with("test.json, line 2, pointer.speed: "), "what makes no sense is left out and said");
    check(!read.dots && !read.steeringWheel && read.trace && read.staysAwake == 60, "what makes sense counts");
    check(read.triggers.size() == 1, "a trigger of one's own");
    const Trigger& knob = read.triggers.at(0);
    check(knob.name == "My knob" && !knob.part && knob.point == Vec3{-0.3f, 0.5f, 0.6f}, "... that sits in the car");
    check(knob.script == "radio.lua" && knob.function == "volume", "... and runs a function of a script");
    check(knob.buttons == std::vector{Event::Wheel, Event::Left} && !knob.listensTo(Event::Right) && knob.listensTo(Event::Key) && knob.key == 'E', "... with the wheel, a click and a key");
    check(knob.size == 0.5f && knob.distance == 1.5f && knob.reach == 0.06f, "... small, and only for those who are close to it");
    check(knob.colour == 0xFF8000 && knob.view == Trigger::View::Inside && knob.cars == std::vector<std::string>{"chiron", "77"}, "... with a colour, and only in two cars");
    check(knob.textShut == "Loud" && knob.textOpen == "Quiet", "... and says two things");

    complaints.clear();
    const Settings good = fromJson(R"({ "triggers": { "Boot": { "part": "Boot", "function": "open" },
                                        "Horn": { "part": "SteeringWheel", "script": "horn.lua", "function": "horn", "button": "right" } } })", complain);
    const Trigger &boot = good.triggers.at(0), &horn = good.triggers.at(1);
    check(complaints.empty() && boot.opensPart() && boot.textShut == "Boot" && boot.listensTo(Event::Left) && boot.listensTo(Event::Wheel), "the function that is built in opens a part, also with the wheel");
    check(!horn.opensPart() && horn.buttons == std::vector{Event::Right} && horn.reach == 0.06f, "... one of a script hears what it wants to");
    for (const char* bad : {R"("part": "Boot")", R"("part": "Boot", "function": "explode")", R"("function": "open")", R"("part": "SteeringWheel", "function": "open")",
                            R"("part": "Trunk", "script": "a.lua", "function": "b")", R"("part": "Boot", "function": "open", "button": "thumb")",
                            R"("part": "Boot", "function": "open", "speed": 3)", R"("part": "Boot", "function": "open", "more": { "Close": {} })",
                            R"("part": "Boot", "function": "open", "point": [1, 2])"}) {
        complaints.clear();
        fromJson(std::format("{{ \"triggers\": {{ \"Bad\": {{ {} }} }} }}", bad), complain);
        check(complaints.size() == 1, complaints.empty() ? bad : complaints.front().c_str());
    }
    complaints.clear();
    check(fromJson("{ \"triggers\": { ", complain).triggers.empty() && complaints.size() == 1, "... and a file that nobody can read");
    check(actionFrom("loosen 70")->kind == Action::Kind::Loosen && actionFrom("slide 0 -0.3 0")->slide == Vec3{0, -0.3f, 0}, "what scripts can do with a part");
    check(!actionFrom("open wide") && !actionFrom("slide 1 2") && !actionFrom("explode") && !actionFrom("") && !actionFrom("open 700"), "... and what they can't");

    complaints.clear();
    const std::string text = contentOf(FIRST_SETTINGS);
    const Settings first = fromJson(text, complain);
    check(complaints.empty() && first.triggers.size() == 8 && first.dots && first.volume > 0 && first.staysAwake == 60 && first.pointer.hideAfter == 3, "the settings as they are at first are all understood");
    bool complete = true;
    for (const Trigger& trigger : first.triggers) {
        const Opening how = usualOpening(trigger.part.value_or(PartName{}));
        complete = complete && trigger.opensPart() && trigger.size == 1 && trigger.textShut != trigger.textOpen && trigger.listensTo(Event::Left) && trigger.listensTo(Event::Wheel);
        for (const std::string& sound : {how.sounds.open, how.sounds.close, how.sounds.move})
            complete = complete && (sound.empty() || std::filesystem::exists(std::filesystem::path(SOUNDS) / sound));
        complete = complete && (!how.sounds.move.empty() || (!how.sounds.open.empty() && !how.sounds.close.empty()));
    }
    check(complete, "... and every trigger opens something that one hears");
    check(first.triggers.at(6).reach < 0.2f && first.triggers.at(0).reach == 0.35f, "... mirrors only when the pointer is close to them");
    check(usualOpening(named("Wing BackLeft"), actionFrom("slide 0 0.16 0")).sounds.move == "small motor.wav" && usualOpening(named("Door Left"), actionFrom("open 40")).sounds.open == "door open.wav",
          "what slides has a motor, a door sounds like a door");
}

/// What several triggers have in common stands once, in a group around them.
void groups()
{
    std::vector<std::string> complaints;
    const auto complain = [&](const std::string& complaint) { complaints.push_back(complaint); };
    const std::string usual = R"({ "triggers": { "Door": { "part": "Door Left", "text": "Open | Close", "function": "open", "reach": 0.6 } } })";
    const Settings read = settingsFrom({{"usual", usual}, {"car", R"({
        "groups": { "Steering wheel": { "part": "SteeringWheel", "view": "inside", "reach": 0.01, "script": "dash.lua", "bubble": { "colour": "FF0000", "size": 0.4 } } },
        "triggers": {
            "Mute": { "group": "Steering wheel", "point": { "inside": [0, 1, 2] }, "function": "mute" },
            "Before": { "group": "steering wheel", "bubble": { "size": 0.2 }, "function": "before", "reach": 0.02 },
            "door": { "point": { "outside": [1, 2, 3] }, "reach": 0.4 }
        }
    })"}}, complain);
    check(complaints.empty() && read.triggers.size() == 3, "a group is no trigger itself");
    const auto& [door, mute, before] = std::tie(read.triggers.at(0), read.triggers.at(1), read.triggers.at(2));
    check(door.opensPart() && door.textOpen == "Close" && door.reach == 0.4f && door.point == Vec3{1, 2, 3}, "the file of a car changes only what it says");
    check(mute.name == "Mute" && mute.part == named("SteeringWheel") && mute.view == Trigger::View::Inside && mute.reach == 0.01f && mute.script == "dash.lua" && mute.function == "mute"
              && mute.pointInside == Vec3{0, 1, 2} && !mute.point && mute.colour == 0xFF0000 && mute.size == 0.4f, "a trigger has all that its group has");
    check(before.size == 0.2f && before.colour == 0xFF0000 && before.reach == 0.02f && before.script == "dash.lua" && before.function == "before", "... and what it says itself comes first");
    fromJson(R"({ "triggers": { "Door": { "part": "Boot", "function": "open" }, "door": { "part": "Bonnet", "function": "open" } } })", complain);
    check(complaints.size() == 1, complaints.empty() ? "two with the same name" : complaints.front().c_str());
    complaints.clear();
    const Settings alone = fromJson(R"({ "groups": { "Knobs": { "reach": 0.02 } }, "triggers": { "Door": { "group": "Knob", "part": "Boot", "function": "open" } } })", complain);
    check(complaints.size() == 1 && complaints.front().find("there is no group \"Knob\"") != std::string::npos && alone.triggers.size() == 1,
          complaints.empty() ? "a group that isn't there" : complaints.front().c_str());
    complaints.clear();
    fromJson(R"({ "triggers": { "Door": { "part": "Boot", "function": "open", "triggers": {} } } })", complain);
    check(complaints.size() == 1, complaints.empty() ? "a trigger has no triggers in it" : complaints.front().c_str());
}

/// What one holds, and lets go of.
void holding()
{
    std::vector<std::string> complaints;
    const auto complain = [&](const std::string& complaint) { complaints.push_back(complaint); };
    const Settings read = fromJson(R"json({ "triggers": {
        "Horn": { "part": "SteeringWheel", "script": "buttons.lua", "function": "horn_on", "release": "horn_off()" },
        "Two": { "script": "buttons.lua", "function": "a", "button": "wheel", "more": { "B": { "button": "middle", "release": "c" } } }
    } })json", complain);
    const Trigger &horn = read.triggers.at(0), &two = read.triggers.at(1);
    check(complaints.empty() && horn.function == "horn_on" && horn.release == "horn_off", "a function for when the button comes up again");
    check(two.release.empty() && two.more.size() == 1 && two.more[0].function == "a" && two.more[0].release == "c" && two.more[0].textShut == "B", "... for the second command alone");
    for (const char* bad : {R"("part": "Boot", "function": "open", "release": "b")", R"("script": "a.lua", "function": "a", "release": "b", "button": ["right", "wheel"])"}) {
        complaints.clear();
        fromJson(std::format("{{ \"triggers\": {{ \"Bad\": {{ {} }} }} }}", bad), complain);
        check(complaints.size() == 1, complaints.empty() ? bad : complaints.front().c_str());
    }

    using Codes = std::vector<int>;
    constexpr LPARAM kAgain = LPARAM{KF_REPEAT} << 16; // the key has been down before
    Input input;
    input.hear(WM_KEYDOWN, 'E', 0);
    input.hear(WM_KEYDOWN, 'E', kAgain);
    Input::News news = input.take();
    check(news.keys == Codes{'E'} && news.held == Codes{'E'} && news.cameUp.empty(), "a key is pressed once, however long it is down");
    news = input.take();
    check(news.keys.empty() && news.held == Codes{'E'}, "... and it stays down");
    input.hear(WM_KEYUP, 'E', 0);
    news = input.take();
    check(news.cameUp == Codes{'E'} && news.held.empty() && input.take().cameUp.empty(), "... until it comes up, once");
    input.hear(WM_KEYDOWN, 'F', 0);
    input.hear(WM_KEYUP, 'F', 0);
    news = input.take();
    check(news.keys == Codes{'F'} && news.cameUp == Codes{'F'} && news.held.empty(), "a short one comes and goes within one picture");
    input.hear(WM_KEYDOWN, 'E', 0);
    input.hear(WM_KILLFOCUS, 0, 0);
    news = input.take();
    check(news.cameUp == Codes{'E'} && news.held.empty(), "when another window is in front, nothing is down any more");
    input.hear(WM_KEYUP, 'E', 0);
    check(input.take().cameUp.empty(), "... and nothing comes up twice");
}

/// The files next to the plugin, and those of an add-on. `folder` is for this alone.
void files(const std::filesystem::path& folder)
{
    const auto write = [&](const char* file, const char* text) {
        std::filesystem::create_directories((folder / file).parent_path());
        std::ofstream(folder / file, std::ios::binary) << text;
    };
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    Files own(folder / "BlurTriggers.asi", {{"door open.wav", "usual"}, {"door close.wav", "usual"}});
    const std::string first = R"({ "triggers": { "Door": { "part": "Door Left", "reach": 0.6, "function": "open" } } })";
    own.createSettings(first);
    own.createSettings(R"({ "triggers": { "Door": { "reach": 0.1 } } })");
    const auto doorOf = [&](const std::vector<std::string>& names, OfAddOn ofAddOn) { return own.load(names, std::move(ofAddOn)).triggers.at(0); };
    check(doorOf({}, {}).reach == 0.6f, "the settings are written once, and then they are the player's");
    check(own.sound("Door open.wav") == "usual" && !own.sound("trumpet.wav") && !own.sound(""), "the usual sounds are inside the plugin");

    // An add-on car that brings its own.
    const auto ofAddOn = [](const std::string& file) -> std::optional<std::string> {
        if (file == "BlurTriggers.json")
            return R"({ "triggers": { "door": { "reach": 0.4, "bubble": { "size": 2 } }, "Wing": { "part": "Wing BackLeft", "script": "chiron.lua", "function": "wing" } } })";
        return file == "audio\\door open.wav" || file == "trigger sounds\\boot open.wav" ? std::optional("of the add-on") : std::nullopt;
    };
    const Settings chiron = own.load({"chiron"}, ofAddOn);
    check(chiron.triggers.size() == 2 && chiron.triggers.at(0).reach == 0.4f && chiron.triggers.at(0).part, "what an add-on car says counts instead of the usual, and the rest stays");
    check(own.sound("door open.wav") == "of the add-on" && own.sound("boot open.wav") == "of the add-on" && own.sound("door close.wav") == "usual", "... and so do its sounds, also in the folder they had at first");
    check(doorOf({"bmw"}, [](const std::string&) { return std::optional<std::string>(); }).reach == 0.6f && own.sound("door open.wav") == "usual", "an add-on that says nothing is like every other car");

    // What the player has changed.
    write("BlurTriggers\\door close.wav", "of the player");
    check(own.sound("door close.wav") == "of the player" && own.sound("door open.wav") == "usual", "a sound of the player takes the place of the usual one");
    check(!own.sound("..\\BlurTriggers.json") && !own.sound("C:\\Windows\\Media\\ding.wav"), "no name leads out of there");
    write("BlurTriggers\\chiron.json", R"({ "triggers": { "Door": { "reach": 0.3 } } })");
    check(doorOf({"chiron"}, ofAddOn).reach == 0.3f && doorOf({"chiron"}, ofAddOn).size == 2, "the player has the last word about a car");
    check(doorOf({"..\\..\\secret"}, {}).reach == 0.6f, "... that has a proper name");

    own.load({"bmw", "bmw_legend"}, {});
    check(!own.hasChanged(), "nothing has changed");
    write("BlurTriggers\\bmw.json", R"({ "triggers": { "Door": { "reach": 0.2, "bubble": { "size": 3 } } } })");
    check(own.hasChanged(), "a new file for the car is noticed");
    write("BlurTriggers\\bmw_legend.json", R"({ "triggers": { "Door": { "reach": 0.9 } } })");
    const Trigger legend = doorOf({"bmw", "bmw_legend"}, {});
    check(legend.reach == 0.9f && legend.size == 3, "a special version of a car has the lines of the usual one, and its own");
    std::string says = R"({ "triggers": { "Door": { "reach": 0.5 } } })";
    own.load({"gtr"}, [&says](const std::string&) { return std::optional(says); });
    check(!own.hasChanged(), "nothing has changed in the add-on");
    says.clear();
    check(!own.hasChanged(), "... nor while an editor writes the file");
    says = R"({ "triggers": { "Door": { "reach": 0.8 } } })";
    check(own.hasChanged(), "new settings in the add-on are noticed");

    std::filesystem::remove_all(folder);
    check(!fileOfAddOn(1, "BlurTriggers.json"), "without BlurAddOns there are no add-ons");
}

/// A car as it would be in the game's memory. It has only one door, which others may hang on something.
struct FakeCar {
    blur::Element door{{{}, {-0.9f, 0.4f, 0}}, {-0.1f, -0.5f, -0.6f}, {0.1f, 0.4f, 0.8f}};
    std::unique_ptr<blur::DrawnCar> drawn = std::make_unique<blur::DrawnCar>();
    blur::Vehicle vehicle{};

    explicit FakeCar(std::uint32_t number)
    {
        part().element = &door;
        part().seat = door.seat;
        part().shown = {{}, door.seat.place};
        vehicle.drawn = drawn.get();
        vehicle.number = number;
    }
    blur::Part& part() const { return drawn->parts[kDoor].places[5]; }
};

/// Every car knows for itself what of it is open, whatever happens to its triggers.
void cars(const std::filesystem::path& folder)
{
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    const Files files(folder / "BlurTriggers.asi", {});
    files.createSettings(R"({ "triggers": { "Door": { "part": "Door Left", "text": "Open | Close", "function": "open" } } })");
    wav::Player silent([](const std::string&) {});
    const Frame camera;
    const auto wait = [&](Car& car, float seconds) {
        for (float at = 0; at < seconds; at += 0.02f)
            car.moveParts(0.02f, camera, silent);
    };
    const FakeCar first(1), second(2);
    Car one(10, first.vehicle, nullptr, files), two(11, second.vehicle, nullptr, files);
    one.readSettings(silent);
    two.readSettings(silent);
    check(one.is(&first.vehicle) && !one.is(&second.vehicle) && !one.is(nullptr) && one.triggers().size() == 1, "a car is the one the game has behind its number");

    const auto click = [&](Car& car) { car.use(*car.triggers()[0].on, false, 1, camera, silent); };
    const Frame shut = first.part().seat;
    click(one);
    wait(one, 3);
    const Frame open = first.part().seat;
    check(one.isOpen(one.triggers()[0]) && one.hasOpenParts() && !(open == shut) && !two.isOpen(two.triggers()[0]) && second.part().seat == shut, "a click opens the door of one car, and not that of the other");
    one.readSettings(silent);
    check(one.isOpen(one.triggers()[0]) && first.part().seat == open, "it stays open when the triggers are new");
    wait(one, 60);
    check(first.part().seat == open, "... and however long nobody comes");
    click(one);
    wait(one, 3);
    check(!one.isOpen(one.triggers()[0]) && !one.hasOpenParts() && first.part().seat == shut, "the next click shuts it, and it is where it was");
    click(one);
    wait(one, 3);
    check(first.part().seat == open, "... and it never opens farther than before");
    first.part().seat = shut;
    wait(one, 0.1f);
    check(!one.isOpen(one.triggers()[0]) && first.part().seat == shut, "when the game puts the door back, it is shut");

    Picture picture;
    picture.camera.place = {-4, 0.5f, 0};
    std::vector<Handle> handles;
    two.addHandles(picture, true, handles);
    two.addHandles(picture, false, handles);
    check(handles.size() == 2 && handles[0].isInSight && !handles[1].isInSight, "nobody can use the triggers of a car that sleeps");
    first.part().isLoose = true;
    click(one);
    const std::vector<Car::Order> orders = one.takeOrders();
    check(orders.size() == 1 && orders[0].car == first.drawn.get() && orders[0].degrees == 0 && one.takeOrders().empty(), "a door that a crash has loosened is fastened by the game itself");
    std::filesystem::remove_all(folder);
}

/// A car with both doors and a bonnet: what is shut behind its own panels can't be seen or used; what is open can, from both sides.
void panels(const std::filesystem::path& folder)
{
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    const Files files(folder / "BlurTriggers.asi", {});
    files.createSettings(R"({ "triggers": { "Left": { "part": "Door Left", "function": "open" }, "Right": { "part": "Door Right", "function": "open" },
        "Bonnet": { "part": "Bonnet", "function": "open" } } })");
    wav::Player silent([](const std::string&) {});
    FakeCar fake(1);
    blur::Element rightDoor{{{}, {0.9f, 0.4f, 0}}, {-0.1f, -0.5f, -0.6f}, {0.1f, 0.4f, 0.8f}};
    blur::Element bonnet{{{}, {0, 0.45f, 1.5f}}, {-0.6f, -0.1f, -0.6f}, {0.6f, 0.1f, 0.6f}};
    for (const auto& [part, element] : {std::pair{&fake.drawn->parts[kDoor].places[6], &rightDoor}, std::pair{&fake.drawn->parts[kBonnet].places[0], &bonnet}}) {
        part->element = element;
        part->seat = element->seat;
        part->shown = {{}, element->seat.place};
    }
    Car car(10, fake.vehicle, nullptr, files);
    car.readSettings(silent);
    const auto seen = [&](const Vec3& from) {
        Picture picture;
        picture.camera.place = from;
        std::vector<Handle> handles;
        car.addHandles(picture, true, handles);
        std::string which;
        for (std::size_t i = 0; i < handles.size(); ++i)
            which += handles[i].isInSight ? car.triggers()[i].trigger->name.substr(0, 1) : "-";
        return which;
    };
    check(car.triggers().size() == 3, "both doors and the bonnet have their triggers");
    check(seen({3.5f, 1, 0}) == "-RB" && seen({-3.5f, 1, 0}) == "L-B", "from one side one sees that door and the bonnet, never the door on the far side");
    check(seen({3.5f, 5, 0}) == "-RB", "... also from high above that side");
    check(seen({0, 1.2f, 6}) == "--B" && seen({0, 2.2f, -6}) == "---", "the bonnet is seen from the front, and not through the car from behind");
    const Vec3 rightSeat{0.4f, 0.55f, 0}, leftSeat{-0.4f, 0.55f, 0};
    check(seen(rightSeat) == "-R-" && seen(leftSeat) == "L--", "shut doors have no dot on the opposite side even just inside a window");
    check(seen({0, 0.55f, 0}) == "LR-", "a central seat can see either door");
    Picture across;
    across.camera = {{{0, 0, 1}, {0, 1, 0}, {-1, 0, 0}}, rightSeat};
    std::vector<Handle> handles;
    car.addHandles(across, true, handles);
    const auto pixel = across.pixelOf(handles[0].place);
    check(pixel && handleAt(handles, across, *pixel, 0) == -1, "a hidden door cannot keep the last click even under the pointer");

    const auto click = [&] { car.use(*car.triggers()[0].on, false, 1, across.camera, silent); };
    const auto finish = [&] {
        for (float at = 0; at < 3; at += 0.02f)
            car.moveParts(0.02f, across.camera, silent);
        fake.part().shown = fake.part().seat;
    };
    click();
    check(seen(rightSeat) == "LR-", "the other door becomes available as soon as it starts opening");
    finish();
    check(seen({3.5f, 1, 0}) == "LRB", "an open door is there from both sides, so one can shut it again");
    handles.clear();
    car.addHandles(across, true, handles);
    const auto opened = across.pixelOf(handles[0].place);
    check(opened && handleAt(handles, across, *opened, -1) == 0, "from the opposite seat one can click the open door to close it");
    click();
    check(seen(rightSeat) == "LR-", "the closing door stays in reach while in motion");
    finish();
    check(seen(rightSeat) == "-R-" && seen(leftSeat) == "L--", "once shut the handle disappears from the opposite seat again");
    std::filesystem::remove_all(folder);
}

/// The roof of the clip that comes with the tests: it goes up by 4 cm, and then 80 cm back over the engine, in 2.4 seconds.
constexpr Vec3 kFrontEdge{0.3f, 0.8f, 0.46f}, kFrontEdgeWhenOpen{0.3f, 0.8916f, -0.3464f};

void clip()
{
    const std::string content = contentOf(CLIP);
    const Clip roof(content);
    check(roof.tracks().size() == 2 && roof.tracks()[1].part() == "e_wing_top" && alike(roof.seconds(), 57 / 24.0f), "a clip says what it moves, and how long it is");
    const Clip::Track &root = roof.tracks()[0], &panel = roof.tracks()[1];
    check(!root.moves() && panel.moves() && alike(root.at(1).of(kFrontEdge), kFrontEdge), "what stays the same all the time doesn't move");
    check(alike(panel.at(0).of(kFrontEdge), kFrontEdge) && alike(panel.at(-3).of(kFrontEdge), kFrontEdge), "at its beginning everything is where it was");
    check(alike(panel.at(1).of(kFrontEdge), kFrontEdgeWhenOpen, 2e-3f) && alike(panel.at(2).of(kFrontEdge), kFrontEdgeWhenOpen, 2e-3f), "at its end the roof is behind the seats");
    const Vec3 lifted = panel.at(0.24f).of(kFrontEdge);
    check(lifted.y > kFrontEdge.y + 0.035f && lifted.z > kFrontEdge.z - 0.05f, "... and before that it goes up");
    const Movement half = panel.at(0.6f);
    check(alike(length(half.turn.right), 1) && alike(length(half.turn.up), 1) && alike(dot(half.turn.up, half.turn.forward), 0), "between two frames it stays as large as it is");
    const Frame seat{{{0, 0, 1}, {0, 1, 0}, {-1, 0, 0}}, {0.3f, 0.5f, 0}}; // it has its zero point somewhere else, and is turned
    check(alike(half.of(seat).toWorld({0.2f, 0.1f, 0.3f}), half.of(seat.toWorld({0.2f, 0.1f, 0.3f})), 1e-4f), "a part that sits somewhere goes along");

    const auto isRefused = [](std::string_view what) {
        try {
            Clip no(what);
            return false;
        } catch (const std::exception&) {
            return true;
        }
    };
    bool isSafe = true;
    for (std::size_t size = 0; size < content.size(); ++size)
        isSafe = isSafe && isRefused(std::string_view(content).substr(0, size));
    check(isSafe && isRefused("RIFF....WAVE, and no clip at all, but a text that is long enough for one"), "what is no clip, or half a one, is none");
    for (std::size_t at = 0; at < content.size(); ++at) // whatever stands there: it may be refused, but nothing else happens
        for (const char value : {'\0', '\x7F', '\xFF'}) {
            std::string changed = content;
            changed[at] = value;
            isRefused(changed);
        }
    check(true, "a damaged one does no harm");
}

/// Every clip in a folder, the game's own ones for example.
void clipsIn(const std::filesystem::path& folder)
{
    int good = 0, all = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(folder)) {
        if (entry.path().extension() != ".cycle")
            continue;
        ++all;
        try {
            const Clip one(contentOf(entry.path()));
            bool isFine = true;
            for (const Clip::Track& track : one.tracks())
                for (const float share : {0.0f, 0.37f, 1.0f}) {
                    const Vec3 place = track.at(share).of(Vec3{1, 1, 1});
                    isFine = isFine && length(place) < 1'000'000; // also false for what isn't a number. A helicopter flies far
                }
            good += isFine ? 1 : 0;
            if (!isFine)
                std::printf("       %s: something goes too far\n", entry.path().filename().string().c_str());
        } catch (const std::exception& error) {
            std::printf("       %s: %s\n", entry.path().filename().string().c_str(), error.what());
        }
    }
    std::printf("       %d of %d clips\n", good, all);
    check(good == all, "all clips of that folder can be read");
}

/// A car with a door and a roof that a clip opens.
void carWithRoof(const std::filesystem::path& folder)
{
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder / "BlurTriggers");
    std::filesystem::copy_file(CLIP, folder / "BlurTriggers" / "Roof.cycle");
    std::ofstream(folder / "BlurTriggers" / "broken.cycle") << "nothing";
    const Files files(folder / "BlurTriggers.asi", {});
    files.createSettings(R"({ "triggers": {
        "Door": { "part": "Door Left", "function": "open" },
        "Roof": { "part": "Wing Top", "text": "Open | Close", "clip": "ROOF.cycle", "function": "open", "point": { "inside": [0, 0.74, 0.33] } },
        "Other": { "part": "Door Left", "clip": "other.cycle", "function": "open" } } })");
    wav::Player silent([](const std::string&) {});
    const Frame camera;
    FakeCar fake(1);
    blur::Element panel{{}, {-0.56f, 0.76f, -0.49f}, {0.56f, 0.86f, 0.47f}};
    blur::Part& roof = fake.drawn->parts[12].places[10];
    roof.element = &panel;
    const Frame shut = roof.seat;
    Car car(10, fake.vehicle, nullptr, files);
    car.readSettings(silent);
    check(car.triggers().size() == 2 && car.clips().size() == 1 && car.clips()[0].first == "roof.cycle", "a car has the clips that move something in it, and no trigger for others");
    Car::Active& active = car.triggers()[1];
    const auto wait = [&](float seconds) {
        for (float at = 0; at < seconds; at += 0.02f)
            car.moveParts(0.02f, camera, silent);
    };
    const auto click = [&] { return car.animate(active.trigger->clip, false, 1, silent); };

    check(!car.isOpen(active) && !car.animate("other.cycle", 1, 0, "", silent), "nothing happens for a clip that isn't there");
    const std::optional<Car::Done> done = click();
    check(done && done->clip == "roof.cycle" && done->amount == 1 && alike(done->how.seconds, 57 / 24.0f) && car.isOpen(active), "a click begins to open the roof");
    wait(1);
    check(car.positionOf(active).amount > 0.35f && car.positionOf(active).amount < 0.5f && !(roof.seat == shut), "it takes as long as the clip");
    click();
    wait(0.2f);
    click();
    wait(3);
    check(alike(roof.seat.toWorld(kFrontEdge), kFrontEdgeWhenOpen, 2e-3f) && car.positionOf(roof).aim == 1, "one can change one's mind on the way, and then it is open");
    car.readSettings(silent);
    wait(5);
    check(alike(roof.seat.toWorld(kFrontEdge), kFrontEdgeWhenOpen, 2e-3f) && car.isOpen(car.triggers()[1]), "it stays open, also when the settings are read again");
    car.use(*car.triggers()[0].on, false, 1, camera, silent);
    wait(3);
    check(car.isOpen(car.triggers()[0]) && car.isOpen(car.triggers()[1]), "a door and the roof can be open at the same time");
    car.animate("roof.cycle", 0, 0.5f, "", silent);
    wait(0.6f);
    check(roof.seat == shut && !car.isOpen(car.triggers()[1]) && car.isOpen(car.triggers()[0]), "another time than that of the clip: the roof is shut again, exactly where it was");

    car.animate("roof.cycle", 0.5f, 0, "", silent);
    wait(3);
    check(alike(car.clips()[0].second.amount, 0.5f), "it also goes half the way");
    roof.seat = shut;
    wait(0.1f);
    check(car.clips()[0].second.amount == 0 && roof.seat == shut && car.isOpen(car.triggers()[0]), "when the game puts the roof back, it is shut, and the door isn't");
    click();
    wait(3);
    roof.isLoose = true;
    wait(0.1f);
    check(roof.seat == shut && fake.part().isLoose == false, "what a crash has loosened belongs to the game's physics");
    roof.isLoose = false;
    car.animate("roof.cycle", 0, 0, "", silent);
    wait(3);

    Picture picture;
    picture.camera.place = {-0.35f, 0.6f, -0.1f}; // from the driver's seat
    const auto seen = [&] {
        std::vector<Handle> handles;
        car.addHandles(picture, true, handles);
        return handles.at(1);
    };
    roof.shown = {};
    const Handle switchShut = seen();
    click();
    wait(3);
    roof.shown = roof.seat;
    const Handle switchOpen = seen();
    check(switchShut.isInSight && switchOpen.isInSight && alike(switchShut.place, {0, 0.74f, 0.33f}) && alike(switchOpen.place, switchShut.place), "its switch in the cabin stays where it is");
    std::filesystem::remove_all(folder);
}

/// Clips and sounds that other add-ons have, and those of the player: BlurAddOns has all of them in one tree. (Here it is only an imitation.)
void sharedFiles(const std::filesystem::path& folder)
{
    using namespace shared;
    const auto write = [&](const char* file, const char* text) {
        std::filesystem::create_directories((folder / file).parent_path());
        std::ofstream(folder / file, std::ios::binary) << text;
    };
    const auto writeClip = [&](const char* file) {
        std::filesystem::create_directories((folder / file).parent_path());
        std::filesystem::copy_file(CLIP, folder / file);
    };
    std::filesystem::remove_all(folder);
    for (const char* file : {"BlurTriggers\\mine.cycle", "addons\\chiron\\animations\\roof.cycle", "addons\\chiron\\animations\\doors\\left.cycle",
                             "addons\\hood pack\\animations\\hood.cycle", "addons\\hood pack\\animations\\roof.cycle"})
        writeClip(file);
    write("addons\\hood pack\\animations\\bad.cycle", "nothing");
    write("addons\\chiron\\audio\\motor.wav", "motor of chiron");
    write("addons\\hood pack\\audio\\metal\\open.wav", "metal");
    write("addons\\hood pack\\loose.wav", "loose");
    write("BlurTriggers\\mine.wav", "mine");

    check(!mount(folder / "BlurTriggers") && !isThere(kClips, "hood pack/hood", "") && addOnOf(7).empty(), "without BlurAddOns there is nothing to share");
    const auto open = reinterpret_cast<void(__cdecl*)(const wchar_t*)>(GetProcAddress(LoadLibraryA(ADDONS), "Open"));
    open((folder / "addons").c_str());
    check(mount(folder / "BlurTriggers") && addOnOf(7) == "chiron" && addOnOf(1).empty(), "with it a car knows its add-on");

    check(keyOf(kClips, "Roof", "chiron") == "roof.cycle" && keyOf(kClips, "nothing.CYCLE", "chiron") == "nothing.cycle", "a name can do without its ending");
    check(keyOf(kClips, "chiron/roof.cycle", "chiron") == "roof.cycle" && keyOf(kClips, "animations/chiron/ROOF", "chiron") == "roof.cycle"
              && keyOf(kClips, "animations/mine.cycle", "chiron") == "mine.cycle", "a clip that is asked for in two ways is one clip");
    check(keyOf(kClips, "hood pack/roof", "chiron") == "animations\\hood pack\\roof.cycle", "two clips with the same name are two");
    check(keyOf(kClips, "animations/roof.cycle", "chiron") == "roof.cycle" && isThere(kClips, "animations/doors/left", "chiron") && !isThere(kClips, "animations/roof.cycle", "")
              && shared::contentOf(kSounds, "audio/motor.wav", "chiron") == "motor of chiron", "in an add-on a name can begin with the folder in there");

    Files files(folder / "BlurTriggers.asi", {{"motor.wav", "usual"}});
    files.createSettings(R"({ "groups": { "All": { "part": "Wing Top", "function": "open" } }, "triggers": {
        "Hood": { "group": "All", "clip": "hood pack/hood.cycle" }, "Roof": { "group": "All", "clip": "roof" }, "Left": { "group": "All", "clip": "doors/left" },
        "Wrong": { "group": "All", "clip": "hood pack/nothing.cycle" }, "Bad": { "group": "All", "clip": "hood pack/bad.cycle" } } })");
    wav::Player silent([](const std::string&) {});
    FakeCar fake(7);
    blur::Element panel{{}, {-0.56f, 0.76f, -0.49f}, {0.56f, 0.86f, 0.47f}};
    fake.drawn->parts[12].places[10].element = &panel;
    Car car(10, fake.vehicle, nullptr, files);
    car.readSettings(silent);
    check(car.triggers().size() == 3 && car.clips().size() == 4, "triggers can name clips of other add-ons, and of folders further down");
    check(car.badClips().contains("animations\\hood pack\\bad.cycle"), "one that is broken is tried once");
    const std::optional<Car::Done> hood = car.animate("Hood Pack/hood", 1, 0, "hood pack/metal/open.wav", silent), same = car.animate("animations/hood pack/hood.cycle", 0.5f, 0, "", silent);
    check(hood && same && hood->clip == "animations\\hood pack\\hood.cycle" && same->clip == hood->clip && car.clips().size() == 4, "scripts can play them, too");
    const std::optional<Car::Done> roof = car.animate("hood pack/roof", 1, 0, "", silent);
    check(roof && roof->clip == "animations\\hood pack\\roof.cycle" && car.clips().size() == 5, "... also one that no trigger names");
    check(!car.animate("hood pack/nothing", 1, 0, "", silent) && !car.animate("hood pack/bad", 1, 0, "", silent), "... unless there is none");

    files.load({"chiron"}, {}, {}, "chiron");
    check(files.sound("motor") == "motor of chiron" && files.sound("hood pack/metal/open.wav") == "metal" && files.sound("audio/hood pack/metal/open") == "metal"
              && files.sound("hood pack/loose") == "loose" && files.sound("mine") == "mine", "sounds of all add-ons can be heard");
    check(!files.sound("../BlurTriggers.json") && !files.sound("nobody/open.wav"), "... and nothing else");
    const auto says = [&](std::string_view kind, const char* name, const char* part) { return whyNot(kind, name, "chiron", "C:\\mine").find(part) != std::string::npos; };
    check(says(kClips, "hood", "there is no clip hood.cycle: it is neither in the folder animations of the add-on chiron nor in C:\\mine. There is hood pack/hood.cycle")
              && says(kSounds, "hood pack/creak", "the add-on hood pack has no creak.wav in its folder audio")
              && says(kSounds, "nobody/open.wav", "no add-on is called nobody, and neither the add-on chiron nor C:\\mine has such a file")
              && says(kClips, "animations/wing", "there is no clip animations/wing.cycle: it is neither in the folder animations of the add-on chiron nor in C:\\mine"),
          "whoever names one that isn't there hears where it was looked for");

    open(nullptr);
    files.load({"chiron"}, {}, {}, addOnOf(7));
    check(!files.sound("hood pack/metal/open.wav") && files.sound("motor") == "usual" && files.sound("mine") == "mine", "in an online session there are only one's own");
    check(says(kSounds, "hood pack/open", "in an online session add-ons share nothing"), "... and the log says why");
    std::filesystem::remove_all(folder);
}

/// Two players who tell each other what they open.
void together()
{
    using Message = std::vector<std::byte>;
    Together anna, ben;
    std::vector<Message> sent;
    const auto say = [&](Together& who, float seconds) {
        sent.clear();
        for (float t = 0; t < seconds; t += 0.01f)
            who.step(0.01f, [&](std::span<const std::byte> message) { sent.emplace_back(message.begin(), message.end()); });
    };
    const Moving door{7, named("Door Left"), usualOpening(named("Door Left")), 1};
    anna.tell(1, door);
    say(anna, 10);
    check(sent.size() == 6, "what somebody opens is said a few times, and then no more");
    const Message first = sent.front();
    const std::optional<Moving> heard = ben.hear(1, first);
    check(heard && heard->car == 7 && heard->part == door.part && heard->amount == 1 && heard->how.action.kind == Action::Kind::Open && heard->how.action.degrees == 65
              && heard->how.seconds == door.how.seconds && heard->how.sounds.open == "door open.wav" && heard->how.sounds.move.empty(),
          "the other one hears all of it");
    check(!ben.hear(1, sent.back()), "... but only once");

    Moving shut = door;
    shut.amount = 0;
    ben.tell(2, shut);
    say(ben, 0.02f);
    check(sent.size() == 1 && anna.hear(2, sent.front()).value_or(door).amount == 0 && !anna.hear(1, first), "who shuts it later is right, also when an old message comes late");
    anna.tell(1, door);
    ben.tell(2, shut);
    say(anna, 0.02f);
    const bool isLate = !ben.hear(1, sent.front());
    say(ben, 0.1f);
    check(isLate && anna.hear(2, sent.front()).has_value(), "at the same moment the higher number counts, on both sides");
    say(anna, 10);
    check(sent.empty(), "... and the other one is silent then");

    for (int i = 0; i < 100; ++i) { // the wheel of the mouse
        anna.tell(1, door);
        anna.step(0.01f, [&](std::span<const std::byte> message) { sent.emplace_back(message.begin(), message.end()); });
    }
    check(sent.size() > 10 && sent.size() <= 25, "many movements in a second don't make as many messages");

    const Moving window{7, named("Window FrontLeft"), usualOpening(named("Window FrontLeft")), 0.5f};
    say(anna, 10); // nothing else is left to say
    anna.tell(1, window);
    say(anna, 0.02f);
    const std::optional<Moving> lowered = ben.hear(1, sent.front());
    check(lowered && lowered->how.action.kind == Action::Kind::Lower && lowered->amount == 0.5f && lowered->clip.empty(), "a window goes down for the other one, too");

    Moving roof;
    roof.car = 7;
    roof.how = {{}, 2.4f, {"", "", "roof.wav"}};
    roof.amount = 1;
    roof.clip = "roof.cycle";
    anna.tell(1, roof);
    say(anna, 0.02f);
    const Message clip = sent.front();
    const std::optional<Moving> played = ben.hear(1, clip);
    check(played && played->clip == "roof.cycle" && played->amount == 1 && played->how.seconds == 2.4f && played->how.sounds.move == "roof.wav" && !ben.hear(1, clip), "a clip that one of them plays runs on the other PC as well");
    Message nameless = clip;
    nameless.resize(clip.size() - roof.clip.size());
    nameless.back() = std::byte{0};
    check(!Together().hear(1, nameless) && !Together().hear(1, std::span(clip).first(clip.size() - 1)), "... if it has a name");

    const auto isRefused = [&](std::size_t at, int value) {
        Message changed = first;
        changed[at] = static_cast<std::byte>(value);
        return !Together().hear(1, changed);
    };
    check(isRefused(0, 'X') && isRefused(3, 9), "what isn't from this plugin, or from another version, isn't understood");
    check(isRefused(7, 200) && isRefused(8, 16) && isRefused(9, 4) && isRefused(9, 6), "nor a part that no car has, or that does something unknown");
    check(isRefused(13, 0x7F) && isRefused(17, 0x7F), "nor numbers that can't be");
    check(isRefused(34, 255) && isRefused(36, '\\') && isRefused(36, ':'), "nor a sound that is a way to another folder");
    bool isSafe = true;
    for (std::size_t size = 0; size < first.size(); ++size)
        isSafe = isSafe && !Together().hear(1, std::span(first).first(size));
    check(isSafe, "nor half a message");
    ben.forget();
    check(ben.hear(1, first).has_value(), "the next race begins anew");
}

void sounds()
{
    int good = 0, all = 0;
    for (const auto& entry : std::filesystem::directory_iterator(SOUNDS)) {
        if (entry.path().extension() != ".wav")
            continue;
        const std::string content = contentOf(entry.path());
        const std::optional<wav::Wave> wave = wav::waveFrom(content);
        ++all;
        const DWORD rate = entry.path().filename() == "fan.wav" ? 22050 : 44100;
        good += wave && wave->format.nSamplesPerSec == rate && wave->format.nChannels == 1 ? 1 : 0;
    }
    check(good == all && all == 11, "all eleven bundled sounds can be read");
    const std::string door = contentOf(std::filesystem::path(SOUNDS) / "door open.wav");
    const std::optional<wav::Wave> half = wav::waveFrom(std::string_view(door).substr(0, 5001));
    check(half && half->samples.size() == 4956, "one that ends too early is played as far as it goes");
}

} // namespace

int main(int count, char** arguments)
{
    names();
    hinges();
    windows();
    motion();
    clip();
    if (count > 1)
        clipsIn(arguments[1]);
    picking();
    sight();
    pointer();
    readingSettings();
    groups();
    holding();
    files(std::filesystem::current_path() / "triggers_test files");
    cars(std::filesystem::current_path() / "triggers_test cars");
    panels(std::filesystem::current_path() / "triggers_test panels");
    carWithRoof(std::filesystem::current_path() / "triggers_test roof");
    sharedFiles(std::filesystem::current_path() / "triggers_test shared");
    together();
    sounds();
    std::printf(g_failed == 0 ? "\nEverything works.\n" : "\n%d things are wrong.\n", g_failed);
    return g_failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
