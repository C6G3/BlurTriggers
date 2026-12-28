# BlurTriggers

Open the doors, the bonnet and the boot of your car in Blur (2010, PC) with the mouse. No file of the game is changed.

![Opening the door and the bonnet of a Bugatti Chiron, and a Viper with everything open](docs/triggers.jpg)

## In the game

In a race, move the mouse: a pointer appears, and small dots show what can be opened. Bring the pointer close to one of them, and
a bubble says what it does.

| | |
| --- | --- |
| **left click** | opens it, or shuts it again |
| **mouse wheel** | the same, bit by bit |

That goes for doors, bonnet, boot, side windows and mirrors, in the game's own cars and in new ones, standing or at full speed,
and you hear them. When a crash has loosened something, a click fastens it again. Three seconds after you have left the mouse
alone, the pointer is gone.

**Your own car** is always ready for that, also when you stand beside it or sit in another one. **Other cars** are once you have sat in
them, and for a minute after you have left. What you have opened stays open until you shut it, whichever car it is, as long as the race
lasts.

**Some new cars can do more:** a roof that folds itself away, for example. Point at it and click, as with a door. Or knobs that you turn
with the mouse wheel and press with a click: the bubble shows both. The fan of the climate blows as hard as you set it, and you hear it.

**The steering wheel turns** with the driver's hands, in every car. In the game itself it stands still.

**With other players** in your local network, everybody who has this plugin sees and hears what the others open: on their own
cars, and on yours when they ride along with you. For that everybody should have 0.4 or newer. Online only you see your doors open.

With [BlurAdvancedCamera](https://github.com/C6G3/BlurAdvancedCamera) you can look around your car while the right mouse button is
held, and sit in it: the doors open from inside, too. With its version 0.3 or newer you can also get out, walk around your car, and get
into others.

## Install

1. Close Blur and unpack the zip into `[game folder]`, the folder where `Blur.exe` is. If Windows asks whether to replace
   `dinput8.dll`, say yes.
2. Start the game.

That's all. These are there now:

| | |
| --- | --- |
| `[game folder]\dinput8.dll` | the ASI loader, which loads plugins into the game |
| `[game folder]\scripts\BlurTriggers.asi` | the plugin, with its sounds |
| `[game folder]\scripts\BlurTriggers.ini` | your settings. The plugin writes this file when the game starts for the first time |

An update goes the same way, and your settings stay.

You need version 1.2 of Blur. To take the plugin out again, delete everything called `BlurTriggers` in `[game folder]\scripts`.

## Settings

Open `[game folder]\scripts\BlurTriggers.ini` with any text editor. Every line is explained in there: how large and how fast the
pointer is and how long it stays, the dots, how loud everything is, how long other cars stay ready after you have left them, whether
other players see what you open, whether the steering wheel turns, and for every trigger its text, its colour, its size and its place. You can change that while the game runs: save the file, go back into the game, and it is done.

**Other sounds:** make a folder `[game folder]\scripts\BlurTriggers`, and put a `.wav` file into it that has the name of the one it
shall replace, for example `door open.wav`. The names are in the settings.

**Something else than opening:** with [BlurScriptHook](https://github.com/C6G3/BlurScriptHook) 0.10 or newer, a trigger can run a
function of one of your Lua scripts, and that can be anything.

**New cars:** a car for [BlurAddOns](https://github.com/C6G3/BlurAddOns) can bring triggers, sounds and movements of its own. They
count for this car only, and what it doesn't say is as in every other car. Take BlurAddOns 0.14 or newer for that.

## Good to know

- **What is on the far side of the car stays hidden** while it is shut: the left door's dot doesn't show through the car when you
  stand at the right door, and the bonnet doesn't show from behind. Walk around, and it is there. What is open shows from both sides, so you
  can shut it again from either seat. The plugin uses the outlines of the cabin and panels, so curved edges are approximate.
- Nobody else needs the plugin for a race with you. Players who don't have it see all doors shut.
- What a trigger does with a script happens on your own PC, except for the doors that the script opens. In a race online BlurScriptHook
  doesn't run scripts; your doors work there, but the plugin tells the other players nothing. The servers belong to others, who are strict
  about cheating, and nobody shall lose his account over a door.
- Doors and lids are tried with two players on a local network. If you play with more, please
  [say how it went](https://github.com/C6G3/BlurTriggers/issues).
- The game itself leaves out the side window next to the driver of your car, so there is nothing to click there.
- In some cars a lid turns around a point a little beside its edge. That is where the game has its hinge; it never opens that wide
  by itself.

## If something is wrong

Look into `[game folder]\scripts\BlurTriggers.log`. The plugin writes it anew whenever the game starts.

- **There is no such file:** the plugin wasn't loaded. Take `dinput8.dll` from the zip once more, it belongs next to `Blur.exe`.
  Blur is a 32-bit game; with a 64-bit `dinput8.dll` nothing happens at all.
- **"This is not the Blur.exe the plugin was made for":** the game isn't version 1.2. The plugin stays switched off then.
- **A trigger does nothing:** the log says why, for example that there is no such script, or no such function in it.
- **Something else?** [Write it down here](https://github.com/C6G3/BlurTriggers/issues), with the log.

## Thanks

[ThirteenAG](https://github.com/ThirteenAG/Ultimate-ASI-Loader) for Ultimate ASI Loader, the `dinput8.dll` in the zip
([licence](third_party/ultimate-asi-loader/LICENSE.txt)), [TsudaKageyu](https://github.com/TsudaKageyu/minhook) for MinHook
([licence](third_party/minhook/LICENSE.txt)), and Joseph SARDIN for the recordings behind the sounds, which he
gives away for any use at [bigsoundbank.com](https://bigsoundbank.com). The makers of BeamNG.drive had the idea of clicking things in
a car long before.

Blur belongs to Activision. This project contains no files of the game. To build the plugin yourself, see
[docs/BUILDING.md](docs/BUILDING.md).
