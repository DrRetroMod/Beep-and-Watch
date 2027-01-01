# Game & Watch emulator: research and design

Researched 2026-12-29. "Source" means I read the code; "reported" means a project or website says so and I did not verify it. Nothing has been built or run yet.

## 1. The hardware

Every Nintendo Game & Watch from 1980 to 1991 runs on a Sharp 4-bit microcontroller clocked by a 32.768 kHz watch crystal. There is no framebuffer: the chip switches pre-shaped LCD segments on and off.

| Chip | MAME entries* | ROM | Display | Sound |
|---|---|---|---|---|
| SM5A | 17 | 1.8 KB | 9 groups x 4 segments x 2 commons | Program toggles a pin |
| SM510 | 18 | 2.7 KB | 2 groups x 16 x 4, plus blink-capable `bs` lines | Pin gated by the clock divider |
| SM511 | 20 | 4 KB | As SM510 | Separate 256-byte melody ROM |
| SM512 | 4 | 4 KB | 3 groups x 16 x 4, plus `bs` | As SM511 |

*59 `gnw_` entries in MAME's driver, including variants. 15 are Multi Screen: 12 stacked vertically, 3 side by side (Mario Bros., Rain Shower, Life Boat).

Not dumped or emulated, per MAME's notes: the tabletop Donkey Kong Jr., Snoopy and Popeye, and the Tetris Jr. prototype. MAME assumes the first three match their Panorama versions.

## 2. How existing projects do it

| Project | Approach | Licence | What we take from it |
|---|---|---|---|
| [MAME](https://github.com/mamedev/mame) | Real ROM on an emulated chip | `sm510` CPU and `hh_sm510` driver files are BSD-3-Clause; MAME as a whole is GPL-2 | CPU behaviour, per-game wiring, reference for testing |
| [gw-libretro](https://github.com/libretro/gw-libretro) (RetroArch) | Hand-written **simulations** converted from MADrigal's Delphi code. Runs no original ROM | zlib core; games licensed separately | Little: it cannot be accurate by design |
| [segment](https://github.com/MMagTech/segment) | Sharp CPUs in Lua, packed for the RetroArch core | BSD-3-Clause | Trace-testing method, notes on artwork-pack quirks |
| [Yokoi](https://github.com/RetroValou/Yokoi_Game_-_Watch_emulator_3ds) | Real emulation on 3DS, Android and Linux handhelds, with dual-screen support | README says public domain | Proof that Android dual-screen works; its pitfalls |
| [fpga-gameandwatch](https://github.com/agg23/fpga-gameandwatch) | Chip in hardware (Pocket, MiSTer) | MIT (MiSTer parts GPLv3) | Independent CPU docs, scanned Sharp datasheets |
| [LCD-Game-Emulator](https://github.com/bzhxx/LCD-Game-Emulator) / [Shrinker](https://github.com/bzhxx/LCD-Game-Shrinker) | MAME-derived core for modded hardware | GPL-3 | Reference only; do not copy code |

**Yokoi is the closest thing to this project.** Its gaps are our reason to exist:

- No Windows, macOS or iOS version.
- Users must run Python scripts to build a ROM pack first.
- Its README lists "very imperfect sound" on SM510 games and occasional end-of-game freezes on SM5A games.

## 3. What accuracy requires

**CPU.** Port MAME's four cores. Details that are easy to miss (source):

- The low 6 bits of the program counter step through an LFSR sequence, not +1.
- A skipped instruction still takes its full time.
- `CEND` halts the CPU until a key press or the 1-second tick.
- SM511/SM512 can switch between 8 kHz and 16 kHz instruction rates.
- Multiple active input strobes are ORed together.

**Sound.** The output is a 1-bit pin that can change on any 32.768 kHz tick. Record it on every tick and resample with a band-limited filter. Naive resampling aliases. Add an optional piezo-speaker response filter.

**LCD.** This is where we can beat MAME:

- SM5A games visibly flicker without persistence. MAME uses a 1 kHz counter per segment (8 ticks to turn on, 17 to turn off by default) and overrides it for games such as Turtle Bridge and Squish, where unwanted segments would otherwise appear.
- MAME's output is strictly on or off. Its source notes that its SVG screen cannot set brightness per segment.
- We keep a continuous darkness value per segment, giving real fades and ghosting. The curve needs calibrating against slow-motion video of a real unit.

**Known limits, even in MAME (source):** 20 melody ROMs, 16 of them for Nintendo entries, were reconstructed from playback and still need verification. A few SM511 opcodes are educated guesses. "As accurate as MAME" is testable; "identical to hardware" needs real units.

## 4. Architecture

```
MAME ROM zip + artwork zip
        |
   Importer (on device): verify hashes, parse SVG + .lay
        |
   Core (C++17, no dependencies): CPU, LCD state, 1-bit audio, save states
        |
   Renderer + audio + input
        |
   Shells: SDL3 desktop | SDL3 iOS | Android (SDL3 + second-display code)
```

**Language: C++17.** MAME's reference is C++, it builds on all five platforms, and Clang, CMake, Xcode and the Android NDK are already on this Mac. Rust would work but means retranslating the reference.

**Core.** A plain library with `load`, `run(ticks)`, `set_input`, `segments`, `audio` and `save/load_state`. It is deterministic, so every bug can be replayed. A libretro wrapper would be a cheap extra later.

**Game table.** Per-game chip, input wiring, mask options, screen layout and LCD timing, generated from MAME's BSD-licensed driver file.

**Importer.** Users pick their MAME zips and play, with no scripts. Segments are SVG shapes whose `title` is `x.y.z` (group, segment, common). MAME uses a modified nanosvg because the upstream version does not expose `title`; we need the same small patch.

**Renderer.** Draws in layers, once per display:

1. Backdrop (printed scenery)
2. Faint "off" segments (adjustable)
3. Segment shadow, offset onto the backdrop
4. Active segments, multiplied by darkness
5. Coloured overlays, glass reflection, bezel and unit art
6. Pressed-button art

**As built:** layouts become a flat list of textured rectangles with a blend mode and tint, drawn with SDL_Renderer (Metal on the Mac, and it has back ends for the other platforms). LCD segments are rasterised once, then only changed areas are recomposed. No OpenGL code was needed on the desktop. On Android the second picture is drawn to a texture by the same renderer, read back and posted to its own surface, only when it changed.

## 5. Screens

| Mode | Behaviour |
|---|---|
| Single screen | Whole unit, LCD only, or both LCDs stacked / side by side |
| Dual screen | Upper half on the upper panel, lower half on the lower, same real size, meeting at the hinge |
| Single-LCD game on a dual device | LCD or whole unit on one panel; touch buttons or nothing on the other |
| Desktop | One window |

**As built, layouts (0.0.2):** `app/menu.cpp` holds the layouts, the menu and the button names on screen; `app/play.cpp` draws them. There are four kinds of layout: one-LCD and two-LCD games, each on two displays and on one. Every kind has a standard, and every game can differ from it. (The list of layouts became the page "Screens" in 0.0.6, see below.) The same LCD is shown twice only in "LCD + whole device": the LCD large, and the unit with its own buttons on the other display. The two come from different pictures, so a second `GameView` holds those of the unit and borrows the LCD textures of the first.

**As built, touch buttons from the artwork (0.0.3):** `app/pieces.cpp` places them; `app/cuts.inc` held the areas until 0.1.0, when the cut-out pieces were removed (see there). "Touch button style", as it is called now, has three choices: large device buttons (one piece for each thumb and the small buttons on their own), device panels (all that is beside the LCD) and plain circles. The areas are fractions of the unit picture, one set for each kind of shell and a few for single games, kept clear of edges, the LCD frame and half-cut print. `GameView::plates()` gives them only if every button needed to play lies on one, and only if the picture has the expected shape; otherwise the whole game gets the plain look. That covers Boxing, Donkey Kong 3 and Donkey Kong Hockey, games without artwork, and unusual packs. Sizes are in millimetres: a layout whose buttons would be too small is dropped for the next simpler one, except panels on a display of their own. If the LCD alone is shown, the pieces come from the second `GameView`, which is also used for "LCD + whole device". In 0.0.4 the large device buttons became the device controller, below. Held buttons show the pack's pressed picture, or the shade from `kPressed` in `app/hotspots.inc`. Tests: `--touch` acts as a phone without a controller, and `--key SECONDS:touchtest` presses every touch button in its middle and reports anything else that reacts.

**As built, the device controller (0.0.4):** `app/face.cpp` builds one picture for the whole area of the touch buttons, once per game and size, in memory only (stored since 0.0.7, see below). The surface is the unit's own colour and texture, continued from a clean area. The buttons, labels, plates and logo are cut out of the unit picture by how far they differ from that surface (`matte()`), and placed again. `app/face.inc` has the areas for each kind of shell and for single games, `app/shells.inc` which shell a game has. Sizes are in millimetres: 13 for a thumb's button and about 9 for a small one, with the space between them given up before the size. The logo is left out where it does not fit. If something needed is missing, the look falls back to plain buttons on the unit's colour (Boxing, Donkey Kong 3, Donkey Kong Hockey), and without artwork to plain ones. On two displays it fills the second, on an upright phone all below the picture, on a phone held sideways the whole display around the picture. Fold-outs then hold two sets of pictures. On the Mac the app needs about 250 MB either way, but its process looks larger, since the system keeps freed memory.

**As built, sizes on the device controller (0.0.5):** units of one shell share one line in `app/face.inc`: button sizes, places, name and logo, so that games of a family look alike. The areas of a left and right pair are cut to the same height; what then still differs (0.4 mm on Black Jack) is in the artwork itself.

**As built, around the game (0.0.5, settings changed in 0.0.6):** `black` and `device_around` in the settings make three choices: Black, Device and Match theme. A 0.0.4 file has only `black`, which keeps its meaning. `PlayScreen::behind()` draws the unit under a single LCD. Both pictures hold the LCD itself, so the unit is scaled and placed by that, and the LCD is then drawn over it exactly as with Black. Nothing is loaded for it that the device controller does not need as well. Two-screen games and games without artwork stay black, and so do touch layouts, which have the unit's surface already.

**As built, Screens (0.0.6):** `app/screens.cpp` holds the one page about the picture: its rows, their names and the drawing, for a game and, in the library, for all of a kind. `Layout::around` replaces `device_around`, so the unit around the LCD belongs to the layout and can differ by game; `black` is only what fills the rest. A file with `layouts 4` or less and `device_around 1` gets `around` in every layout that shows the LCD alone, unless `black` was 0, where it had no effect. What does not apply is kept but not shown: `chosen_layout()` is what is stored, `shown_layout()` what comes of it. `Place::Best` is now read as `Stacked`, which it already looked like. The rows are named by where the displays are, so swapping exchanges them. "Next layout" goes through `game_layouts()`, the game's own row.

**As built, Screens & touch (0.0.8):** the page is the same for all games, in the library and in a game. `App::usual` still has four entries, but `set_usual()` keeps picture, unit around it and the other display equal for both kinds with as many displays; only place and size belong to two-screen games. `layouts 7` marks that. From older files the choice for one-screen games becomes the one for all; layouts of single games stay exactly as they were. Files with the untouched old standard get the new one: full screen with device on two displays. The standard for fold-out games changed again in 0.1.0, see there. `touch_rows()` says which rows about touch buttons would change something.

**As built, lists (0.0.8):** everything that scrolls uses `Scroller` in `app/app.cpp`: it follows the finger, runs on by the clock, and a touch that stops it presses nothing. A second tap at the same place within 75 ms of the first is a bouncing finger and counts once in menus, not in games.

**As built, what appears together (0.0.8):** the start screen spreads over both displays. A game appears when everything both displays show is there, or after 1.2 seconds, all in one fade; until then the machine waits. The second display's surface is filled with the menus' colour as soon as Android hands it over, so it never shows black.

**As built, fold-out games on two displays (0.1.0):** the standard is one screen on each display with the touch buttons below the lower one, whether or not a controller is connected, so one that sleeps or connects moves nothing. `split_keys` ("Show touch buttons" under "Two-screen games", `splitkeys` in the settings, standard: always) is the choice for the larger picture without them; `show_keys` stays the one for phones and one display. `layouts 8` marks this. A file with `layouts 7` may hold `Place::Best` for the standard ("never chosen"), which becomes the new one; every own choice stays.

**As built, layouts on one display held sideways (0.1.0):** `Between::Alone` in `app/face.cpp` looks for the largest screen of a one-screen game, exactly in the middle, with the buttons around it: first in coarse steps over the forms of the small buttons, then in fine ones. The boxes of the family decide, so its games are alike. `app/rounds.cpp` does the same for the three Micro Vs. units with one wide screen. Two-screen games are `Stacked` or `Side`. In `Side` the word printed below a cross is a piece of its own; only Donkey Kong, whose cross stands on a wooden plate, has no room for it. Names since 0.1.0: "Game only", "Game with device" and "Whole device"; older texts here say "Full screen".

**As built, touch buttons (0.1.0):** `Like the device` is made by `app/face.cpp`; `app/plain.cpp` draws plain shapes at the same places. The cut-out pieces and the panels of 0.0.3 are gone, and a saved `touch panels` is read as `Like the device`. The menu's button is drawn on every touch device, with or without a controller, at least 48 dp large to touch, on the lower of two displays.

**As built, Judge's labels (0.1.0):** `app/labels.cpp` has the only table of words. It covers the Japanese print with metal from beside it and writes the English words, in memory, when the picture of the unit is read. It does so only if it finds print and clean metal where the table says; otherwise the picture stays as it is. `own_labels` in the settings keeps the choice for the original.

**As built, keyboard guide (0.1.0):** `app/keyboard.cpp` is the counterpart of the controller guide and shares its colours and rules (`docs/CONTROLLER_HELPER.md`). Letters come from the system's active layout. The shape is asked from macOS (`app/keys_mac.cpp`, which also reads the two keys SDL leaves out on European Macs), elsewhere it follows from the layout. Whichever of keyboard and controller was used last decides which guide is shown.

**As built, first start (0.1.0):** `app/tour.cpp`. `App::tour` is the page to go on with, saved as `tour`; it is set only when there are neither settings nor a library, and shown only in the library, so a game started from another app is never held up. The pictures are made by a `PlayScreen` that runs nothing and saves nothing, with the choice on the card, one after the other.

**As built, waiting colours and memory (0.1.0):** `Face::plain()` works out the colour of the finished surface from the artwork before the pictures are made, so the background a game opens on is the one it keeps. `App::slim()`, called when the system runs low on memory and when the app goes to the background, frees the copies of the pictures that are only kept to draw them again, and in the first case the kept layouts too. What is on the display stays; a copy that is needed again is read again from the files. SDL hands the signal for little memory only to event watchers, never to the queue, so `main.cpp` notes it there and acts in the next round.

**As built, start on Android (0.1.0):** `GameActivity` reads the theme from the settings before the first picture and covers both displays with the start screen's colour until `android_shown()` says that ours is there. From Android 12 on it also tells the system the theme, so the system's own start picture has the same colour from the next start on.

**As built, licences (0.0.8):** `tools/embed.cmake` puts LICENSE and third_party/LICENSES.md into the app, so every package holds them.

**As built, artwork versions (0.0.6):** `versions_of()` in `app/game.cpp` offers only views that differ visibly from each other. It leaves out the closed lid, bare scans, the plain LCD and the backdrop, which only makes the device smaller, puts views together that differ only in shadow, reflection or frame, and draws the rest at 96 x 64 on the CPU, once with the LCD off and once with all of it lit, which shows coloured foils. Two count as the same if less than 0.3 % of the dots differ. It runs when the page is first opened. A view chosen in an older version keeps its look until another is chosen.

**As built, controller helper (0.0.6):** `app/helper.cpp` works out what each button does from the controls in force and draws it; `docs/CONTROLLER_HELPER.md` is the plan it follows. "Controller guide" is in the controls page of a game, not in the menu, where an eleventh row did not fit the Thor.

**As built, kinds of controller (0.0.6):** SDL reports face buttons by place, and so does Android's own layout file for the Switch Pro Controller, so nothing is swapped twice. Only names follow the kind: `source_name()` takes them from SDL's type of the controller, and `menu_button()` makes the button with the A OK and the one with the B Back. Up to 0.0.5 the lower one was always OK, which was wrong for Nintendo's. The controller built into a handheld often passes for an Xbox one: the AYN Thor is known by its name (`GameActivity.builtInPad()`) and shows no letters until the user sets them. "Button letters" is kept per controller, by SDL's GUID.

**As built, loading (0.0.7):** the pictures of the touch controller are made on the loader thread (`app/pictures.cpp`) and kept in `faces` in the app's data folder, one file for each game and size, at most 60 MB; the logos are kept there too. A file counts only if version, artwork and settings are the same and its checksum is right; otherwise it is made again. If it cannot be written, nothing else changes. When the layout changes, the old picture stays until everything for the new one is there, so no frame shows a mixture or an empty place.

**As built, opening a game (0.0.7):** the game highlighted in the library for 0.3 seconds is read in the background (`PlayScreen::prepare()`), one at a time. That starts sooner with the mouse on it, and at once when a finger goes down on it. It stops when the highlight moves on, does not run while the list scrolls, and its memory is given back when the system is short of it or the app goes to the background. Opening the game takes over what is there, or waits for the rest of it. The pictures of a view are decoded three at a time. The sound is opened on the play thread, because some sound cards take a second to answer.

**As built, the unit in the middle (0.0.7):** with "Full screen with device" the unit is placed by itself, by the outside of the dark frame around its screen, which `GameView::middle()` finds in the picture. The screen can sit to one side within that frame, as on Chef; that is how the unit is. Without a frame (Panorama and tabletop units) the middle of the opening counts. Up and down this is done only where the display has room for the frame. With one half on each display, both are moved by the same amount, so that they stay in line.

**As built, Show clock and Set alarm (0.0.7):** `try_press()` in `app/clock.cpp` presses the button on a third copy of the machine, from the current state, and looks at what comes of it. During a round 41 of the 56 units ignore Time and 15 end the round. The first is said in a message, the second asked first. No list of games is involved. Whether a round is running is told by the display: not if it shows the time, or the alarm, or if nothing moves and no button does anything; when in doubt the app asks. The buttons of the unit itself are not touched by this.

**As built, names in the menus (0.0.7):** only words that people see changed. The settings file has the same keys and values as before. The drawing of the controller is always "controller guide", the row on the screen always "button names".

**As built, starting from other apps (0.0.5):** `app/launch.cpp` turns whatever comes in into a name to look up or one file to read; `docs/LAUNCHING.md` is the promise. On Android `GwActivity` is only the way in: it shows nothing and starts `GameActivity`, which has a task of its own, so another app's flags can never end a running game. Debug builds take `--ez timing true` and log how long things take.

**As built, Restart game and Reset (0.0.5):** Restart goes back to where the unit shows the time and waits for Game A or B, with the clock, the high score and the alarm kept. Most units ignore Time during a round, and some that take it lose the high score. So `show_time()` in `app/clock.cpp` lets a second copy of the machine play on with nobody at the buttons until it has taken Time steadily for 90 s of its own time, then presses it. This runs on a thread of its own and takes at most about half a second; from a quarter of a second on the app says so. After 30 minutes of machine time it gives up and the round goes on (the longest measured need was 7 minutes, Pinball and Judge). Reset is the unit's ACL: as new batteries, and always asked first.

**As built, two-screen games on two displays (0.0.4):** the standard puts both LCDs on the first display and the controller on the second. `Place::Best` is the standard of each game, which is the same for all of them now. A layout that was chosen stays. Up to 0.0.3 the standard, the whole device split at the hinge, was written to the settings as if chosen, so it cannot be told from a choice and becomes the new standard. A choice for a single game always stays. The marker `layouts 4` says that this was done. Layouts with a display full of button names are gone; saved ones become touch buttons.

**As built, menu and Back (0.0.4):** `RowList`, the rows about the whole app and `ControlsEditor` in `app/settings.cpp` are shared by the menu of a game and the settings of the library. `GameActivity` catches Android's Back key before SDL, which takes the one of a device with its own buttons for a controller's Select (Game B), and sends it once per press as `SDL_SCANCODE_AC_BACK`: it opens the menu, then goes one page back, then to the game. In the library itself it leaves the app. `--back-key` shows the button names on a computer as if there were such a key. Controls for all games leave out player 2, and allow one key for two actions if no game has both. Android calls anything with arrow keys a controller, even a fingerprint sensor or a keyboard, so `App::real_pad` looks for sticks, a hat or controller-only buttons before the touch buttons give way. A second display that goes away asks for one more picture, since an idle game draws nothing.

- *Two LCDs above each other, two displays:* the upper half stands on the lower edge of the upper display, the lower half hangs from the upper edge of the lower one, both centred. The scale comes from the real dots per inch (`app/displays.h`): those of the AYN Thor are listed (6.0 and 3.92 inches); otherwise Android's `xdpi` and `ydpi` are used, unless they differ from each other by more than 10 % or from the drawing density by more than a factor of two, in which case the density is used. The user can correct the lower half by 1 % at a time.
- *Side by side:* both LCDs stay on the game display. Displays above each other would tear the picture apart where the characters cross.
- *Swap* is remembered separately for one-LCD and two-LCD games, since swapping the halves of a fold-out unit only makes sense when the app runs on the lower display.

**As built, LCD only:** the pack's own "Background Only" view is used (all supplied packs have one), or the device view if there is none. `GameView::measure()` draws it once with blank LCDs and finds the frame: the dark (or, on the see-through units, white) margin along each side. The LCD is cut out just inside it, with corners as round as the frame's. Units without a frame in their picture are shown whole. This works from the pictures, so it also fits imported artwork.

**As built, drawing:** the window is drawn only when something may have changed: for a few frames after any input, for a second after returning, and when `tick()` of the current screen reports a changed LCD, a message that ends or a countdown. Otherwise the loop waits for events and looks at the LCD every 8 ms. `--check-idle` draws anyway and fails if a picture that would have been left out differs.

**As built, iOS:** `app/platform_ios.mm` shows the system's folder and file picker and keeps bookmarks, so chosen folders are read in place and stay readable. Paths inside the app's own container are corrected at start, since it moves with every update. The picture keeps to the safe area, and nothing is drawn in the background. A controller counts once it has been used.

**As built, controls:** `app/controls.cpp` works out the standard keys and buttons from each unit's own layout (one button per thumb, corner pairs, split rockers) and holds the changes to them, for all games or for one. Changes come first; whatever loses its button that way keeps its others or gets a free one, and `tests/controls_test.cpp` checks that no change on any game leaves two functions on one button. SDL knows the layout of most controllers; for others `map_unknown` assumes the usual order of plain USB pads.

**Android constraint (source).** SDL3 allows only one window on Android; a second returns "Android only supports one window". The second display therefore needs our own `Presentation` with its own GL surface, which is what Yokoi does.

Lessons from Yokoi's code and reports:

- Find displays through `DisplayManager`; never hardcode IDs. The AYN Thor reports the top screen as primary, others the bottom, so a **swap screens** option is essential.
- Touching the second display moves focus there. Forward controller input or the buttons stop working.
- Recreate the second display after pause and resume.
- Drive emulation from its own clock, not either display's refresh.

## 6. What makes it feel authentic

- Working clock and alarm. These units were never switched off, so save on exit and restore on launch.
- **As built:** on return, the time cells in the chip's RAM are moved forward by the time away, using a table made by `tools/gw_clock.cpp` (`app/clocks.inc`). When the unit shows the time, the chip then runs up to the next minute so that it redraws the digits itself. During a game only the hidden time cells change. `--check` compares this with really running 7 and 125 minutes, on every game.
- **As built:** the machine and its sound run on their own thread (`app/runner.cpp`), so slow drawing cannot interrupt them. It follows the sound card's clock. SDL reports going to and coming from the background only to event watchers, never through the queue, so `app/main.cpp` pauses and resumes the thread from a watcher.
- **As built:** imported artwork (`app/import.cpp`) is checked before use: every picture a view needs must be present and sound, sizes are limited, and names are only looked up inside the pack.
- All real buttons: Game A, Game B, Time, Alarm and the recessed ACL reset.
- Haptics and animated button art on touch devices.
- Crystal Screen (transparent), Panorama (mirrored) and Tabletop looks as per-game presets.
- Optional factory cheats that exist in the ROMs, such as infinite lives.

## 7. Legal and store constraints

Not legal advice.

- Ship no ROMs, segment graphics or artwork, and do not link to them. Artwork packs belong to their creators.
- Avoid "Nintendo" and "Game & Watch" in the app name and icon.
- Keep the MAME copyright notice for derived files. Reuse only files marked BSD-3-Clause.
- iOS: Apple has allowed retro console emulators since 2024 (reported). Check current guideline 4.7 before submitting.

## 8. Build order

Status, 29 December 2026: milestones 1 to 3 are built on the Mac for all 56 supplied games, along with the artwork part of 4 and saved states. Clock catch-up is built and checked on all 56 games. The Android version (milestone 5) runs on an emulated dual-screen device with touch, simulated controller, sound and saving; it has not run on a real AYN Thor. Not done: comparison with real hardware, and Windows, Linux and iOS.

| # | Milestone | Done when |
|---|---|---|
| 1 | SM5A and SM510 cores, command-line runner | Instruction traces match MAME on a scripted run for one game per chip |
| 2 | Importer and Mac window, single LCD | *Ball* and *Donkey Kong Jr.* playable with sound |
| 3 | Multi Screen layouts, SM511/SM512 melody | *Donkey Kong* and *Zelda* playable |
| 4 | LCD response, shadows, unit artwork | Compared side by side with video of real hardware |
| 5 | Android, single then dual screen | Runs on a real dual-screen device |
| 6 | Windows and Linux packages, save/clock catch-up | All 59 entries boot and respond to input |
| 7 | iOS | Runs on a device; store decision made |

Android comes before Windows and Linux because the second display is the largest technical risk; SDL3 covers the desktops.

## 9. Needed from you

- MAME-format ROM zips from units you own (start with `gnw_ball`, `gnw_dkjr`, `gnw_dkong`), plus matching artwork zips.
- A try on the target device, the AYN Thor.

## Updates (0.0.2)

`version.txt` holds the version of every edition. `app/update.cpp` compares versions, reads GitHub's list of releases (`/releases/latest` leaves out prereleases) and checks a download; `app/updates.cpp` decides when to ask and what to say. The one GET is `NSURLSession` on Apple systems, WinHTTP on Windows, `HttpURLConnection` on Android and libcurl on Linux, loaded only when it is needed and present. Requests carry the User-Agent `BeepWatch` and nothing else about the user. Only https is followed. The APK's address must lie in this project's release of that version, and its size and SHA-256 must be those GitHub gives; otherwise the file is deleted and the release page offered.

`gw-update-test` runs this against `tests/update_server.py`, a server on the same computer. Only that program is built with `GW_UPDATE_TEST`, which is what lets it ask somewhere else and without https.
