# Building BlurTriggers

You need Visual Studio 2022 with "Desktop development with C++". In PowerShell, in the folder of the project:

```
.\build.ps1                                 builds the plugin and gets the ASI loader, both into the folder dist
.\build.ps1 -Test                           also tries everything that works without the game
.\install.ps1 -Game "[game folder]"         puts them into the game (close it first)
.\install.ps1 -Game "[game folder]" -Remove takes the plugin out again
```

Everything has to be 32-bit, like the game; the build refuses anything else.

GitHub builds every push in the same way. A tag such as `v0.1.0` makes a release out of it, with the text from `docs/releases`.

## How it works

- **Opening:** a car consists of parts, and each has a small matrix that says where it sits, in the car or in the part it hangs on.
  From it the game works out for every picture where the part is. The plugin turns that matrix around the part's hinge, or moves
  it, and whatever hangs on the part comes along: mirror, window and lamp of a door, for example.
- **Hinges** are in the data of every car, because parts rattle after a crash. For lids they are right. Doors get one of the
  plugin's own, upright and just inside of their front edge.
- **Several cars:** whatever is open belongs to its car (`src/Car`) and stays in its mind, also while nobody can use its triggers. The
  player's own car always listens, the one he sits in as well, and any other for some time after he has left it. A car is forgotten
  when the game no longer has it, so at the end of a race nothing of it is left. What a script does with a part means the car whose
  trigger has run it, or else the one he sits in.
- **Other players:** what somebody opens is told to the PCs of all others, through the game's own connection between them, and happens there
  as well: which car of the race, which part, how it goes and how far (`src/Together`). It is said a few times within some seconds, because a
  message may get lost, and every movement of a part has a number, so that the last one counts on all PCs. The game itself does nothing with
  such messages, so nobody needs the plugin. Online nothing is told: the constant `kTellsOnline` in `src/Game.cpp`.
- **Loose parts** are moved by the game's physics. The plugin can let go of a part and fasten it with the two functions the game
  has for that.
- **The pointer:** Windows tells the game's window about every movement of the mouse, and the plugin reads along. From the camera
  it knows the line of sight through the pointer, and how far each trigger is away from it. A trigger that the car itself hides
  can't be used; what else stands in between doesn't count.
- **What one sees** is drawn onto the finished picture with the game's own Direct3D 9 device. The drawings are worked out in
  memory, so there are no picture files.
- **The sounds** are inside the plugin. Direct Sound plays them, louder when the part is near, and from its side.

With `Trace=1` under `[General]` in the ini, the plugin writes once a second into its log where everything is.

## Other plugins

| | |
| --- | --- |
| BlurScriptHook | runs the functions of scripts that triggers name (`BlurScriptHookTrigger`). Its Lua functions `car.open()` and so on come back to `BlurTriggersMove`, `BlurTriggersUse`, `BlurTriggersPosition` and `BlurTriggersSound` |
| BlurAddOns | gives the files that an add-on car brings along (`BlurAddOnsRead`): `BlurTriggers.ini`, and .wav files in the folder `trigger sounds` |

Neither has to be there.

## What is where

| | |
| --- | --- |
| `src/Parts` | the parts of a car: names, hinges, handles, and how they move. Knows nothing about the game, so `tests` can try it |
| `src/Triggers` | which trigger the pointer is at, and the pointer itself. Neither does this |
| `src/Car` | one car of the race: its triggers, and what of it is open. The tests give it one that isn't from the game |
| `src/Together` | what the players of a race tell each other about it |
| `src/Settings` | the ini, that of an add-on car, and the sounds |
| `src/Drawings`, `src/Painter` | bubbles, dots and the pointer: as pictures in memory, and on the screen |
| `src/Sounds` | plays .wav files |
| `src/Input`, `src/Keys` | the mouse and the keys, out of the messages that Windows sends to the game's window |
| `src/Game` | connects all of that with the running game |
| `src/AddOn`, `src/Scripts` | the other plugins |
| `src/game` | the places in `Blur.exe` the plugin uses, and what cars and cameras look like in memory |
| `src/Plugin` | the start, the functions of the game it steps into, and what scripts can call |
| `src/BlurTriggers.ini`, `sounds` | the settings as they are at first, and the sounds. Both are inside the plugin, and so are the licences |
| `tests` | `triggers_test` tries all that works without the game; `drawings_test` and `painter_test` make pictures to look at |
| `tools` | `make_game_bytes.py` notes the first bytes of every function used; `get_loader.ps1` gets the ASI loader |
| `third_party` | [MinHook](https://github.com/TsudaKageyu/minhook), and the licence of the ASI loader |
