# Make triggers

A **trigger** is a point on a car that you can click. It can open a door, play an animation, or run a function that you write. This guide shows how
to make a trigger, with full examples. Each example has a table that describes all its lines.

- [Before you start](#before-you-start)
- [How a trigger works](#how-a-trigger-works)
- [Example 1: Move the trigger of a door](#example-1-move-the-trigger-of-a-door)
- [Example 2: A roof that opens](#example-2-a-roof-that-opens)
- [Example 3: A button that runs your function](#example-3-a-button-that-runs-your-function)
- [Example 4: A knob that you turn and press](#example-4-a-knob-that-you-turn-and-press)
- [Example 5: A door that stays loose](#example-5-a-door-that-stays-loose)
- [Example 6: A trigger for a car of the game](#example-6-a-trigger-for-a-car-of-the-game)
- [Your own sounds](#your-own-sounds)
- [All lines of a trigger](#all-lines-of-a-trigger)
- [The names of the parts](#the-names-of-the-parts)
- [If a trigger does not work](#if-a-trigger-does-not-work)
- [For your own plugin (C++)](#for-your-own-plugin-c)

## Before you start

| You want to | Necessary |
| --- | --- |
| change or make triggers | BlurTriggers and a text editor |
| run your own functions | [BlurScriptHook](https://github.com/C6G3/BlurScriptHook) also |
| give triggers to your own car | [BlurAddOns](https://github.com/C6G3/BlurAddOns) and an add-on: [Make an add-on car](https://github.com/C6G3/BlurAddOns/blob/main/docs/MAKE-A-CAR.md) |

The triggers are in these files:

| File | Its triggers are for |
| --- | --- |
| `[game folder]\scripts\BlurTriggers.ini` | all cars |
| `[game folder]\scripts\BlurTriggers\<name of the car>.ini` | one car of the game |
| `BlurTriggers.ini` in an add-on | the car of this add-on |

You can change these files while the game runs. Save the file, and go back to the game. The plugin then reads it again.

## How a trigger works

This trigger is in `[game folder]\scripts\BlurTriggers.ini`:

```ini
[Trigger Left door]
Part=Door Left
Text=Open door | Close door
Function=open
```

| Line | Function |
| --- | --- |
| `[Trigger Left door]` | Makes a trigger. Its name is `Left door`. |
| `Part=Door Left` | Puts the trigger on this part of the car. The name of the part in the 3D model is `e_door_left`. If a car does not have this part, it does not get the trigger. |
| `Text=…` | The text near the pointer. The first text shows when the door is closed, and the second text when it is open. |
| `Function=open` | What occurs when you click. `open` opens the part, or closes it. |

**Why is there no line `Script=`?** Because `open` is a function of the plugin. It is the only one. Its result is different for each type of trigger:

| The trigger has | `Function=open` does this |
| --- | --- |
| `Part=Door Left` | The door turns 65 degrees and plays `door open.wav`. |
| `Part=Bonnet` | The bonnet (hood) turns 55 degrees. |
| `Part=Boot` | The boot (trunk) turns 60 degrees. |
| `Part=Mirror Left` | The mirror folds with a motor. |
| `Part=Window Left` | The window moves down with a motor. |
| `Part=` with a different part | The part turns 30 degrees. |
| `Clip=roof.cycle` | The plugin plays an animation. See [example 2](#example-2-a-roof-that-opens). |

With `open`, a click does the full movement, and the mouse wheel does it in small steps.

All other functions are yours: you write them in a Lua script, and the line `Script=` is necessary. See [example 3](#example-3-a-button-that-runs-your-function).

## Example 1: Move the trigger of a door

The plugin calculates where the trigger of a door is. If the position is not correct on your car, write a better position into `BlurTriggers.ini` of your
add-on:

```ini
[Trigger Left door]
Point=-0.95 0.32 -0.17
PointInside=-0.74 0.45 0.45
```

| Line | Function |
| --- | --- |
| `[Trigger Left door]` | The same name as in `[game folder]\scripts\BlurTriggers.ini`. The plugin then changes this trigger, and does not make a new one. |
| `Point=` | The position when you are not in the car, in meters from the center of the car: right, up, forward. A negative number is left, down or back. |
| `PointInside=` | The position when you sit in the car. |

**Why are `Part=`, `Text=` and `Function=` not here?** Because the trigger has the same name, these lines stay as they are in the file for all cars. Write
only the lines that are different.

## Example 2: A roof that opens

A roof usually has more than one part, and each part has a different movement. You make this movement as an animation (`.cycle`) in
[Blender](https://github.com/C6G3/Blender-Blur-Import-export). Put it into the folder `animations` of your add-on. Then add this trigger:

```ini
[Trigger Roof]
Part=Wing Top
Text=Open roof | Close roof
Clip=roof.cycle
Function=open
```

| Line | Function |
| --- | --- |
| `Part=Wing Top` | The part that you click. Here, this part of the roof has the name `e_Wing_Top` in the 3D model. |
| `Clip=roof.cycle` | The animation. The plugin finds `animations\roof.cycle` in your add-on. |
| `Function=open` | Plays the animation to its end. The subsequent click plays it back to its start. |

`Clip=chiron/roof.cycle` plays the animation of the add-on `chiron`. See [Shared files](https://github.com/C6G3/BlurAddOns/blob/main/docs/SHARED-FILES.md).

## Example 3: A button that runs your function

This button in the cabin plays a horn. It uses two files.

`BlurTriggers.ini` in your add-on:

```ini
[Trigger Horn]
Point=-0.35 0.45 0.60
View=inside
Reach=0.05
Text=Horn
Script=buttons.lua
Function=horn
```

`lua\buttons.lua` in your add-on:

```lua
function horn(part, event, amount, trigger)
    car.sound("horn.wav", "Bonnet", 0.8)
end
```

| Line | Function |
| --- | --- |
| `Point=` | The position of the button. There is no line `Part=`, thus the trigger is on the car itself and does not move. |
| `View=inside` | You can click the button only when you sit in the car. With `outside`, you can click it only when you are not in the car. |
| `Reach=0.05` | How near the pointer must be, in meters. Use a small number when there are many buttons. |
| `Script=buttons.lua` | The script. The plugin finds `lua\buttons.lua` in your add-on first, then in `[game folder]\scripts\BlurScriptHook`. |
| `Function=horn` | The function in this script. Its name is your decision. It must be the same in the two files. |

Your function gets four values:

| Value | Meaning | Example |
| --- | --- | --- |
| `part` | the part of the trigger. It is empty when the trigger has no `Part=`. | `"Door Left"` |
| `event` | what you did | `"left"`, `"right"`, `"middle"`, `"wheel"` or `"key"` |
| `amount` | how far you turned the mouse wheel. A negative number is a turn to you. | `1` |
| `trigger` | the name of the trigger | `"Horn"` |

You do not have to use all of them. This function uses none.

[`car.sound(file, part, volume)`](https://c6g3.github.io/BlurScriptHook/#car.sound) plays a sound from the position of a part. These are other functions
for your car:

| Function | What it does |
| --- | --- |
| [`car.usual(part, event, amount)`](https://c6g3.github.io/BlurScriptHook/#car.usual) | The same as `Function=open`. Use it when your function must do something more. |
| [`car.open(part, degrees, seconds, sound)`](https://c6g3.github.io/BlurScriptHook/#car.open), [`car.close(part)`](https://c6g3.github.io/BlurScriptHook/#car.close), [`car.toggle(part)`](https://c6g3.github.io/BlurScriptHook/#car.toggle) | Opens a part, closes it, or does the opposite of the last time. |
| [`car.animate(clip, to, seconds, sound)`](https://c6g3.github.io/BlurScriptHook/#car.animate) | Plays an animation. |
| [`car.light(name)`](https://c6g3.github.io/BlurScriptHook/#car.light) | Sets a light in the cabin to on or off. |
| [`electrics.toggle(name)`](https://c6g3.github.io/BlurScriptHook/#electrics.toggle) | Sets the hazard lights, the headlights, the underglow or the siren to on or off. See [Shared values](https://github.com/C6G3/BlurAddOns/blob/main/docs/SHARED-VALUES.md). |
| [`car.label(trigger, text)`](https://c6g3.github.io/BlurScriptHook/#car.label) | Changes the text of a trigger. |
| [`car.loop(file, part, volume)`](https://c6g3.github.io/BlurScriptHook/#car.loop) | Plays a sound again and again. |

[All functions](https://c6g3.github.io/BlurScriptHook/#helpers) have a description and an example.

## Example 4: A knob that you turn and press

One trigger can have two or three functions. The pointer then shows a text for each of them.

```ini
[Trigger Temperature]
Point=0.012 0.403 0.741
View=inside
Reach=0.022
Script=climate.lua
Text=Temperature
Button=wheel
Function=turn
Text2=Reset
Button2=left
Function2=reset
```

```lua
local temperature = 21

function turn(part, event, amount, trigger)
    temperature = temperature + (amount > 0 and 0.5 or -0.5)
    car.label(trigger, temperature .. " degrees", "Reset")
    car.sound("click.wav", "SteeringWheel", 0.4)
end

function reset(part, event, amount, trigger)
    temperature = 21
    car.label(trigger, temperature .. " degrees", "Reset")
end
```

| Line | Function |
| --- | --- |
| `Button=wheel` | The first function runs when you turn the mouse wheel. |
| `Text2=`, `Button2=`, `Function2=` | The second function of the same trigger. It runs when you click with the left button. |
| `Text3=`, `Button3=`, `Function3=` | A third function is possible. |
| `car.label(trigger, text, text2)` | Shows the new temperature near the pointer. The second text is for the second function. |

If `Function2=` is not there, the two texts call the same function. Its value `event` then tells you what the player did.

## Example 5: A door that stays loose

This function releases a door. The door then moves while you drive:

```ini
[Trigger Right door]
Text=Loosen door | Close door
Script=buttons.lua
Function=loosen
```

```lua
function loosen(part)
    if car.is_open(part) then
        car.close(part)
    else
        car.loosen(part, 40)
    end
end
```

| Item | Function |
| --- | --- |
| `Script=`, `Function=` | Replace `Function=open` of the trigger for all cars. |
| [`car.is_open(part)`](https://c6g3.github.io/BlurScriptHook/#car.is_open) | `true` when the part is open, or when it moves to its open position. |
| [`car.loosen(part, degrees)`](https://c6g3.github.io/BlurScriptHook/#car.loosen) | Releases the part. The physics of the game move it, up to 40 degrees. |
| [`car.close(part)`](https://c6g3.github.io/BlurScriptHook/#car.close) | Closes the part and holds it. |

## Example 6: A trigger for a car of the game

1. Make the folder `[game folder]\scripts\BlurTriggers`.
2. In it, make a file with the name of the car, for example `Dodge_Challenger_Stock.ini`.
3. Write your triggers into this file.

```ini
[Trigger Boot]
Text=Open trunk | Close trunk
Colour=FF7A1C
```

This changes the text and the color of one trigger in one car. [26Viewer](https://github.com/C6G3/26Viewer) shows the names of the cars in
`models\vehicles`.

As an alternative, add the line `Cars=` to a trigger in `[game folder]\scripts\BlurTriggers.ini`: `Cars=Dodge_Challenger_Stock, chiron`.

## Your own sounds

The plugin contains these sounds:

| Sound | When you hear it |
| --- | --- |
| `door open.wav`, `door close.wav` | doors |
| `bonnet open.wav`, `bonnet close.wav` | the bonnet |
| `boot open.wav`, `boot close.wav` | the boot |
| `window.wav` | windows |
| `small motor.wav` | mirrors |
| `click.wav` | all other parts |
| `fan.wav` | for `car.loop()` in a script |
| `tactile button.wav` | for `car.sound()` in a script, for example for a button on the steering wheel |

To replace a sound, use a `.wav` file with the same name:

| Put the file into | It is for |
| --- | --- |
| `[game folder]\scripts\BlurTriggers` | all cars |
| the folder `audio` of an add-on | the car of this add-on |

## All lines of a trigger

| Line | Function | Permitted values | If the line is not there |
| --- | --- | --- | --- |
| `Part=` | The part of the car. | [a name of a part](#the-names-of-the-parts) | The trigger is on the car itself, at `Point=`. |
| `Text=` | The text near the pointer: closed, then open, with a vertical line between them. | text | the name of the trigger |
| `Function=` | The function. | `open`, or a function of the script | The trigger does nothing, and the log tells you about it. |
| `Script=` | The script with the function. | a `.lua` file | The function is `open`. |
| `Clip=` | The animation for `open`. | a `.cycle` file | `open` moves the part. |
| `Button=` | What you do with the mouse. Write a comma between two values. | `left`, `right`, `middle`, `wheel` | `left`. For `open`: `left, wheel` |
| `Key=` | A key that does the same as a click. | `E`, `F6`, `SPACE` | no key |
| `Text2=`, `Button2=`, `Function2=`, `Script2=`, `Key2=` | A second function. `3` is also possible. | as above | one function |
| `Point=` | The position, in meters from the center of the car: right, up, forward. | three numbers | The plugin calculates it from the part. |
| `PointInside=` | The position when you sit in the car. | three numbers | The plugin calculates it. |
| `Hinge=` | A point on the axis of the part. | three numbers | the hinge from the game |
| `Axis=` | The direction of this axis. | three numbers | the axis from the game |
| `View=` | Where you must be. | `inside`, `outside` | the two of them |
| `Reach=` | How near the pointer must be, in meters. | 0.005 to 5 | `0.35`. In the cabin: `0.06` |
| `Distance=` | How near you must be, in meters. | 0.1 to 100 | `9`. In the cabin: `1.5` |
| `Colour=` | The color of the text and the point. | `000000` to `FFFFFF` | `28A8FF` |
| `Size=` | The dimensions of the text and the point. | 0.1 to 4 | `1` |
| `Cars=` | Only for these cars. Write a comma between two names. | names of cars | all cars |

A line that the plugin does not know is an error. `BlurTriggers.log` tells you about it.

## The names of the parts

A name has a type and usually a position: `Door Left`. In the 3D model, it is `e_door_left`.

| Types | |
| --- | --- |
| Parts that open | `Door`, `Bonnet`, `Boot`, `Window`, `Mirror` |
| Body | `Wing`, `Bumper`, `Exhaust`, `LicensePlate`, `Wiper` |
| Cabin | `SteeringWheel`, `HandBrake`, `GearStick`, `PaddleShift`, `SignalStalk`, `WindowInterior` |
| Lamps | `HeadLight`, `RearLight`, `FogLight`, `BrakeLight`, `ReverseLight`, `RunningLight`, `SignalLight`, `RearAndBrakeLight`, `HeadLightCover`, `FogLightCover`, `RearLightCover` |
| Only with BlurAddOns | `Engine Block`, `Needle …`, `MirrorSurface …`, `Extra …` |

| Positions | |
| --- | --- |
| Usual | `Left`, `Right`, `Front`, `Back`, `Centre` |
| Corners | `FrontLeft`, `FrontRight`, `BackLeft`, `BackRight` |
| Heights | `Top`, `TopLeft`, `TopRight`, `Bottom`, `BottomLeft`, `BottomRight` |

The guide [Parts](https://github.com/C6G3/Blender-Blur-Import-export/blob/main/docs/PARTS.md) of the add-on for Blender tells you what each part does in
the game, and how to add one.

## If a trigger does not work

Open `[game folder]\scripts\BlurTriggers.log`. The plugin writes this file again each time the game starts.

| What you see | Cause | What you do |
| --- | --- | --- |
| There is no point on the car. | The car does not have the part, or the point is on the side that you cannot see. | Look at the names of the parts in the 3D model. Go to the other side of the car. |
| "the plugin has no function …, only "open"" | The line `Script=` is missing. | Add `Script=` with the name of your script. |
| "Function=open needs a part that can be opened" | The trigger has no `Part=` and no `Clip=`. | Add one of these lines. |
| The log tells you that a script or a function is missing. | The name is not the same in the two files, or the script is in an incorrect folder. | Press F8 in the game, and type `scripts`. |
| The sound is missing. | The file is not a `.wav` file with 16 bits, or its name is different. | Look at the name in the log. |

## For your own plugin (C++)

BlurTriggers exports these functions. Get them with `GetProcAddress`. They are for the car of the player. They give you `1` when it is done, `0` when the
car does not have the part, and `-1` when the name is incorrect.

| Function | What it does |
| --- | --- |
| `BlurTriggersMove(part, action, amount, seconds, sound)` | Opens, moves or releases a part. `action` is `"open 65"`, `"slide 0 -0.3 0"`, `"loosen 40"` or `""` for the usual movement. `amount` is 0 for closed and 1 for open. |
| `BlurTriggersUse(part, isWheel, notches)` | Does the same as `Function=open`. |
| `BlurTriggersPosition(part, &amount, &aim)` | Tells you how far a part is open, and where it goes: 0 to 1. |
| `BlurTriggersAnimate(clip, amount, seconds, sound)` | Plays an animation to `amount`: 0 is its start, and 1 is its end. |
| `BlurTriggersAnimation(clip, &amount, &aim)` | Tells you how far an animation is. |
| `BlurTriggersHold(part, &degrees, line, shift)` | Turns and moves a part, and holds it there. |
| `BlurTriggersLabel(trigger, texts)` | Changes the text of a trigger. |
| `BlurTriggersSound(sound, part, volume)`, `BlurTriggersLoop(sound, part, volume, pitch)` | Plays a sound one time, or again and again. |
| `BlurTriggersNumbers(numbers, room)` | Gives you the values of the car: speed, revolutions, gear, throttle and more. |

The full declarations are in [src/Plugin.cpp](../src/Plugin.cpp).

## Related guides

| Guide | Subject |
| --- | --- |
| [Shared files](https://github.com/C6G3/BlurAddOns/blob/main/docs/SHARED-FILES.md) | Use animations, sounds and scripts of a different add-on. |
| [Make an add-on car](https://github.com/C6G3/BlurAddOns/blob/main/docs/MAKE-A-CAR.md) | The start for a new car. |
| [Write scripts](https://github.com/C6G3/BlurScriptHook/blob/main/docs/MODDING.md) | Lua for beginners in Blur. |
| [List of all functions](https://c6g3.github.io/BlurScriptHook/) | Each function of the game and of the plugins. |
