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
- Whole device, or only its screen, cut out cleanly without the frame
- With a controller: a drawing of it shows what each button does, with the names printed on yours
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

These are the standard controls. Change them for all games in the library under **Settings > Controls**, or in a game under **Menu > Controls**, for all games or just that one: choose a line, then press the key or button you want. If it was in use, the other function keeps its other buttons or gets a free one. **Reset controls** brings these back, and asks first if you had changed any.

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
| ACL (erase the high score) | Backspace | In the menu |
| Open menu, and one step back in it | Esc or O | Back on Android devices, or press left stick |
| Next screen layout | L | Press right stick |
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

Touch buttons are cut from the artwork of the device you are playing, with its printed labels. The button with three lines opens the menu. **Screens & touch > Touch button style** changes them:

- **Like the device** (standard): the device's colour, buttons, labels and logo spread over the whole display, with buttons of even size
- **Device side panels**: everything beside the device's screen, as it is on the device
- **Plain**: simple circles with names

Games whose artwork does not show all their buttons, and games without artwork, use the plain ones. If there is artwork, they have the device's colour behind them.

More keys: V next artwork version, K button names on screen, M mute, - and = volume, F2 light or dark, F11 full screen.

## The menu

The game waits while the menu is open. It works with the D-pad, the keyboard, the mouse and touch. On a computer, move the mouse to see the menu button. On phones without a controller it stays in the corner.

- **Restart game**: back to the time display, before Game A or Game B is chosen. The high score, the alarm and the clock are kept
- **Screens & touch**: see below
- **Controls**: change any key or button, for this game or for all. With a controller, **Controller guide** opens the drawing to try the buttons, and **Button letters** sets what is printed on them
- **Settings**: import artwork, light or dark mode, volume, and when the controller guide shows
- **Show clock** and **Set alarm**: the unit's own TIME and ALARM buttons. After Set alarm, the play buttons set the hour and the minute, as on the unit. Use them before or after a round: during one, most units ignore both, which the app then says, and some end the round, so it asks first. The buttons on the unit itself do just what they did there
- **Erase high score**: the unit's ACL button, as if the batteries were new. The alarm goes too, so it always asks first, also when you press ACL on the unit or a key for it
- **Exit game**: leave the game, which is saved. If another app started it, you go back there

Tap outside the menu, or press Back, to go on playing.

## Controller guide

With a controller connected, a drawing of it shows the buttons the game uses, always as you have set them. It appears in the game list on the second display, when a game starts, and on the second display while the game is paused.

- **Settings > Show controller guide**: the first time for each game, every time, or never. **Hide controller guide**: after 3 seconds, after 5 seconds, or on button press. A button or tap always closes it, and does nothing in the game.
- The names are those of your controller: Xbox, Nintendo or PlayStation. With several, the one used last counts. Where the app cannot know them, as on handhelds with buttons of their own, it shows only the places; **Controls > Button letters** sets them. On devices with a Back key the small button is called Select, so that the two are not mixed up.
- In menus, A is OK and B goes back, wherever they are. On PlayStation and unknown controllers the lower button is OK and the right one goes back. In games only the place of a button counts.

## The clock

The units are clocks too. Beep & Watch sets each one to the time of your device, also after a reset or a journey to another time zone. A new unit shows all its characters at once until you press a button, like the real one. If you set a clock by hand, it stays as you set it until the game is opened again. **Settings > Set clocks automatically**, in the library, turns this off; then you set each clock yourself, and it keeps running while the app is closed.

## Settings in the library

**Settings** at the top of the library has everything that is not about one game: the settings above, screens and touch buttons for all games, controls for all games, artwork import, the game folders, the clocks, starting games from other apps, and updates. With the D-pad or arrows, go up from the first row of games to reach it. Removing a game folder only takes it out of the library; your files stay.

## Screens & touch

**Menu > Screens & touch** has everything about the picture and the touch buttons, with a small drawing of the result. The game changes at once while you choose, and remembers its own choices. **Use for all games** makes them the standard; games with their own keep it. **Settings > Screens & touch** in the library is the same page, for all games.

| | Choices |
|---|---|
| **Picture** | Full screen, full screen with device, or whole device |
| **Screens**, for games with two screens on two displays | One on each, both on top, or side by side on top |
| **Bottom screen**, when the game is all on the other display | Touch buttons, whole device, or nothing |
| **Touch button style** | Like the device, device side panels, or plain |
| **Show touch buttons**, on phones and tablets | Always, or only without a controller |

Only rows that change something on your device, and for that game, are there.

- On two displays the standard is **Full screen with device**, and fold-out games have one screen on each. Without a controller they are both on top, with touch buttons below. A controller that comes or goes during a game changes nothing until you open the next one.
- **Full screen with device** puts the unit itself around the game's screen, as far as the display reaches. The screen keeps its place and size. On one display it is there only without touch buttons.
- **Game size**, with one on each: the same on both screens, or as large as each display allows.
- **Bottom screen size** corrects the lower half if the two do not match on your device. The app asks the system for the real size of the displays, and knows those of the AYN Thor.
- **Background colour** is black or the same as the menus, wherever no picture is.
- **Unlit characters** shows the shapes that are off, as on a real unit held to the light: off, faint or strong.
- **Button names on screen** is a quiet row with the names of the buttons this game uses, for the controller or keyboard you are holding. The picture makes room for it.
- **Swap screens** exchanges the two displays, for all games, and **Use both screens** turns the second one off.
- **Artwork version** is there when your artwork has other versions of the same picture, such as fan art or another colour.

The button for the next screen layout goes through the choices for the game's own screen.

Side-by-side units (Mario Bros., Rain Shower, Life Boat) stay together on the game display, because their picture runs from one screen into the other. The rest works as for games with one screen.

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

Copyright (c) 2026 DrRetroMod. All rights reserved. You can read the code and use the app for free, but ask before you reuse, change or share either: see [LICENSE](LICENSE). What others made keeps its own licence:

| Part | Made by | Licence |
|---|---|---|
| App, menus, layouts, controls, controller guide, cutting of the artwork | DrRetroMod | All rights reserved |
| Chips and boards (`core/`), reading of layout files and screen drawings (`import/artwork.cpp`, `import/lcd.cpp`): built on [MAME](https://www.mamedev.org) | hap, Henrik Algestam, Aaron Giles, Vas Crabb, Olivier Galibert | BSD-3-Clause |
| [SDL](https://libsdl.org), with parts from others such as [HIDAPI](https://github.com/libusb/hidapi) | Sam Lantinga and others | zlib; the parts have their own |
| [NanoSVG](https://github.com/memononen/nanosvg), as altered for MAME | Mikko Mononen | zlib |
| [pugixml](https://pugixml.org) | Arseny Kapoulkine | MIT |
| [stb](https://github.com/nothings/stb) | Sean Barrett | MIT or public domain |
| [Barlow](https://github.com/jpt/barlow) typeface | The Barlow Project Authors | SIL Open Font License 1.1 |
| [Gradle](https://gradle.org) wrapper, only for building | Gradle and contributors | Apache 2.0 |

All notices in full: [third_party/LICENSES.md](third_party/LICENSES.md), and in the app under **Settings > About Beep & Watch > Licences**. How it works: [docs/DESIGN.md](docs/DESIGN.md).

**Artwork is not covered.** Artwork packs for the devices belong to the people who made them. Ask them before you use it.

Beep & Watch is not connected to or approved by Nintendo. Game & Watch is a trademark of Nintendo. It is not affiliated with MAME, Sharp or the makers of the artwork either.
