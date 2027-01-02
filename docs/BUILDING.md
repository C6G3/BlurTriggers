# Build BlurTriggers

This guide is for developers. A player does not build the plugin: the [Releases](https://github.com/C6G3/BlurTriggers/releases) contain all files.

`[game folder]` is the folder that contains `Blur.exe`.

## Build and install

Visual Studio 2022 with **Desktop development with C++** is necessary.

1. Open PowerShell in the folder of the project.
2. Build the plugin:

   ```powershell
   .\build.ps1 -Test
   ```

   The plugin and the ASI loader are then in the folder `dist`. With `-Test`, a program also examines all functions that operate without the game.
3. Close the game.
4. Put the files into the game:

   ```powershell
   .\install.ps1 -Game "[game folder]"
   ```

To remove the plugin, close the game, and use this command:

```powershell
.\install.ps1 -Game "[game folder]" -Remove
```

The game is a 32-bit program. Thus all files must be 32-bit. If a file is not 32-bit, the build stops with an error.

## How the plugin operates

### Parts that open

A car has many parts. Each part has a matrix with its position in the car, or in the part to which it is attached. The game uses these matrices for
each picture. To open a part, the plugin turns its matrix around the hinge, or moves it. All items that are attached to the part move with it, for
example the mirror, the window and the lamp of a door.

The data of each car contains hinges, because parts move after a crash. The plugin uses these hinges for lids. A door gets a hinge from the plugin:
it is vertical, and immediately behind the front edge of the door.

The glass of a window is not vertical: its top is nearer to the center of the car. If the glass moves only down, a large part of it comes out of the door. Thus the plugin also turns
the glass to a vertical position while it moves down. The axis of this turn is far from the glass, and the glass always moves through the same slot (`wayIntoTheDoor` in `src/Parts.cpp`).

When the game makes a car, it hides the window next to the driver. The plugin shows this window again (`putBackTheGlass` in `src/Game.cpp`).

The physics of the game moves loose parts. The game has two functions that make a part loose and attach it again. The plugin uses them.

### More than one car

`src/Car` contains the triggers and the open parts of one car. The plugin keeps this data until the game removes the car, for example at the end of a
race. You can use the triggers of these cars:

- the car of the player
- the car in which the player sits
- a car that the player left a short time before

A script changes the car whose trigger started it. If no trigger started the script, it changes the car in which the player sits.

### Other players in a local network

When a player opens a part, the plugin tells the other PCs. It uses the network connection of the game (`src/Together`). The part then moves on all PCs.

- Each message contains the car, the part, the type of movement, and how far the part opens.
- The plugin sends each message more than one time, because some messages do not get to the other PCs.
- Each movement has a number. All PCs use the movement with the highest number.
- The game ignores these messages. Thus it is not necessary that all players have the plugin.
- Online, the plugin does not send messages. See `kTellsOnline` in `src/Game.cpp`.

### The pointer

Windows tells the window of the game about each movement of the mouse, and the plugin reads these messages. The camera of the game gives the line
from the eye through the pointer. The plugin calculates the distance between this line and each trigger. If a part of the car is in front of a trigger, you
cannot use this trigger. Other objects have no effect.

### Drawings and sounds

The plugin puts the pointer, the dots and the labels on the finished picture. For this, it uses the Direct3D 9 device of the game. It calculates the drawings in
memory, thus there are no picture files.

The sounds are in the plugin, and DirectSound plays them. A sound is louder when its part is near, and it comes from the side of the part.

## Find a problem

1. In `[game folder]\scripts\BlurTriggers.json`, write `"trace": true,` into the line after the first `{`.
2. Start the game and a race.
3. Read `[game folder]\scripts\BlurTriggers.log`.

The plugin writes the positions of all items into this file one time each second.

## Functions for other plugins

BlurTriggers also operates without the other plugins.

| Plugin | What it adds |
| --- | --- |
| BlurScriptHook | It starts the Lua functions whose names are in a trigger. It also gives scripts functions such as [`car.open`](https://c6g3.github.io/BlurScriptHook/#car.open). |
| BlurAddOns | It gives the files of an add-on car: `BlurTriggers.json`, animations and sounds. |

`src/Plugin.cpp` contains all functions that `BlurTriggers.asi` exports. BlurScriptHook uses them:

| Function | What it does |
| --- | --- |
| `BlurTriggersMove` | Opens or closes a part. |
| `BlurTriggersUse` | Does the same as a click on a part, or a turn of the mouse wheel. |
| `BlurTriggersPosition` | Gives how far a part is open. |
| `BlurTriggersAnimate` | Plays an animation. |
| `BlurTriggersAnimation` | Gives the position of an animation. |
| `BlurTriggersHold` | Holds a part at an angle, for example a needle. |
| `BlurTriggersLabel` | Changes the text of a label. |
| `BlurTriggersNumbers` | Gives the numbers of the car, for example its speed. |
| `BlurTriggersSound`, `BlurTriggersLoop` | Play a sound one time, or continuously. |

## The folders of the project

| Folder or file | Contents |
| --- | --- |
| `src/Parts` | the parts of a car: names, hinges, handles and movements |
| `src/Triggers` | the triggers, and which trigger is below the pointer |
| `src/Clip` | the animations (`.cycle` files) |
| `src/Car` | one car of the race with its triggers and its open parts |
| `src/Together` | the messages between the PCs in a local network |
| `src/Settings` | the `BlurTriggers.json` of the player, and of an add-on car |
| `src/SettingsTree.hpp` | reads `.json` files, and tells the user which line has an error. This file is the same in all five plugins. If you change it, copy it into the others. |
| `src/Shared`, `src/BlurFiles.hpp` | the shared files of all add-ons |
| `src/Drawings`, `src/Painter` | the labels, the dots and the pointer |
| `src/WavSounds.hpp` | the sounds |
| `src/Input`, `src/Keys` | the mouse and the keys |
| `src/Game` | the connection between all these files and the game |
| `src/AddOn`, `src/Scripts` | the connection with BlurAddOns and BlurScriptHook |
| `src/game` | the addresses in `Blur.exe`, and the structure of cars and cameras in memory |
| `src/OnlineLock.hpp` | the message that prevents online play |
| `src/Plugin` | the start of the plugin, and the functions for other plugins |
| `src/BlurTriggers.json`, `sounds` | the settings and the sounds. The build puts them into the plugin. |
| `tests` | `triggers_test` examines the functions. `drawings_test` and `painter_test` make pictures that a person examines. |
| `tools` | `make_game_bytes.py` writes down the first bytes of each function that the plugin uses. `get_loader.ps1` gets the ASI loader. |
| `third_party` | [MinHook](https://github.com/TsudaKageyu/minhook), and the license of the ASI loader |

`src/Parts`, `src/Triggers` and `src/Car` do not use the game directly. Thus the tests can use them without the game.

## Make a release

1. Write the new version into `CMakeLists.txt`.
2. Write the changes into `docs/releases/v<version>.md`. GitHub shows this text on the page of the release.
3. Commit the files, and push them to `main`.
4. Push a tag with the name of the version, for example `v0.7.0`.

`.github/workflows/release.yml` then makes the `.zip` file and the release.

## The ASI loader

The ASI loader is not in this repository. `tools/get_loader.ps1` gets the 32-bit version from an official release of
[Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader), and compares its checksum. Then it changes the name from `dinput8.dll` to
`winmm.dll`. Other mods for Blur use the name `dinput8.dll`, and AMAX uses the name `d3d9.dll`.
