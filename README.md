<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/logo-dark.svg">
    <img src="assets/logo.svg" alt="Beep & Watch" height="110">
  </picture>
</p>

Beep & Watch is an emulator for Game & Watch handhelds (1980 to 1991). It emulates the Sharp chip inside them and runs the original program, so the games play, sound and keep time as the real units did. The LCD is drawn inside your artwork of the device.

It runs on Android, iPhone, iPad, Mac, Windows and Linux: on phones, tablets and computers with one display, and on handhelds with two.

**No games or artwork are included.** You need your own game zips (ROMs), and artwork zips for the device around the screen and the touch buttons made from it. **[Which ROMs and artwork work best](#roms-and-artwork)**

<p align="center">
  <img src="docs/screenshots/up-dkong.webp" width="19%" alt="Donkey Kong on a phone held upright, both screens with the touch buttons below">
  <img src="docs/screenshots/up-octopus.webp" width="19%" alt="Octopus on a phone held upright">
  <img src="docs/screenshots/touch-zelda.webp" width="38.6%" alt="Zelda on a device with two displays: the upper screen on the top one, the lower screen and touch buttons on the bottom one">
  <img src="docs/screenshots/up-mmousep.webp" width="19%" alt="Mickey Mouse (Panorama Screen) on a phone held upright">
</p>
<p align="center">
  <img src="docs/screenshots/side-dkjr.webp" width="53%" alt="Donkey Kong Jr. on a phone held sideways, touch buttons on both sides">
  <img src="docs/screenshots/wide-mariotj.webp" width="43.5%" alt="Mario the Juggler on a wide screen, played with a controller or keyboard">
</p>
<p align="center"><sub>On a phone held upright or sideways, on a device with two displays, and on a wide screen with a controller or keyboard</sub></p>

Up to version 0.0.4 the app was called Crystal32. See [Coming from Crystal32](#coming-from-crystal32).

## ROMs and artwork

Beep & Watch is made and tested with these two packs, for all 56 games:

- Games: **gameandwatch_curated_mame_romset**
- Artwork: **GW_curated_mame_artwork**

A thank you to Mickaël Isman, whose work on these sets makes getting the games and their artwork running together so much easier.

You have to bring the packs yourself: the project does not contain them and cannot help you find them. Beep & Watch is its own emulator, not MAME, but it reads the same game and artwork files. Other artwork made for MAME may work as well, but the touch buttons and the device around the screen are fitted to this one. MAME's `cfg` files are not needed.

The artwork is mostly by **Lee Robson (hydef)**, with scans by **Henrik Algestam** and **Sean Riddle** and work by **DarthMarino** and others. The readme in each file names its makers. They made it for personal use and do not agree to it being sold.

## Features

- Emulates the SM5A, SM510, SM511 and SM512 chips instruction by instruction, with their sound
- 56 games checked: picture, sound, every button, saving and clock
- Library with a picture of each game, and search
- Whole device, or only its screen, cut out cleanly without the frame
- A drawing of your controller, or on a computer of your keyboard, shows what each button does
- A short first start that helps you add your games and artwork
- One display: held upright or sideways with touch buttons, or the whole display for the game with a controller or keyboard
- Two displays: the game on one, a controller cut from your artwork of the device on all of the other. Fold-out units can also be split at the hinge
- Nothing but the game while playing; everything else is in a menu that pauses it
- Keyboard, controller, mouse and touch; every key and button can be changed
- Games save themselves, and their clocks are set to the time of your device
- Starts games from front ends such as Cocoon, iiSU, ES-DE, Daijishō, LaunchBox and Playnite: see [frontends](frontends/README.md)
- Light, dark or automatic background

## Screenshots

All pictures are from the app, with games being played. The artwork of the devices is not part of the app: it is from the pack named under [ROMs and artwork](#roms-and-artwork), by the people credited there.

### One display, held upright

<p align="center">
  <img src="docs/screenshots/up-dkong.webp" width="19%" alt="Donkey Kong on a phone">
  <img src="docs/screenshots/up-octopus.webp" width="19%" alt="Octopus on a phone">
  <img src="docs/screenshots/up-zelda.webp" width="19%" alt="Zelda on a phone">
  <img src="docs/screenshots/up-dkjr.webp" width="19%" alt="Donkey Kong Jr. on a phone">
  <img src="docs/screenshots/up-mmousep.webp" width="19%" alt="Mickey Mouse (Panorama Screen) on a phone">
</p>

### One display, held sideways

Most games with one screen come in two sizes. **Large** gives the picture more room, **Small** gives the touch buttons more. The app picks what suits the game, and you can change it.

<p align="center">
  <img src="docs/screenshots/side-octopus-large.webp" width="49%" alt="Octopus, Large">
  <img src="docs/screenshots/side-octopus-small.webp" width="49%" alt="Octopus, Small">
  <img src="docs/screenshots/side-egg-large.webp" width="49%" alt="Egg, Large">
  <img src="docs/screenshots/side-egg-small.webp" width="49%" alt="Egg, Small">
</p>

<p align="center">
  <img src="docs/screenshots/side-fire.webp" width="49%" alt="Fire on a phone held sideways">
  <img src="docs/screenshots/side-dkjr.webp" width="49%" alt="Donkey Kong Jr. on a phone held sideways">
  <img src="docs/screenshots/side-ball.webp" width="49%" alt="Ball on a phone held sideways">
  <img src="docs/screenshots/side-judge.webp" width="49%" alt="Judge on a phone held sideways, with English labels">
</p>

Games with two screens have them stacked or side by side:

<p align="center">
  <img src="docs/screenshots/side-dkong-stacked.webp" width="49%" alt="Donkey Kong held sideways, screens stacked">
  <img src="docs/screenshots/side-dkong-side.webp" width="49%" alt="Donkey Kong held sideways, screens side by side">
</p>

With a controller or a keyboard the picture has all the room: the game alone, the game with the device around it, or the whole device.

<p align="center">
  <img src="docs/screenshots/wide-octopus.webp" width="49%" alt="Octopus, the game with the device around it">
  <img src="docs/screenshots/wide-mariotj.webp" width="49%" alt="Mario the Juggler, the game with the device around it">
  <img src="docs/screenshots/wdev-manhole.webp" width="49%" alt="Manhole, the whole device">
  <img src="docs/screenshots/wdev-mbaway.webp" width="49%" alt="Mario's Bombs Away, the whole device">
</p>

### Touch buttons made from the artwork

There are no ready-made button pictures in the app. It finds the buttons, their labels, the logo and the colour of the case in your artwork of the device, cuts them out and lays them out over the whole display, so that every game has the controller it really had. See [Touch buttons](#touch-buttons).

<p align="center">
  <img src="docs/screenshots/touch-controllers.webp" width="98%" alt="The touch buttons of twelve games: Octopus, Fire Attack, Donkey Kong Jr., Climber, Snoopy, Popeye, Super Mario Bros., Crab Grab, Snoopy Tennis, Mickey Mouse, Boxing and Judge">
</p>

### Two displays

Fold-out games open up like the original: the upper screen on the top display, the lower screen on the bottom one with the touch buttons below it. This is the standard on a device with two displays.

<p align="center">
  <img src="docs/screenshots/touch-mickdon.webp" width="32%" alt="Mickey & Donald: one screen on each display, touch buttons below the lower one">
  <img src="docs/screenshots/touch-opanic.webp" width="32%" alt="Oil Panic: one screen on each display, touch buttons below the lower one">
  <img src="docs/screenshots/touch-ghouse.webp" width="32%" alt="Green House: one screen on each display, touch buttons below the lower one">
</p>

The upper screen can also be as large as its display allows, with the device around it:

<p align="center">
  <img src="docs/screenshots/big-dev-dkong.webp" width="32%" alt="Donkey Kong, large upper screen with the device around it, lower screen and touch buttons below">
  <img src="docs/screenshots/big-dev-zelda.webp" width="32%" alt="Zelda, large upper screen with the device around it, lower screen and touch buttons below">
  <img src="docs/screenshots/big-dev-dkong2.webp" width="32%" alt="Donkey Kong II, large upper screen with the device around it, lower screen and touch buttons below">
</p>

Or without the device:

<p align="center">
  <img src="docs/screenshots/big-full-dkong.webp" width="32%" alt="Donkey Kong, large upper screen without the device, lower screen and touch buttons below">
  <img src="docs/screenshots/big-full-zelda.webp" width="32%" alt="Zelda, large upper screen without the device, lower screen and touch buttons below">
  <img src="docs/screenshots/big-full-dkong2.webp" width="32%" alt="Donkey Kong II, large upper screen without the device, lower screen and touch buttons below">
</p>

With a controller you can leave the touch buttons out, and the lower screen fills the bottom display.

<p align="center">
  <img src="docs/screenshots/two-dkong.webp" width="32%" alt="Donkey Kong with a controller">
  <img src="docs/screenshots/two-zelda.webp" width="32%" alt="Zelda with a controller">
  <img src="docs/screenshots/two-mickdon.webp" width="32%" alt="Mickey & Donald with a controller">
</p>

Games with one screen have it on the top display and their buttons on the bottom one. Fold-out games can also have both screens on top.

<p align="center">
  <img src="docs/screenshots/one-popeyep.webp" width="32%" alt="Popeye (Panorama Screen) with its touch buttons">
  <img src="docs/screenshots/one-mario.webp" width="32%" alt="Mario Bros. with its touch buttons">
  <img src="docs/screenshots/dev-fire.webp" width="32%" alt="Fire, the whole device on top">
</p>

<p align="center">
  <img src="docs/screenshots/top-opanic.webp" width="32%" alt="Oil Panic, both screens on top">
  <img src="docs/screenshots/top-squish.webp" width="32%" alt="Squish, both screens on top">
</p>

### First start

The app asks for your games and your artwork, then shows in a few pages how it can look and where the menu is.

<p align="center">
  <img src="docs/screenshots/start-games.webp" width="24%" alt="First start: add your games">
  <img src="docs/screenshots/start-art.webp" width="24%" alt="First start: add the artwork">
  <img src="docs/screenshots/start-look.webp" width="24%" alt="First start: how do you want to play?">
  <img src="docs/screenshots/start-menu.webp" width="24%" alt="First start: the menu">
</p>

### Library, controls guide and settings

<p align="center">
  <img src="docs/screenshots/ui-library.webp" width="32%" alt="The library, light">
  <img src="docs/screenshots/ui-library-dark.webp" width="32%" alt="The library, dark">
  <img src="docs/screenshots/ui-guide-dark.webp" width="32%" alt="The controls guide of Zelda, dark">
</p>

<p align="center">
  <img src="docs/screenshots/ui-menu.webp" width="32%" alt="The menu of a game">
  <img src="docs/screenshots/ui-screens.webp" width="32%" alt="The page Screens & touch">
  <img src="docs/screenshots/ui-controls.webp" width="32%" alt="Changing the controls">
</p>

On a computer the guide is a drawing of your keyboard:

<p align="center">
  <img src="docs/screenshots/ui-keyboard.webp" width="60%" alt="The keyboard guide of Donkey Kong">
</p>

## Games

All 56 below work: picture, sound, every button, saving and the clock are checked for each.

| Series | Supported |
|---|---|
| **Silver** (5) | ✅ Ball<br>✅ Flagman<br>✅ Vermin<br>✅ Fire<br>✅ Judge (purple version) |
| **Gold** (3) | ✅ Manhole<br>✅ Helmet (version CN-17)<br>✅ Lion |
| **Wide Screen** (10) | ✅ Parachute<br>✅ Octopus<br>✅ Popeye<br>✅ Chef<br>✅ Mickey Mouse<br>✅ Egg<br>✅ Fire<br>✅ Turtle Bridge<br>✅ Fire Attack<br>✅ Snoopy Tennis |
| **Multi Screen** (15) | ✅ Oil Panic<br>✅ Donkey Kong<br>✅ Mickey & Donald<br>✅ Green House<br>✅ Donkey Kong II<br>✅ Mario Bros.<br>✅ Rain Shower<br>✅ Life Boat<br>✅ Pinball<br>✅ Black Jack<br>✅ Squish<br>✅ Bomb Sweeper<br>✅ Safe Buster<br>✅ Gold Cliff<br>✅ Zelda |
| **New Wide Screen** (8) | ✅ Donkey Kong Jr.<br>✅ Mario's Cement Factory<br>✅ Manhole<br>✅ Tropical Fish<br>✅ Super Mario Bros.<br>✅ Climber<br>✅ Balloon Fight<br>✅ Mario the Juggler |
| **Crystal Screen** (3) | ✅ Super Mario Bros.<br>✅ Climber<br>✅ Balloon Fight |
| **Table Top** (1) | ✅ Mario's Cement Factory (version CM-72)<br>🕹️ Snoopy and Popeye: [play them with the Table Top look](#snoopy-and-popeye-as-table-top) |
| **Panorama Screen** (6) | ✅ Snoopy (also as Table Top)<br>✅ Popeye (also as Table Top)<br>✅ Donkey Kong Jr.<br>✅ Mario's Bombs Away<br>✅ Mickey Mouse<br>✅ Donkey Kong Circus |
| **Super Color** (2) | ✅ Spitball Sparky<br>✅ Crab Grab |
| **Micro Vs. System** (3) | ✅ Boxing<br>✅ Donkey Kong 3<br>✅ Donkey Kong Hockey |

### Snoopy and Popeye as Table Top

You can play both with the look of the Table Top unit. Open the Panorama Screen version, then:

1. **Menu > Screens & touch > Picture**: **Whole device**
2. **Artwork version**: **Table top**

The game remembers it. The look comes from the artwork pack named under [ROMs and artwork](#roms-and-artwork).

<p align="center">
  <img src="docs/screenshots/table-snoopy.webp" width="40%" alt="Snoopy with the look of the Table Top unit">
  <img src="docs/screenshots/table-popeye.webp" width="40%" alt="Popeye with the look of the Table Top unit">
</p>

### Planned for later releases

These are other versions of games in the list above.

The programs of the Table Top versions of Snoopy, Popeye and Donkey Kong Jr. have not been read from their chips by anyone yet, so there are no files of them to look for. They are believed to be the same as in the Panorama versions, which the app would use for them.

| | Version | What is missing |
|---|---|---|
| ⬜ | Judge (green version) | The program is known to the app, but not tested yet |
| ⬜ | Helmet (version CN-07) | The program is known to the app, but not tested yet |
| ⬜ | Mario's Cement Factory (Table Top, version CM-72A) | The program is known to the app, but not tested yet. Only its sound data differs from CM-72 |
| ⬜ | Snoopy (Table Top) | Its own place in the library and its own touch buttons. The look [is there already](#snoopy-and-popeye-as-table-top) |
| ⬜ | Popeye (Table Top) | Its own place in the library and its own touch buttons. The look [is there already](#snoopy-and-popeye-as-table-top) |
| ⬜ | Donkey Kong Jr. (Table Top) | Its own artwork and layout. The Panorama version works |
| ⬜ | Super Mario Bros. (prize edition, YM-901-S) | Its own artwork. The other two versions work |

## Where it runs

| System | Tested on a real device |
|---|---|
| Android 8 or later, device with two displays | ✅ Yes |
| Mac (Apple and Intel, macOS 11 or later) | ✅ Yes |
| iPhone, iOS 15 or later | ✅ Yes |
| Android phone or tablet | ⬜ Not yet |
| iPad | ⬜ Not yet |
| Foldable phones | ⬜ Not yet |
| Windows 10 or later | ⬜ Not yet. It builds and starts, checked on GitHub |
| Linux (64-bit Intel/AMD) | ⬜ Not yet. It builds and starts, checked on GitHub |

If you try it on one of those not tested yet, please [tell us](https://github.com/DrRetroMod/Beep-and-Watch/issues) how it went.

## Getting started

1. Download the app for your system from [Releases](https://github.com/DrRetroMod/Beep-and-Watch/releases), or [build it](#building). On Android you can also add this page to Obtainium; turn on **Include prereleases** there. For iPhone and iPad see [below](#iphone-and-ipad).
2. The first start asks for the folder with your game zips. Names must be as in MAME, such as `gnw_ball.zip`. Subfolders are searched, and your files are never changed.
3. Then it asks for the artwork, if it has not found it with the games. You can play without, but it is not nearly the same: the device around the screen, the touch buttons made from it and much of the printed scenery are in the artwork.
4. A short tour shows how the picture can look, what the bottom screen can do if you have one, and where the menu is. Skip it if you like; **Settings > Show the tour again** brings it back.
5. Pick a game. The unit shows the time, like the real one. Press **Game A** or **Game B** to play.

### iPhone and iPad

The easiest way is [AltStore](https://altstore.io) (AltStore Classic), which installs the app with your own Apple ID and offers new versions when they come out.

1. Set up AltStore as its site describes. It needs a Mac or PC.
2. In AltStore, open **Sources**, press **+** and add this address:

```
https://raw.githubusercontent.com/DrRetroMod/Beep-and-Watch/main/altstore/source.json
```

3. Choose **Beep & Watch** there and install it.

With a free Apple ID, apps installed this way have to be refreshed every 7 days; AltStore can do that itself when it reaches your computer. This is not the App Store, and not AltStore PAL. Other tools that sign apps work too: give them the `.ipa` file from [Releases](https://github.com/DrRetroMod/Beep-and-Watch/releases).

## Front ends

**The [frontends](frontends/README.md) folder has the text and files to add Beep & Watch to your front end:** Cocoon, iiSU, ES-DE, Daijishō, LaunchBox, NeoStation, Pegasus, Playnite and others, on Android, Windows, Mac and Linux.

Do you make a front end? Please include Beep & Watch, it helps everyone who uses both. The entries are ready to copy, and the way to start a game [stays the same](docs/LAUNCHING.md) in every version.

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

### Touch buttons

The touch buttons are made from your artwork, on your device, when you first open a game. The app looks for the buttons, their printed labels, the logo and the characters on the picture of the unit, cuts them out, and puts them on the colour and texture of its case with even sizes and distances. Similar units share one arrangement. The result is kept, so the next start is quick. Nothing is redrawn: what you press is the artwork of that very unit. The one exception is Judge, whose labels are Japanese in the pack named above: the app writes them in English, and **Screens & touch > Button labels** brings the Japanese ones back.

The button with three lines opens the menu. On phones, tablets and handhelds it is always there, also with a controller connected. **Screens & touch > Touch button style** changes them:

- **Like the device** (standard): the device's colour, buttons, labels and logo spread over the whole display, with buttons of even size
- **Plain**: the same buttons in the same places and sizes, drawn simply and without artwork

Games whose artwork does not show all their buttons, and games without artwork, use the plain ones. If there is artwork, they have the device's colour behind them.

More keys: V next artwork version, K button names on screen, M mute, - and = volume, F2 light or dark, F11 full screen.

## The menu

The game waits while the menu is open. It works with the D-pad, the keyboard, the mouse and touch. On a computer, move the mouse to see the menu button.

- **Restart game**: back to the time display, before Game A or Game B is chosen. The high score, the alarm and the clock are kept
- **Screens & touch**: see below
- **Controls**: change any key or button, for this game or for all. **Controls guide** opens the drawing of your controller or keyboard to try the buttons, and **Button letters** sets what is printed on them
- **Settings**: import artwork, light or dark mode, volume, and when the controls guide shows
- **Show clock** and **Set alarm**: the unit's own TIME and ALARM buttons. After Set alarm, the play buttons set the hour and the minute, as on the unit. Use them before or after a round: during one, most units ignore both, which the app then says, and some end the round, so it asks first. The buttons on the unit itself do just what they did there
- **Erase high score**: the unit's ACL button, as if the batteries were new. The alarm goes too, so it always asks first, also when you press ACL on the unit or a key for it
- **Exit game**: leave the game, which is saved. If another app started it, you go back there

Tap outside the menu, or press Back, to go on playing.

## Controls guide

With a controller connected, a drawing of it shows the buttons the game uses, always as you have set them. It appears in the game list on the second display, when a game starts, and on the second display while the game is paused.

On a computer without a controller it is your keyboard instead, in its own shape and with the letters of its own language. It shows when a game starts: the keys to play on top, the rest below.

- **Settings > Show controls guide**: the first time for each game, every time, or never. **Hide controls guide**: after 3 seconds, after 5 seconds, or on a button or key press. A button or tap always closes it, and does nothing in the game.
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
| **Picture** | Game only, game with device, or whole device |
| **Bottom screen**, on two displays | Game's lower screen (games with two screens), touch buttons, whole device, black, or other apps |
| **Screens**, for games with two screens on one display held sideways, or both on top | Stacked, or side by side |
| **Game size**, for most games with one screen, on a phone held sideways with touch buttons | Automatic, large, or small |
| **Touch button style** | Like the device, or plain |
| **Show touch buttons**, on phones and tablets, and with one screen on each display | Always, or only without a controller |

Only rows that change something on your device, and for that game, are there.

- On two displays the standard is **Game with device**, and fold-out games have one screen on each, with touch buttons below the lower one. A controller that comes or goes during a game changes nothing until you open the next one.
- **Game with device** puts the unit itself around the game's screen, as far as the display reaches. The screen keeps its place and size. On one display it is there only without touch buttons.
- **Game size** on a phone held sideways: **Large** gives the picture more room, **Small** the touch buttons. **Automatic** (standard) is large for games with two or three buttons, and small for games with four buttons or a D-pad.
- **Game size** of games with two screens, with one on each display: **Same on both**, or **Large**, as big as each display allows.
- **Bottom screen size** corrects the lower half if the two do not match on your device. The app asks the system for the real size of the displays, and knows those of the AYN Thor.
- **Background colour** is black or the same as the menus, wherever no picture is.
- **Unlit characters** shows the shapes that are off, as on a real unit held to the light: off, faint or strong.
- **Button names on screen**, on computers, (or the K key) is a quiet row, off as standard, with the names of the buttons this game uses, for the controller or keyboard you are holding. The picture makes room for it.
- **Bottom screen** is the one setting for the second display. **Black** keeps it dark, with only a dimmed menu button. **Other apps** leaves it to Android, for your home screen, a guide or a chat. For games with two screens, anything but **Game's lower screen** puts both on top.
- **Swap screens** exchanges the two displays, for all games.
- **Button labels**, for Judge, is English (HIT and DODGE), or Japanese as on the device.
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

Press **Import artwork** in **Settings**, in the library or in a game. Choose one or more artwork `.zip` files, or a folder of packs. On a computer you can also drop them on the window. Unpacked folders with a `.lay` file work too. Unpack `.7z` files first.

- The app finds the game by the file name, then by the layout inside. If neither is clear, it asks.
- An imported pack replaces the artwork in use. **Import artwork** in the game's Settings then offers the way back.
- Single files are copied into the app's own folder. Packs in a folder are read where they are.
- A damaged pack is refused, and the artwork you had stays.

## Building

### Mac

Needs CMake and the Xcode command line tools. Everything else is in this folder. With Xcode 26 or later installed, the app also gets its icon for dark mode.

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

Needs Xcode 26 or later. `tools/make_ipa.sh` makes `build/BeepWatch.ipa`. It has no developer signature, so it cannot be opened directly on a device: install it with a tool that signs it with your own Apple ID. Choose your games folder in the app, or put the zips into the Beep & Watch folder in the Files app.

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
| App, menus, layouts, controls, controls guide, cutting of the artwork | DrRetroMod | All rights reserved |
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
