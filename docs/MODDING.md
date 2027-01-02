# Make triggers

A **trigger** is a point on a car that you can click. It can open a door, play an animation, or run a function that you write. This guide shows how
to make a trigger, with full examples. Each example has a table that describes all its items.

- [Before you start](#before-you-start)
- [How to write the file](#how-to-write-the-file)
- [How a trigger works](#how-a-trigger-works)
- [Example 1: Move the trigger of a door](#example-1-move-the-trigger-of-a-door)
- [Example 2: A roof that opens](#example-2-a-roof-that-opens)
- [Example 3: A button that runs your function](#example-3-a-button-that-runs-your-function)
- [Example 4: A knob that you turn and press](#example-4-a-knob-that-you-turn-and-press)
- [Example 5: A door that stays loose](#example-5-a-door-that-stays-loose)
- [Example 6: A trigger for a car of the game](#example-6-a-trigger-for-a-car-of-the-game)
- [Example 7: Many buttons in one group](#example-7-many-buttons-in-one-group)
- [Your own sounds](#your-own-sounds)
- [All names in a trigger](#all-names-in-a-trigger)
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
| `[game folder]\scripts\BlurTriggers.json` | all cars |
| `[game folder]\scripts\BlurTriggers\<name of the car>.json` | one car of the game |
| `BlurTriggers.json` in an add-on | the car of this add-on |

You can change these files while the game runs. Save the file, and go back to the game. The plugin then reads it again.

## How to write the file

The file is a text file in the JSON format. This is a full file with one trigger:

```json
{
    // This line is a comment.
    "triggers": {
        "Left door": { "part": "Door Left", "text": "Open door | Close door", "function": "open" }
    }
}
```

The rules for the brackets, commas and quotation marks are the same for all plugins:
[How to write the file](https://github.com/C6G3/BlurAddOns/blob/main/docs/ADD-ON-SETTINGS.md#how-to-write-the-file).

The subsequent examples show only the group `triggers`. Put it between `{` and `}`, as in this example.

**If there is an error,** `[game folder]\scripts\BlurTriggers.log` shows the file, the number of the line, and the names that are possible there.

## How a trigger works

This trigger is in `[game folder]\scripts\BlurTriggers.json`:

```json
"triggers": {
    "Left door": { "part": "Door Left", "text": "Open door | Close door", "function": "open" }
}
```

| Item | Function |
| --- | --- |
| `"Left door"` | The name of the trigger. It is your decision. |
| `"part": "Door Left"` | Puts the trigger on this part of the car. The name of the part in the 3D model is `e_door_left`. If a car does not have this part, it does not get the trigger. |
| `"text"` | The text near the pointer. The first text shows when the door is closed, and the second text when it is open. |
| `"function": "open"` | What occurs when you click. `open` opens the part, or closes it. |

**Why is there no `script`?** Because `open` is a function of the plugin. It is the only one. Its result is different for each type of trigger:

| The trigger has | `"function": "open"` does this |
| --- | --- |
| `"part": "Door Left"` | The door turns 65 degrees and plays `door open.wav`. |
| `"part": "Bonnet"` | The bonnet (hood) turns 55 degrees. |
| `"part": "Boot"` | The boot (trunk) turns 60 degrees. |
| `"part": "Mirror Left"` | The mirror folds with a motor. |
| `"part": "Window Left"` | The window moves down into the door with a motor. Its glass turns to a vertical position, thus it stays in the door. |
| a different `part` | The part turns 30 degrees. |
| `"clip": "roof.cycle"` | The plugin plays an animation. See [example 2](#example-2-a-roof-that-opens). |

With `open`, a click does the full movement, and the mouse wheel does it in small steps.

All other functions are yours: you write them in a Lua script, and `script` is necessary. See [example 3](#example-3-a-button-that-runs-your-function).

## Example 1: Move the trigger of a door

The plugin calculates where the trigger of a door is. If the position is not correct on your car, write a better position into `BlurTriggers.json` of your
add-on:

```json
"triggers": {
    "Left door": {
        "point": { "outside": [-0.95, 0.32, -0.17], "inside": [-0.74, 0.45, 0.45] }
    }
}
```

| Item | Function |
| --- | --- |
| `"Left door"` | The same name as in `[game folder]\scripts\BlurTriggers.json`. The plugin then changes this trigger, and does not make a new one. |
| `"outside"` | The position when you are not in the car, in meters from the center of the car: right, up, forward. A negative number is left, down or back. |
| `"inside"` | The position when you sit in the car. |

**Why are `part`, `text` and `function` not here?** Because the trigger has the same name, these items stay as they are in the file for all cars. Write
only the items that are different.

## Example 2: A roof that opens

A roof usually has more than one part, and each part has a different movement. You make this movement as an animation (`.cycle`) in
[Blender](https://github.com/C6G3/Blur-Model-Tools). Put it into the folder `animations` of your add-on. Then add this trigger:

```json
"triggers": {
    "Roof": { "part": "Wing Top", "text": "Open roof | Close roof", "clip": "roof.cycle", "function": "open" }
}
```

| Item | Function |
| --- | --- |
| `"part": "Wing Top"` | The part that you click. Here, this part of the roof has the name `e_Wing_Top` in the 3D model. |
| `"clip": "roof.cycle"` | The animation. The plugin finds `animations\roof.cycle` in your add-on. |
| `"function": "open"` | Plays the animation to its end. The subsequent click plays it back to its start. |

`"clip": "roadster/roof.cycle"` plays the animation of the add-on `roadster`. See [Shared files](https://github.com/C6G3/BlurAddOns/blob/main/docs/SHARED-FILES.md).

## Example 3: A button that runs your function

This button in the cabin plays a horn. It uses two files.

`BlurTriggers.json` in your add-on:

```json
"triggers": {
    "Horn": {
        "point": [-0.35, 0.45, 0.60], "view": "inside", "reach": 0.05,
        "text": "Horn", "script": "buttons.lua", "function": "horn"
    }
}
```

`lua\buttons.lua` in your add-on:

```lua
function horn(part, event, amount, trigger)
    car.sound("horn.wav", "Bonnet", 0.8)
end
```

| Item | Function |
| --- | --- |
| `"point"` | The position of the button. One list is for the two views. There is no `part`, thus the trigger is on the car itself and does not move. |
| `"view": "inside"` | You can click the button only when you sit in the car. With `"outside"`, you can click it only when you are not in the car. |
| `"reach": 0.05` | How near the pointer must be, in meters. Use a small number when there are many buttons. |
| `"script": "buttons.lua"` | The script. The plugin finds `lua\buttons.lua` in your add-on first, then in `[game folder]\scripts\BlurScriptHook`. |
| `"function": "horn"` | The function in this script. Its name is your decision. It must be the same in the two files. |

Your function gets four values:

| Value | Meaning | Example |
| --- | --- | --- |
| `part` | the part of the trigger. It is empty when the trigger has no `part`. | `"Door Left"` |
| `event` | what you did | `"left"`, `"right"`, `"middle"`, `"wheel"`, `"key"`, or `"release"` for the function from `release` |
| `amount` | how far you turned the mouse wheel. A negative number is a turn to you. | `1` |
| `trigger` | the name of the trigger | `"Horn"` |

You do not have to use all of them. This function uses none.

[`car.sound(file, part, volume)`](https://c6g3.github.io/BlurScriptHook/#car.sound) plays a sound from the position of a part. These functions are also frequently in the script of a
trigger:

| Function | What it does |
| --- | --- |
| [`car.usual(part, event, amount)`](https://c6g3.github.io/BlurScriptHook/#car.usual) | The same as `"function": "open"`. Use it when your function must do something more. |
| [`car.label(trigger, text)`](https://c6g3.github.io/BlurScriptHook/#car.label) | Changes the text of the trigger. |
| [`electrics.toggle(name)`](https://c6g3.github.io/BlurScriptHook/#electrics.toggle) | Sets the hazard lights, the headlights, the underglow or the siren to on or off. See [Shared values](https://github.com/C6G3/BlurAddOns/blob/main/docs/SHARED-VALUES.md). |

Functions that open parts, play animations and set lamps to on or off:
[Move parts of your car](https://github.com/C6G3/BlurScriptHook/blob/main/docs/MODDING.md#example-6-move-parts-of-your-car).

### A button that operates while you hold it

The horn in example 3 plays its sound one time for each click. A horn usually operates while you hold the button. For this, the trigger has a second
function, which runs when you release the button:

```json
"triggers": {
    "Horn": {
        "part": "SteeringWheel", "point": { "inside": [-0.39, 0.41, 0.52] }, "view": "inside", "reach": 0.03,
        "text": "Horn", "script": "buttons.lua", "function": "horn_on", "release": "horn_off"
    }
}
```

```lua
function horn_on()
    electrics.values.horn = true
end

function horn_off()
    electrics.values.horn = false
end
```

| Item | Function |
| --- | --- |
| `"part": "SteeringWheel"` | The trigger is on the steering wheel, and it turns with the steering wheel. |
| `"inside"` | The position when you sit in the car: the center of the steering wheel. |
| `"function": "horn_on"` | Runs when you push the button of the mouse. |
| `"release": "horn_off"` | Runs when you release the button. The pointer does not have to be on the trigger at that moment. |
| [`electrics.values.horn`](https://github.com/C6G3/BlurAddOns/blob/main/docs/SHARED-VALUES.md) | The horn of the car. `true` starts it, and `false` stops it. [BlurAddOns](https://github.com/C6G3/BlurAddOns) is necessary. |

`release` operates with the buttons `"left"` and `"middle"`, and with a `key`.

## Example 4: A knob that you turn and press

One trigger can have more than one function. The pointer then shows a text for each of them.

```json
"triggers": {
    "Temperature": {
        "point": [0.012, 0.403, 0.741], "view": "inside", "reach": 0.022,
        "script": "climate.lua", "button": "wheel", "function": "turn",
        "more": {
            "Reset": { "button": "left", "function": "reset" }
        }
    }
}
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

| Item | Function |
| --- | --- |
| `"button": "wheel"` | The first function runs when you turn the mouse wheel. |
| `"more"` | The group for all other functions of this trigger. |
| `"Reset"` | The second function. Its name is also its text near the pointer. It runs when you click with the left button. |
| `car.label(trigger, text, text2)` | Shows the new temperature near the pointer. The second text is for the second function. |

There is no `text` in this trigger. Thus the pointer shows its name, `Temperature`, until the script changes it.

An item in `more` uses the `script` and the `function` of the trigger if it does not have its own. The value `event` then tells the function what the player did.

## Example 5: A door that stays loose

This function releases a door. The door then moves while you drive:

```json
"triggers": {
    "Right door": { "text": "Loosen door | Close door", "script": "buttons.lua", "function": "loosen" }
}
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
| `"script"`, `"function"` | Replace `"function": "open"` of the trigger for all cars. |
| [`car.is_open(part)`](https://c6g3.github.io/BlurScriptHook/#car.is_open) | `true` when the part is open, or when it moves to its open position. |
| [`car.loosen(part, degrees)`](https://c6g3.github.io/BlurScriptHook/#car.loosen) | Releases the part. The physics of the game move it, up to 40 degrees. |
| [`car.close(part)`](https://c6g3.github.io/BlurScriptHook/#car.close) | Closes the part and holds it. |

## Example 6: A trigger for a car of the game

1. Make the folder `[game folder]\scripts\BlurTriggers`.
2. In it, make a file with the name of the car, for example `Dodge_Challenger_Stock.json`.
3. Write your triggers into this file. This is the full file:

```json
{
    "triggers": {
        "Boot": { "text": "Open trunk | Close trunk", "bubble": { "colour": "FF7A1C" } }
    }
}
```

| Item | Function |
| --- | --- |
| `"Boot"` | The name of a trigger from the file for all cars. Thus this file changes that trigger. |
| `"bubble"` | The group for the text and the point: their color and their dimensions. |
| `"FF7A1C"` | A color, as on web pages: red, green and blue. This is orange. |

[26Viewer](https://github.com/C6G3/26Viewer) shows the names of the cars in `models\vehicles`.

As an alternative, add a list of cars to a trigger in `[game folder]\scripts\BlurTriggers.json`: `"cars": ["Dodge_Challenger_Stock", "roadster"]`. The trigger is then only in these cars.

## Example 7: Many buttons in one group

If some triggers have the same values, write these values only one time. Put them into the group `groups`. Each trigger then contains only the name of its group,
and the values that are different. This is a full file with three buttons in the cabin:

```json
{
    "groups": {
        "Light buttons": {
            "view": "inside", "reach": 0.018, "script": "lights.lua", "function": "switch", "bubble": { "size": 0.5 }
        }
    },
    "triggers": {
        "headlights": { "group": "Light buttons", "point": [-0.52, 0.41, 0.62], "text": "Headlights" },
        "hazard": { "group": "Light buttons", "point": [0.00, 0.41, 0.70], "text": "Hazard lights" },
        "underglow": { "group": "Light buttons", "point": [0.04, 0.41, 0.70], "text": "Underglow" }
    }
}
```

`lua\lights.lua` in your add-on:

```lua
function switch(part, event, amount, trigger)
    electrics.toggle(trigger)
end
```

| Item | Function |
| --- | --- |
| `"groups"` | The values that more than one trigger uses. A group is not a trigger: you cannot click it. |
| `"Light buttons"` | The name of a group. It is your decision. |
| `"view"`, `"reach"`, `"script"`, `"function"`, `"bubble"` | All triggers of this group get these values. If a trigger has its own value, its own value is used. |
| `"group": "Light buttons"` | This trigger is in the group `Light buttons`. |
| `"headlights"`, `"hazard"`, `"underglow"` | The names of the triggers. Here, they are also the names of [shared values](https://github.com/C6G3/BlurAddOns/blob/main/docs/SHARED-VALUES.md). Thus one function is sufficient for the three buttons. |
| [`electrics.toggle(trigger)`](https://c6g3.github.io/BlurScriptHook/#electrics.toggle) | Sets the lamps with this name to on or off. [BlurAddOns](https://github.com/C6G3/BlurAddOns) is necessary. |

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

## All names in a trigger

| Name | Function | Permitted values | If it is not there |
| --- | --- | --- | --- |
| `part` | The part of the car. | [a name of a part](#the-names-of-the-parts) | The trigger is on the car itself, at `point`. |
| `text` | The text near the pointer: closed, then open, with a vertical line between them. | a text | the name of the trigger |
| `function` | The function. | `"open"`, or a function of the script | The trigger does nothing, and the log tells you about it. |
| `script` | The script with the function. | a `.lua` file | The function is `open`. |
| `clip` | The animation for `open`. | a `.cycle` file | `open` moves the part. |
| `button` | What you do with the mouse. Use a list for two or more: `["left", "wheel"]`. | `"left"`, `"right"`, `"middle"`, `"wheel"` | `"left"`. For `open`: `["left", "wheel"]` |
| `key` | A key that does the same as a click. | `"E"`, `"F6"`, `"SPACE"` | no key |
| `release` | The function that runs when you release the button or the key. | a function of the script | Nothing occurs when you release it. |
| `more` | More functions, each with a name. An item can contain `text`, `button`, `key`, `script`, `function` and `release`. `button` or `key` is necessary. See [example 4](#example-4-a-knob-that-you-turn-and-press). | a group | one function |
| `point` | The position, in meters from the center of the car: right, up, forward. | a list, or `{ "outside": […], "inside": […] }` | The plugin calculates it from the part. |
| `hinge` | The axis of the part: a point on it, and its direction. | `{ "point": […], "axis": […] }` | the hinge from the game |
| `view` | Where you must be. | `"inside"`, `"outside"` | the two of them |
| `reach` | How near the pointer must be, in meters. | 0.005 to 5 | `0.35`. Mirrors and windows: `0.18`. In the cabin, or without `part`: `0.06` |
| `distance` | How near you must be, in meters. | 0.1 to 100 | `9`. Mirrors and windows: `5`. In the cabin, or without `part`: `1.5` |
| `bubble` | `colour`: the color of the text and the point. `size`: their dimensions, 0.1 to 4. | `{ "colour": "28A8FF", "size": 1 }` | `"28A8FF"` and `1` |
| `cars` | Only for these cars. | a list with names of cars | all cars |
| `group` | The trigger gets all values of this group. See [example 7](#example-7-many-buttons-in-one-group). | a name from `groups` | The trigger has only its own values. |

A name that the plugin does not know is an error. `BlurTriggers.log` tells you about it.

## The names of the parts

A name has a type and usually a position: `Door Left`. In the 3D model, it is `e_door_left`. Capital letters, spaces and `_` are not important.

The guide [Parts](https://github.com/C6G3/Blur-Model-Tools/blob/main/docs/PARTS.md#the-names-of-the-parts) of the add-on for Blender contains all names, and it tells you what
each part does. It also tells you which names are from the game, and which names operate only with the plugin BlurAddOns. Without that plugin, no trigger finds them. An example
is `Extra Flap`: `Extra …` is for all parts that your script moves.

**Windows.** The game does not show the window next to the driver in the car of the player. With BlurTriggers, this window is there, and it is closed. You open it as the other windows.

## If a trigger does not work

Open `[game folder]\scripts\BlurTriggers.log`. The plugin writes this file again each time the game starts.

| What you see | Cause | What you do |
| --- | --- | --- |
| There is no point on the car. | The car does not have the part, or the point is on the side that you cannot see. | Look at the names of the parts in the 3D model. Go to the other side of the car. |
| The log shows a number of a line, and "here a comma or } is missing". | The structure of the file has an error. The plugin ignores the full file. | Look at this line, and at the line before it. |
| "the plugin has no function …, only "open"" | `script` is missing. | Add `script` with the name of your script. |
| "the function "open" needs a "part" that can be opened, or a "clip"" | The trigger has no `part` and no `clip`. | Add one of them. |
| The log tells you that a script or a function is missing. | The name is not the same in the two files, or the script is in an incorrect folder. | Press F8 in the game, and type `scripts`. |
| The sound is missing. | The file is not a `.wav` file with 16 bits, or its name is different. | Look at the name in the log. |

## For your own plugin (C++)

BlurTriggers exports these functions. Get them with `GetProcAddress`. They are for the car of the player. They give you `1` when it is done, `0` when the
car does not have the part, and `-1` when the name is incorrect.

| Function | What it does |
| --- | --- |
| `BlurTriggersMove(part, action, amount, seconds, sound)` | Opens, moves or releases a part. `action` is `"open 65"`, `"slide 0 -0.3 0"`, `"loosen 40"` or `""` for the usual movement. `amount` is 0 for closed and 1 for open. |
| `BlurTriggersUse(part, isWheel, notches)` | Does the same as `"function": "open"`. |
| `BlurTriggersPosition(part, &amount, &aim)` | Tells you how far a part is open, and where it goes: 0 to 1. |
| `BlurTriggersAnimate(clip, amount, seconds, sound)` | Plays an animation to `amount`: 0 is its start, and 1 is its end. |
| `BlurTriggersAnimation(clip, &amount, &aim)` | Tells you how far an animation is. |
| `BlurTriggersHold(part, &degrees, line, shift)` | Turns and moves a part, and holds it there. |
| `BlurTriggersLabel(trigger, texts)` | Changes the text of a trigger. |
| `BlurTriggersSound(sound, part, volume)`, `BlurTriggersLoop(sound, part, volume, pitch)` | Plays a sound one time, or again and again. |
| `BlurTriggersNumbers(numbers, room)` | Gives you the values of the car: speed, revolutions, gear, throttle and more. |

The full declarations are in [src/Plugin.cpp](../src/Plugin.cpp).

All guides for an add-on: [Make your own add-on](https://github.com/C6G3/BlurAddOns#make-your-own-add-on).
