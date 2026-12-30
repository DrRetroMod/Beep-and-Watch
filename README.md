<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/logo-dark.svg">
    <img src="assets/logo.svg" alt="Beep & Watch" height="110">
  </picture>
</p>

Beep & Watch is an emulator for Game & Watch handhelds (1980 to 1991). It emulates the Sharp chip inside them and runs the original program, so the games play, sound and keep time as the real units did. The LCD is drawn inside your artwork of the device, on one screen or two.

**No games or artwork are included.** You need your own MAME-format game zips, and artwork zips if you want to see the device around the screen.

Up to version 0.0.4 the app was called Crystal32. See [Coming from Crystal32](#coming-from-crystal32).

## Features

- Emulates the SM5A, SM510, SM511 and SM512 chips instruction by instruction, with their sound
- 56 games checked: picture, sound, every button, saving and clock
- Library with a picture of each game, and search
- Whole device, or only the LCD, cut out cleanly without its frame
- Two displays: the game on one, a controller cut from your artwork of the device on all of the other. Fold-out units can also be split at the hinge
- Nothing but the game while playing; everything else is in a menu that pauses it
- Keyboard, controller, mouse and touch; every key and button can be changed
- Games save themselves, and their clocks are set to the time of your device
- Front ends can start games directly: see [docs/LAUNCHING.md](docs/LAUNCHING.md)
- Light, dark or automatic background

## Where it runs

| System | State |
|---|---|
| Mac (Apple and Intel, macOS 11 or later) | Works |
| Android 8 or later, one or two screens | Works on a virtual device with two screens. Earlier versions were played on a real AYN Thor; this one has not been yet |
| Windows 10 or later, Linux (64-bit Intel/AMD) | Builds and starts, checked on GitHub; no game has been played there yet |
| iPhone and iPad, iOS 15 or later | Works in the iPhone simulator; not yet tried on a real device |

## Getting started

1. Build and open the app (see [Building](#building)).
2. Press **Choose folder** and pick the folder with your game and artwork zips. Names must be as in MAME, such as `gnw_ball.zip`. Subfolders are searched, and your files are never changed.
3. Pick a game.
4. The unit shows the time, like the real one. Press **Game A** or **Game B** to play.

## Controls

These are the standard controls. Change them for all games in the library under **Settings > Controls**, or in a game under **Menu > Controls**, for all games or just that one: choose a line, then press the key or button you want. If it was in use, the other function keeps its other buttons or gets a free one. **Standard controls** brings these back.

They follow the unit, so that each thumb does what it did there.

| | Keyboard | Controller |
|---|---|---|
| Move | Arrows or WASD | D-pad or left stick |
| One button for each thumb (Ball, Fire, Octopus and others) | Left and Right, or A and D | Also the left and right face button, L1 and R1, L2 and R2 |
| A pair of buttons on each side: left pair | W, S | D-pad or left stick up, down; L1, L2 |
| Right pair | Up, Down, or U, J | Top and bottom face button, right stick; R1, R2 |
| Action | Space or Return | Any face button, L2, R2 |
| Game A, Game B | 1, 2 | Start, Select |
| Time, Alarm | 3, 4 | In the menu |
| Reset (ACL) | Backspace | In the menu |
| Menu, and one step back in it | Esc or O | Back on Android devices, or press left stick |
| Next layout | L | Press right stick |
| Swap screens | Tab | Hold right stick |

Some units need something of their own:

| Unit | Controls |
|---|---|
| Mickey & Donald | Mickey: D-pad up, down. Donald: left and right face button, or right stick |
| Squish, Crab Grab | All four directions also on the face buttons and the right stick |
| Snoopy Tennis | Hit also on L1 and R1, up and down also on the right stick |
| Flagman | Keys 1 to 4 are its four buttons; Game A, Game B and Time are 5, 6 and 7 |
| Black Jack | Hit: H or the bottom face button. Stand: S or the right one. Double down: D or the left one. Enter: Return or the top one |
| Mario's Bombs Away | Up/Down button also on the up and down keys |
| Spitball Sparky | Shoot also on the up key |

Controllers work as soon as they are connected. If the system does not know a controller, the app assumes the usual button order; change what does not fit.

Two-player games: player 1 uses WASD and Space, player 2 uses arrows and Return. The first controller is player 1, the second player 2. After Game A, which is for one player, both work for player 1. In Judge the second controller has the right pair of buttons. You can also click or touch the buttons on the unit.

With a finger: touch and hold anywhere beside the unit's buttons to open the menu.

Touch buttons are cut from the artwork of the device you are playing, with its printed labels. The button with three lines opens the menu. **Settings > Touch button style** changes them:

- **Device controller** (standard): the device's colour, buttons, labels and logo spread over the whole display, with buttons of even size
- **Device panels**: everything beside the device's screen, as it is on the device
- **Plain**: simple circles with names

Games whose artwork does not show all their buttons, and games without artwork, use the plain ones. If there is artwork, they have the device's colour behind them.

More keys: V next artwork view, K button guide, M mute, - and = volume, F2 light or dark, F11 full screen.

## The menu

The game waits while the menu is open. It works with the D-pad, the keyboard, the mouse and touch. On a computer, move the mouse to see the menu button. On phones without a controller it stays in the corner.

- **Restart game**: back to the time display, before Game A or Game B is chosen. The high score, the alarm and the clock are kept
- **Layout**: see below
- **Controls**: change any key or button
- **Settings**: artwork view and import, theme, what is around the game, unlit LCD shapes, volume, touch buttons, button hints
- **Swap screens**, with two displays
- **Time** and **Alarm**: the unit's own buttons. After Alarm, the play buttons set the hour and the minute, as on the unit
- **Reset (ACL)**: as if the batteries were new. It clears the high score and the alarm, so it always asks first, also when you press ACL on the unit or a key for it
- **Game list**: leave the game, which is saved. In a game that another app started, this is **Close game**

Tap outside the menu, or press Back, to go on playing.

The **button hints** are a quiet row with the names of the buttons this game uses, for the controller or keyboard you are holding. The picture makes room for it.

## The clock

The units are clocks too. Beep & Watch sets each one to the time of your device, also after a reset or a journey to another time zone. A new unit shows all its LCD shapes until you press a button, like the real one. If you set a clock by hand, it stays as you set it until the game is opened again. **Settings > Set clocks automatically**, in the library, turns this off; then you set each clock yourself, and it keeps running while the app is closed.

## Settings in the library

**Settings** at the top of the library has everything that is not about one game: the settings above, the standard layout for games with one screen and with two, controls for all games, artwork import, the game folders, the clocks, starting games from other apps, and updates. With the D-pad or arrows, go up from the first row of games to reach it. Removing a game folder only takes it out of the library; your files stay.

## Layouts

**Menu > Layout** lists them, each with a small drawing of what goes where, and shows your choice behind the menu at once. The button for the next layout goes through the same list. Each game remembers its own. **Use for all** in the menu makes the current one the standard for that kind of game.

| | Choices |
|---|---|
| One display | Whole device, or LCD only |
| Two displays, game with one LCD | The LCD large on one display, with **touch buttons**, the whole device or nothing on the other. Or the whole device, with touch buttons or nothing |
| Two displays, fold-out game | Both LCDs on one display, above each other or side by side, with touch buttons on the other. Or split at the hinge, as LCDs only or as the whole device, at the same size on both displays or as large as each allows |

**Settings > Around the game** is black, the app's colour, or **Device**: the unit itself around the LCD of a one-screen game, as far as the display reaches. The LCD keeps its place and size.

Side-by-side units (Mario Bros., Rain Shower, Life Boat) stay together on the game display, because their picture runs from one LCD into the other. The rest works as for games with one LCD.

The app asks the system for the real size of the displays, and knows those of the AYN Thor. If the halves of a unit do not match on your device, use **Settings > Size of the lower half**.

## Updates

Beep & Watch asks GitHub once a day, in the library and never during a game, whether there is a newer release. It sends nothing about you or your device. **Settings** has a switch for this and **Check for updates**. On Android the app can download the new version, check it and hand it to Android's installer, which asks you first. Elsewhere it opens the release's page.

## Coming from Crystal32

Beep & Watch is the new name of Crystal32, from version 0.0.5 on.

- **Mac, Windows, Linux:** the first start copies your settings, saved games, controls and artwork from Crystal32. The old folder stays as it is.
- **Android, iPhone and iPad:** the system treats it as another app, which cannot read what the old one kept. Install it beside Crystal32 and choose your folders again. High scores and saved games stay in Crystal32, so keep that until you no longer need them.

## Artwork

Press **Import artwork** in **Settings**, in the library or in a game. Choose one or more MAME artwork `.zip` files, or a folder of packs. On a computer you can also drop them on the window. Unpacked folders with a `.lay` file work too. Unpack `.7z` files first.

- The app finds the game by the file name, then by the layout inside. If neither is clear, it asks.
- An imported pack replaces the artwork in use. **Import artwork** in the game's Settings then offers the way back.
- Single files are copied into the app's own folder. Packs in a folder are read where they are.
- A damaged pack is refused, and the artwork you had stays.

## Building

### Mac

Needs CMake and the Xcode command line tools. Everything else is in this folder.

```
cmake -S . -B build/mac
cmake --build build/mac -j3 --target beepwatch
open build/mac/BeepWatch.app
```

The app needs nothing else installed and can be moved to Applications. It is not notarised by Apple, so another Mac will ask before opening it.

### Android

Needs the Android SDK, NDK 27 and Java 17.

```
cd android
./gradlew assembleDebug --max-workers=2
```

Copy `android/app/build/outputs/apk/debug/app-debug.apk` to the device and open it there, or use `adb install -r`.

### iPhone and iPad

Needs Xcode. `tools/make_ipa.sh` makes `build/BeepWatch.ipa`. It has no developer signature, so it cannot be opened directly on a device: install it with a tool that signs it with your own Apple ID. Choose your games folder in the app, or put the zips into the Beep & Watch folder in the Files app.

### Windows and Linux

GitHub builds both after every change: open **Actions**, choose the newest run and download the app under **Artifacts**.

To build it yourself on Windows, with Visual Studio 2022 and CMake:

```
cmake -S . -B build/windows -A x64
cmake --build build/windows --config Release --target beepwatch
```

On Linux, install the packages listed in `.github/workflows/build.yml`, then:

```
cmake -S . -B build/linux -G Ninja
cmake --build build/linux --target beepwatch
```

Each app is one file and needs nothing else installed. The Windows app is not signed, so Windows may warn before the first start.

## Checking

```
APP=build/mac/BeepWatch.app/Contents/MacOS/BeepWatch
$APP --data DIR --folder GAMES --check OUTDIR [game ...]
$APP --data DIR --folder GAMES --render GAME --script FILE --seconds N --snap out.png --wav out.wav [--view "Unit Only"] [--size 1200x900]
build/mac/gw-controls-test
build/mac/gw-launch-test
build/mac/gw-runner-test ROMDIR [--clocks | --restart] [game ...]
python3 tests/mame_trace.py MAME ROMDIR build/mac/gw-trace [game ...] -s 30 -j 2
```

- `--check` plays each game without a window and tests picture, sound, every button, saved states and the clock.
- `gw-controls-test` checks the controls of every game and every change to them; `gw-launch-test` checks how games are started from outside; `gw-runner-test` checks the thread that runs the game and its sound, with `--clocks` only the setting of the clock and with `--restart` only **Restart game**. Build them, `gw-trace` and `gw-clock` with `cmake --build build/mac --target NAME`.
- `--import PATH` (repeatable) imports artwork as the app does; `--import-as GAME` names the game, `--undo-artwork GAME` goes back one step, `--views` loads every view of every game and reports missing pictures.
- `--render` replays a button script (`tick port mask pressed`, 32768 ticks a second) and fails if the game or any artwork will not load.
- `mame_trace.py` compares every instruction with a real MAME.
- `gw-clock ROMDIR [game ...]` finds where each game keeps the time; its output is `app/clocks.inc`.
- For the app itself: `--second 1240x1080@1.5` simulates a second screen, `--snap FILE --after SECONDS` saves a picture, `--key SECONDS:WHAT` presses keys, clicks, touches or controller buttons, `--splash` shows the start screen in such runs, `--timing` reports loading, sound buffering and pictures drawn, `--check-idle` compares the pictures the app would leave out because nothing changed, `--stall MS` holds up drawing every 2 seconds, `--theme light|dark` sets the background for that run, `--tap FILE` records the sound sent to the sound card.

`--data` keeps test settings and saves away from your own. `tools/make_logo.py` draws the logo and all icons.

## Credits and licences

Copyright (c) 2026 DrRetroMod. All rights reserved. You can read the code and use the app for free, but ask before you reuse, change or share either: see [LICENSE](LICENSE). The chip emulation in `core/`, the files in `third_party/` and the Barlow font keep their own licences.

**Artwork is not covered.** Artwork packs for the devices belong to the people who made them. Ask them before you use it.

The chip emulation is derived from MAME (BSD-3-Clause; hap, Igor, Henrik Algestam and others). The app also uses SDL, pugixml, nanosvg, stb and the Barlow font. All notices: [third_party/LICENSES.md](third_party/LICENSES.md). How it works: [docs/DESIGN.md](docs/DESIGN.md).

Beep & Watch is not connected to or approved by Nintendo. Game & Watch is a trademark of Nintendo. It is not affiliated with MAME, Sharp or the makers of the artwork either.
