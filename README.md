# BlurTriggers

BlurTriggers is a plugin for Blur (2010, PC). With it, you click on the car to open the doors, the bonnet and the boot. It does not change the files of
the game.

![A pointer on the door of a car, and a car with its doors, its bonnet and its boot open](docs/triggers.jpg)

These words have a special meaning in the guides:

| Word | Meaning |
| --- | --- |
| **trigger** | A point on a car that you can click. |
| **add-on** | A folder, or one `.pak` file, with new items for the game, for example a new car. See [BlurAddOns](https://github.com/C6G3/BlurAddOns). |
| `[game folder]` | The folder that contains `Blur.exe`. |

## How to use it

Move the mouse during a race. A pointer shows, and small points show which parts you can open. When the pointer is near a point, you see what a click does.

| You do this | Result |
| --- | --- |
| click with the left button | The part opens. The subsequent click closes it. |
| turn the mouse wheel | The part opens or closes in small steps. |
| do nothing for 3 seconds | The pointer goes away. |

| Subject | Data |
| --- | --- |
| **Parts** | Doors, bonnet (hood), boot (trunk), side windows and mirrors. This is possible in all cars, also while you drive. |
| **Damage** | If a collision released a part, a click attaches it again. |
| **Which cars** | Your own car at all times. A different car after you sat in it, and for one minute after you go out. |
| **Hidden parts** | You cannot click a closed part on the other side of the car. Go to that side. |
| **Steering wheel** | It turns with the hands of the driver in all cars. In the game without this plugin, it does not move. |
| **New cars** | Add-on cars can have more triggers: a roof that opens, knobs and buttons. |

With [BlurAdvancedCamera](https://github.com/C6G3/BlurAdvancedCamera), you can sit in the car, go out of it, and walk around it.

## Install the plugin

Version 1.2 of Blur is necessary.

1. Download the newest `BlurTriggers-….zip` from the [Releases](https://github.com/C6G3/BlurTriggers/releases) page.
2. Close Blur.
3. Unzip the file into `[game folder]`.
4. If Windows shows a message about `winmm.dll`, replace this file.
5. Start Blur.

To install a newer version, do the same steps. Your settings stay.
Versions before 0.6 used the name `dinput8.dll` for `winmm.dll`. If no other mod uses `dinput8.dll`, delete this file.

> [!NOTE]
> The download of [BlurScriptHook](https://github.com/C6G3/BlurScriptHook) contains this plugin and four other plugins. If you installed it, this
> plugin is in your game.

| File | Function |
| --- | --- |
| `[game folder]\winmm.dll` | Loads plugins into the game. This is the 32-bit version of Ultimate ASI Loader. |
| `[game folder]\scripts\BlurTriggers.asi` | The plugin with its sounds. |
| `[game folder]\scripts\BlurTriggers.ini` | Your settings. The plugin makes this file when the game starts for the first time. |

To remove the plugin, delete all files in `[game folder]\scripts` that start with `BlurTriggers`.

## Settings

Open `[game folder]\scripts\BlurTriggers.ini` with a text editor. You can change it while the game runs: save the file, and go back to the game.

| Line | Function | Usual value |
| --- | --- | --- |
| `HideAfter=` | The time in seconds until the pointer goes away. `0`: it stays. | `3.0` |
| `Speed=` | The speed of the pointer. | `1.0` |
| `Size=` | The dimensions of the pointer. | `1.0` |
| `Middle=` | `1`: the center of the screen is the pointer. | `0` |
| `Dots=` | `1`: small points show what you can click. | `1` |
| `Volume=` | The volume of all sounds, from 0 to 1. | `0.8` |
| `StayAwake=` | The time in seconds that you can click a car after you go out of it. | `60` |
| `Together=` | `1`: other players in your local network see what you open, and you see what they open. | `1` |
| `SteeringWheel=` | `1`: the steering wheel turns. | `1` |

After these lines, the file contains all triggers.

## Make your own triggers

| You want to | See |
| --- | --- |
| make a trigger: a button, a knob, a roof that opens | [Make triggers](docs/MODDING.md), with six full examples |
| use a different sound | [Your own sounds](docs/MODDING.md#your-own-sounds) |
| run your own function when you click | [Example 3](docs/MODDING.md#example-3-a-button-that-runs-your-function) and [Write scripts](https://github.com/C6G3/BlurScriptHook/blob/main/docs/MODDING.md) |
| give triggers to your own car | [Make an add-on car](https://github.com/C6G3/BlurAddOns/blob/main/docs/MAKE-A-CAR.md) |
| find a function | [List of all functions](https://c6g3.github.io/BlurScriptHook/#helpers), group "Your car" |

## With other players

| Where you play | What occurs |
| --- | --- |
| local network | All players who have this plugin see and hear what the others open. Version 0.4 or newer is necessary on all PCs. A player without the plugin sees closed doors. |
| online | Not possible while plugins are active. See [Online play](#online-play). |

## Online play

You cannot play online while plugins are active. If you select **online** in the multiplayer menu, Blur shows this message:

![The message "ASI loader detected" in the menu of Blur](docs/online.jpg)

To play online:

1. Close Blur.
2. In `[game folder]`, change the name `winmm.dll` to `winmm.dll.bak`. All plugins are then off.
3. Start Blur.

To use the plugins again, close Blur, and remove `.bak` from the name. Single player, split-screen and the local network are always possible.

## If something is incorrect

First, open `[game folder]\scripts\BlurTriggers.log`. The plugin writes this file again each time the game starts.

| What you see | Cause | What you do |
| --- | --- | --- |
| There is no log file. | The game did not load the plugin. | Put `winmm.dll` from the zip file next to `Blur.exe` again. Blur is a 32-bit program. A 64-bit `winmm.dll` does not work. |
| "This is not the Blur.exe the plugin was made for" | Your game does not have version 1.2. | Install version 1.2 of Blur. |
| A trigger does nothing. | The log tells you the cause. | See [If a trigger does not work](docs/MODDING.md#if-a-trigger-does-not-work). |
| There is no trigger for the window next to the driver. | The game does not show this window in your own car. | This is correct. |

If this does not help you, [write to us](https://github.com/C6G3/BlurTriggers/issues), and add the log file.

## Thanks

- [ThirteenAG](https://github.com/ThirteenAG/Ultimate-ASI-Loader) made Ultimate ASI Loader, the `winmm.dll` in the zip file
  ([license](third_party/ultimate-asi-loader/LICENSE.txt)).
- [TsudaKageyu](https://github.com/TsudaKageyu/minhook) made MinHook ([license](third_party/minhook/LICENSE.txt)).
- Joseph SARDIN recorded the sounds. You can use his recordings for all purposes: [bigsoundbank.com](https://bigsoundbank.com).
- The programmers of BeamNG.drive had the first idea to click on a car.

Blur is the property of Activision. This project contains no files of the game. To build the plugin, see [docs/BUILDING.md](docs/BUILDING.md).
