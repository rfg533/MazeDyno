<div align="center">

![Maze Dyno](cover.png)

# 🌴 Maze Dyno 📈

**A dyno on your in-game phone for GTA VI**

![Version](https://img.shields.io/badge/version-1.1.0-ff4fb4)
![Game build](https://img.shields.io/badge/game_build-1.0.2.1-12bdbb)
![ViceHook](https://img.shields.io/badge/ViceHook-0.33.0%2B-7c3a9c)
![Licence](https://img.shields.io/badge/licence-MIT-ffb84d)

[📥 Download](../../releases/latest) · [🔧 Installation](#-installation) · [🏁 Your first run](#-your-first-run) · [🐞 Report a bug](../../issues)

</div>

---

> **🌴 Easy install:** [Maze Center](https://github.com/rfg533/MazeCenter/releases/latest) installs and updates all Maze mods for you and picks the right folders.

Did that engine swap really make the car faster? Open **Maze Dyno** on your phone, floor it on a long road and see the car's power and torque on a graph. Fit new parts, run it again and compare. 🌅

![A dyno on your phone](images/2-a-dyno-on-your-phone.jpg)
![Did that upgrade work?](images/3-did-that-upgrade-work.jpg)
![Watch it while you drive](images/4-watch-it-while-you-drive.jpg)
![Every time from one run](images/6-every-time-from-one-run.jpg)
![Which car is fastest?](images/8-which-car-is-fastest.jpg)
![Speaks your language](images/9-speaks-your-language.jpg)

## 🆕 New in 1.1.0

- Fixed short freezes every 5 seconds that some players had, even with the app closed. The mod kept checking the game's language; now it checks once, in tiny steps, and then stops. Thanks to PomidorXD for the report and for finding the cause!
- Your results and settings are kept.

## 🔧 New in 1.0.5

- The app, the HUD and the start lights now speak your game's language: English, German, French, Spanish, Portuguese and Polish. Found a strange translation? Tell me and I'll fix it.
- Fixed the phone's screen on Vodka Continued's Native renderer. It could show the wrong tab or old numbers, most of all while driving.
- Runs are measured as before, and your results and settings are kept.

## 🔧 New in 1.0.1

- Revs, gear, power and the graph now also work if you only have VISE. Before, the app showed 0 rpm there.
- With VISE the app is now on the phone's own screen instead of beside the phone.
- With VISE the phone icon installs itself. You no longer copy two extra files.
- The updater also works when the mod is in the plugins folder.
- After an update, the mod shows what's new once. Hold the button to close it.
- Runs are measured as before, and your results and settings are kept.

> **Is the mod in your `plugins` folder?** Then 1.0.0 can't replace itself. Close the game and copy the new files by hand this one time.

## 🔧 New in 1.0.0

- The mod now works when its folder's path has letters that aren't in your Windows language, for example in your user name. Before, results and settings weren't kept there.
- Less work for the game while the HUD is off and no run is measured.
- If you use VISE and the two files for the app's icon are missing, the mod tells you so when the game starts.
- Small fixes to how settings and runs are saved.
- Runs are measured as before, and your results and settings are kept.

Older versions are in [CHANGELOG.txt](CHANGELOG.txt).

## 🎨 New in 0.6.0

- A new look for the app and the HUD, in the style of the workshop. Bigger numbers, clearer tabs and bars that show the difference between two runs.
- Headings and numbers use the game's own font.
- Sounds in the app and for the start lights. Change the volume or turn them off on the Setup page, which was called Settings.
- A run that ended before the engine showed its full power is marked with a plus, like 420+ hp. The app tells you to change up once more and doesn't compare that power with other runs.
- New place for the HUD: middle right.
- The Cars page shows a car's year under its name.
- Saving no longer holds the game up.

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
- 🪝 [**ViceHook**](https://github.com/0x000NULL/vicehook/releases) 0.33.0 or newer, or only VISE, which has a ViceHook of its own
- 📱 **VISE** is optional if you have ViceHook. With VISE the app is on the phone's own screen

Tested with Vodka Continued 1.1.5 (Native). Earlier versions were tested with VODKA 0.9.2, with ViceHook and with VISE alone. Playing on another launcher? Give it a try and tell me how it went!

## 🔧 Installation

1. 📥 Close the game and download the ZIP from [Releases](../../releases/latest).
2. 📂 Open the folder of your launcher, not the game folder. For VODKA it is `%LOCALAPPDATA%\VODKA`.
3. 🔎 Look in its `mods` folder and copy the files:

| Is `ViceHook.dll` there? | What to copy |
|---|---|
| **Yes** | Everything from the ZIP's `mods` folder into your `mods` folder |
| **No, you only have VISE** | `MazeDyno.asi` and `MazeDyno.png` into `plugins`, which is next to `mods` |

Use one of the two, never both.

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
- The mod follows your game's language. To choose another one, set `Use=en`, `pl`, `de`, `fr`, `es` or `pt` under `[Language]` in `MazeDyno.ini`.
- Single-player only.

## 🐞 Something doesn't work?

[Open an issue](../../issues) with the car's name and your `MazeDyno.log`, which is next to the mod. No icon while you use VISE? Start the game a second time. If it's still missing, INSTALL.txt says which two files to copy.

## 🏎️ Want something to measure?

[**Maze Speedworks**](https://github.com/rfg533/MazeSpeedworks) adds engine swaps, drive types, brakes and more to the workshop. The two mods work on their own or together.

## 🛠️ For developers: building from source

**Players don't need this.** Just download the ZIP.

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
