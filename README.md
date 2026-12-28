<div align="center">

![Maze Dyno](cover.png)

# 🌴 Maze Dyno 📈

**A dyno on your in-game phone for GTA VI**

![Version](https://img.shields.io/badge/version-0.6.0-ff4fb4)
![Game build](https://img.shields.io/badge/game_build-1.0.2.1-12bdbb)
![ViceHook](https://img.shields.io/badge/ViceHook-0.33.0%2B-7c3a9c)
![Licence](https://img.shields.io/badge/licence-MIT-ffb84d)

[📥 Download](../../releases/latest) · [🔧 Installation](#-installation) · [🏁 Your first run](#-your-first-run) · [🐞 Report a bug](../../issues)

</div>

---

Did that engine swap really make the car faster? Open **Maze Dyno** on your phone, floor it on a long road and see the car's power and torque on a graph. Fit new parts, run it again and compare. 🌅

## 🆕 New in 0.6.0

- A new look for the app and the HUD, in the style of the workshop. Bigger numbers, clearer tabs and bars that show the difference between two runs.
- Headings and numbers use the game's own font.
- Sounds in the app and for the start lights. Change the volume or turn them off on the Setup page, which was called Settings.
- A run that ended before the engine showed its full power is marked with a plus, like 420+ hp. The app tells you to change up once more and doesn't compare that power with other runs.
- New place for the HUD: middle right.
- The Cars page shows a car's year under its name.
- Saving no longer holds the game up.

## 🔄 New in 0.5.1

- The update inside the app works now. In 0.4.0 and 0.5.0 it downloaded the new version but couldn't put it in place.
- When a new version is out, the app shows it as soon as you open it. Choose Download or Ignore.
- The version and the author are shown at the bottom of the app.

## 🚦 New in 0.5.0

- Start lights: put the phone away, wait for green and see your reaction time. A false start is shown too, but your times still count.
- Live results: 0 to 100, 100 to 200, the quarter mile and braking pop up on the screen as you do them, with the difference to your baseline or last run.
- Records: the best results of every car model are kept, and the screen tells you when you beat one.
- New Cars page: all the cars you have tested, sorted by power, 0 to 100, quarter mile or braking.
- Units: km/h with hp or kW, or mph with hp and lb-ft. In mph you get 0 to 30, 0 to 60, 60 to 120 and braking from 60.
- A big START RUN button, and a clear mark on the screen while a run is measured.
- The HUD background can be made see-through, and the HUD hides while the car is parked in a workshop.
- A start that never gets to 50 km/h no longer counts as a run.

## ✨ What it does

- 📈 **Power graph:** power and torque over the revs
- 🚦 **Start lights:** with your reaction time and false starts
- ⏱️ **Times:** 0 to 50, 0 to 100 and 100 to 200 km/h, and the quarter mile
- 🛑 **Braking:** distance and time from 100 km/h to a stop
- 🔁 **Comparison:** each run is shown next to your baseline or the run before in the same car model, with the difference
- 🏆 **Records and ranking:** the best results of every car model, and all your cars sorted by what you choose
- 💾 **Kept results:** the last two runs, the baseline and the records of every car model stay after you close the game
- 🌍 **Units:** km/h or mph, hp or kW, Nm or lb-ft
- 🖥️ **HUD:** revs and gear, speed, live power, live torque and your last result. Show what you want in one of six places on the screen

## 🏁 Your first run

1. Get in a car, open the phone and choose **Maze Dyno**.
2. Press select on **START RUN**, then put the phone away.
3. Stop the car and wait for the green lights. Then hold full throttle on a long, flat road through at least two or three gears.
4. Brake hard to a stop. Your power shows on the screen, everything else is in the app.

You can end the braking part early: get out, or open the app and press select. The rest of the run is kept.

| Page | What it shows | Select |
|---|---|---|
| **Live** | Rev counter, gear, speed and redline | Starts or cancels a run |
| **Graph** | Power and torque over the revs | Starts a run, or keeps the last one as the baseline |
| **Times** | Acceleration, quarter mile, braking and highest speed | Starts a run, or keeps the last one as the baseline |
| **Cars** | The best result of every car you tested | Changes the sorting |
| **Setup** | HUD, start lights, corner marks, sounds and units | Changes the chosen line |

Left and right change the page. Up and down change what select does, scroll the Cars page, or choose the line on the Setup page.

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
- A plus after the power, like 420+ hp, means the run ended too early. Change up once more next time.
- Very powerful cars spin their wheels in the low gears. Those revs are then missing from the graph.
- Results are kept for each car model, so two cars of the same model share them.
- Your reaction time never changes the measured times. The clock starts when the car moves.
- To get 100 to 200 km/h you have to reach 200, and to get the braking distance you have to brake from over 100 km/h to a stop.
- Nothing in your car or your save is changed.
- When the game starts, the mod asks GitHub for the newest version. It sends nothing about you or your game. To turn this off, set `CheckAtStart=0` under `[Updates]` in `MazeDyno.ini`.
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
- 🚗 **ACDevkit and the Kerosene contributors**: the list of vehicle names from [Kerosene](https://github.com/ACDevkit/Kerosene) (MIT)
- 🤖 The code and images were made with AI (Claude)

Released under the [MIT licence](LICENSE.txt).

---

<div align="center">
<sub>Unofficial fan-made mod, not affiliated with Rockstar Games or Take-Two Interactive. Contains no game files.</sub>
</div>
