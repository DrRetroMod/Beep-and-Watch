# Starting games from other apps

For makers of front ends and launchers, and for anyone who writes the entry for an emulator by hand.

Ready-made entries for many front ends are in [frontends](../frontends/README.md).

Beep & Watch has one way to be started with a game, and it is the usual one: hand it the game's file. It opens straight in that game, with the user's artwork, layout, controls and saved game. Closing the game goes back to where it was started from.

## Start a game

| System | How |
|---|---|
| Android | `am start -n app.beepwatch/.GwActivity -a android.intent.action.VIEW -d <address of the game file>` |
| Android, if you can only send a path | `am start -n app.beepwatch/.GwActivity -e rom <path of the game file>` |
| Mac, Windows, Linux | `BeepWatch <game file>` |
| Everywhere, without a file | the link `beepwatch://play/gnw_dkong` |

- **Android:** the address can be a `content://` or a `file://` one. Starting it from an app is the same: an intent for the component `app.beepwatch/.GwActivity` with the address as its data, or the path as the text extra `rom`. If you send a `content://` address, grant read access to it. The flags `--activity-clear-task` and `--activity-clear-top` do no harm.
- **Mac:** the program is `BeepWatch.app/Contents/MacOS/BeepWatch`. `open -a BeepWatch <game file>` works too.
- **Windows and Linux:** the link works as an argument. These editions have no installer that could register it with the system.
- **iPhone and iPad:** only the link. The game has to be in the app's library.

In the app, **Settings > Start games from other apps** shows the line for the device, to copy.

## Files

One zip for each game, named as in MAME, such as `gnw_dkong.zip`. In a link, `dkong` works as well as `gnw_dkong`.

1. The app looks for the name in the user's library. That needs no access to the file.
2. If the library does not have it, the app reads the file and recognises the game by its content, whatever the file is called. It is used where it is, and not copied.
3. If neither works, the app opens with a message that names the file and offers to choose the folder with the games.

On Android an app cannot read files by their path alone, so a path works only for games in the library. Ask your users to choose their game folder in Beep & Watch once, or send a `content://` address.

**Artwork** comes from the folders and packs the user chose in the app. For a game outside the library, the app also looks for a pack of the same name in a folder called `artwork` beside the game file. On computers, `--artwork FOLDER` adds one more place for that run.

## While another game runs

A new game replaces the one that is running, which is saved first. If it is the same game, it just goes on.

## Leaving

**Exit game** in the menu saves the game. If it was started from outside:

- on Android, the app closes and the front end is in front again
- on Mac, Windows and Linux, the program ends

A game started with the link on an iPhone goes back to the app's library, as an app cannot close itself there.

## Options on Mac, Windows and Linux

| Option | |
|---|---|
| `--fullscreen` | fills the display |
| `--artwork FOLDER` | also looks there for artwork, for this run |
| `--game NAME` | a game of the library instead of a file, such as `gnw_dkong` or `dkong` |
| `--` | what follows is a file, even if its name starts with a dash |
| `--version`, `--help` | |

Quote paths with spaces. If your program passes on any file name, put `--` before it.

| Exit code | |
|---|---|
| 0 | closed as usual |
| 1 | the display or the sound could not be opened |
| 2 | an option is wrong; the reason is printed |
| 3 | the game could not be started; the user has seen why |

## What will not change

This is version 1. Everything on this page keeps working in every later version: the package and activity names, the extra, the link, the options, the names of the game files and the exit codes. Things may be added, but nothing is renamed or removed. Tests run with every change hold the desktop part to it.
