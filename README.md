<div align="center">

![Maze Dyno](cover.png)

# 🌴 Maze Dyno 📈

**A dyno on your in-game phone for GTA VI**

![Version](https://img.shields.io/badge/version-0.3.1-ff4fb4)
![Game build](https://img.shields.io/badge/game_build-1.0.2.1-12bdbb)
![ViceHook](https://img.shields.io/badge/ViceHook-0.33.0%2B-7c3a9c)
![Licence](https://img.shields.io/badge/licence-MIT-ffb84d)

[📥 Download](../../releases/latest) · [🔧 Installation](#-installation) · [🏁 Your first run](#-your-first-run) · [🐞 Report a bug](../../issues)

</div>

---

Did that engine swap really make the car faster? Open **Maze Dyno** on your phone, floor it on a long road and see the car's power and torque on a graph. Fit new parts, run it again and compare. 🌅

## 🆕 New in 0.3.1

- Power and torque are no longer far too high after a run at high speed in a high gear. In 0.3.0 one car could show 469 hp in one run and 649 hp in the next.
- Two runs of the same car now give closer results.
- Live power in the HUD is worked out the same way.
- Your kept runs are worked out again, so you don't have to repeat them.

## ✨ What it does

- 📈 **Power graph:** power in hp and torque in Nm over the revs
- ⏱️ **Times:** 0 to 50 and 0 to 100 km/h
- 🔁 **Comparison:** each run is shown next to the one before it in the same car model, with the difference
- 💾 **Kept results:** the last two runs of every car model stay after you close the game
- 🖥️ **HUD:** revs and gear, speed, live power, live torque and your last result. Show what you want in one of five places on the screen

## 🏁 Your first run

1. Get in a car, open the phone and choose **Maze Dyno**.
2. Press select again to start a run, then put the phone away.
3. Stop the car. When the screen says **Ready. Full throttle!**, hold full throttle on a long, flat road through at least two or three gears.
4. Brake. The result shows on the screen and the graph is in the app.

| Page | What it shows | Select |
|---|---|---|
| **Live** | Rev counter, gear, speed and redline | Starts or cancels a run |
| **Graph** | Power, torque, times and the run before | Starts or cancels a run |
| **HUD** | What the HUD shows and where | Switches the chosen line |

Left and right change the page.

## 📋 Requirements

- 🎮 Game build **1.0.2.1**
- 🪝 [**ViceHook**](https://github.com/0x000NULL/vicehook/releases) 0.33.0 or newer
- 📱 **VISE** 1.0.1 is optional. If you have it, the icon needs the two files from the `scripts` folder

Made with VODKA 0.9.2, ViceHook 0.35.0 and VISE 1.0.1. The icon without VISE, other launchers and older ViceHook versions haven't been tested in the game, so reports are welcome.

## 🔧 Installation

1. 📥 Close the game and download the ZIP from [Releases](../../releases/latest).
2. 📂 Copy `MazeDyno.asi` and `MazeDyno.png` from the `mods` folder into the folder that contains `ViceHook.dll`. This is your launcher's mods folder, not the game folder.
3. 📱 If you use VISE, copy `maze_dyno.luau` and `maze_dyno.png` from the `scripts` folder into VISE's `scripts` folder.
4. 🏁 Start the game and open the phone. The icon is a brake disc. It can be on the second page.

Updating or removing the mod? See [INSTALL.txt](INSTALL.txt).

## 💡 Good to know

- Power is worked out from the car's weight, its speed and the slope of the road. What the air takes is added back.
- Use the numbers to compare runs. They can differ from what the game or a real car's data sheet says.
- Compare runs on the same stretch of road. Traffic, bends and wheelspin lower the result.
- Very powerful cars spin their wheels in the low gears. Those revs are then missing from the graph.
- Results are kept for each car model, so two cars of the same model share them.
- Nothing in your car or your save is changed, and the mod never goes online.
- Single-player only.

## 🐞 Something doesn't work?

[Open an issue](../../issues) with the car's name and your `MazeDyno.log`, which is next to the mod. No icon while you use VISE? Check that both files are in VISE's `scripts` folder.

## 🏎️ Want something to measure?

[**Maze Speedworks**](https://github.com/rfg533/MazeSpeedworks) adds engine swaps, drive types, brakes and more to the workshop. The two mods work on their own or together.

## 🛠️ Building from source

You need Visual Studio with C++ and the ViceHook SDK. In the x64 Native Tools prompt, run:

```bat
source\build.cmd C:\path\to\ViceHook\SDK
```

## ❤️ Credits

- 👤 **maze179**: author
- 🪝 **Ethan Aldrich**: [ViceHook](https://github.com/0x000NULL/vicehook) and its SDK (MIT). Its list of game functions comes from the GTA VI NativeDB ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/))
- 🤖 The code and images were made with AI (Claude)

Released under the [MIT licence](LICENSE.txt).

---

<div align="center">
<sub>Unofficial fan-made mod, not affiliated with Rockstar Games or Take-Two Interactive. Contains no game files.</sub>
</div>
