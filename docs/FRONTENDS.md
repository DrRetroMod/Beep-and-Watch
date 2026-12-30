# Starting games from front ends (plan for 0.0.5)

Goal: a front end starts one game and Beep & Watch opens straight in it, with the user's artwork, layout and saves. Leaving the game returns to the front end. Nothing here is built yet.

**Principle (the user's decision):** Beep & Watch has one standard way to be started, and front ends adapt to it. The app has no code, files or settings for a particular front end, and we do not keep up with their changes. The standard follows what front ends already send to other emulators, so they need only their normal entry for an emulator.

## The standard, version 1

| Platform | Start a game |
|---|---|
| Android | `am start -n app.beepwatch/.GwActivity -a android.intent.action.VIEW -d <address of the game file>` |
| Android, for those that can only send a path | the same component with `-e rom <path>` |
| Mac, Windows, Linux | `BeepWatch <game file>` |
| All, without a file | the link `beepwatch://play/gnw_dkong` |

Promise: once released, these keep working in every later version. New things may be added, nothing is renamed or removed. That includes the package name, the activity name, the file names `gnw_*.zip` and the exit codes. A test in CI holds the desktop part to it.

## Which game is meant

One function takes whatever came in (path, `content://` or `file://` address, `gnw_dkong`, `dkong`) and finds the game:

1. By file name without its extension, among the games in the library. No access to the file is needed, so this works on Android without a permission for the front end's folder.
2. If the library does not have it, open the file that was handed over and identify it by its content, as an import does. It is used from where it is and not copied.
3. If neither works, open the library with a plain message naming the file and what to do (choose the game folder once).

Artwork comes from the folders the user chose in the app; for a file outside them, also from an `artwork` folder beside it.

## Android

- Component `app.beepwatch/.GwActivity`, exported already.
- Accept, in this order: `android.intent.action.VIEW` with a `content://` or `file://` address; the link `beepwatch://play/ID`; the text extra `rom` (also written `ROM`) with a path or address.
- Add an intent filter for VIEW with zip files. Check that it does not make the app a nuisance in the "Open with" list; if it does, leave it out, since front ends name the component.
- `onNewIntent`: with a game running, save it and switch. The same game again: just carry on.
- The activity is `singleInstance`, and many front ends send `--activity-clear-task --activity-clear-top`. That can destroy and recreate it within one process: SDL, the runner thread, the second display and the save must survive this. Test it first, it is the largest risk.
- Displays: a front end may start the app on either display (Cocoon can choose one). The picture must still go to the larger one and the controller to the other. The front end's own window on the second display must not stay on top of ours.
- Values from other apps are data: no path outside what the user can open, no command line options from extras.

## Mac, Windows, Linux

- A plain file as the argument starts that game: `BeepWatch "/path/gnw_dkong.zip"`. `--game` takes both ids. Options for front ends: `--fullscreen`, `--artwork FOLDER`.
- Mac: also files opened with the app (`open -a BeepWatch file.zip`).
- The link: registered by the Mac and iOS apps themselves. Windows and Linux have no installer, so there it works as an argument only.
- Closing the game ends the program with exit code 0, and with another code if the game could not be started.
- Escape opens the menu as before; "Close game" is there.

## In the app

- Started by a front end: no splash, no library, no folder question if the game was found.
- Menu: "Close game" saves and returns to the front end. In a game started from the library it stays as it is now.
- Settings, "Start from other apps": shows the line for this platform with a Copy button. Nothing about single front ends.

## Documentation

One page, `docs/LAUNCHING.md`, linked from the README: the table above, what happens on errors, how artwork is found, and that it is stable. It is written for makers of front ends as well as users.

## Compatibility, only to check the standard against

What the front ends send today, looked up on 2026-12-30. These are not files we maintain.

| Front end | Its placeholder for the file | Fits |
|---|---|---|
| ES-DE | `%ROMPROVIDER%`, `%ROMSAF%`; desktop `%ROM%` | VIEW; file argument |
| Daijishō | `{file.uri}` | VIEW |
| Cocoon | reported to read Daijishō's platform files | VIEW, to be confirmed |
| NeoStation | `{file.path}`; desktop the same | `rom`; file argument |
| iiSU | `%ROM_URI%`, `%ROM_PATH%` | VIEW, or `rom` where its `file://` crash (issue 509) strikes |
| LaunchBox | `{file.uri}` on Android; Windows: program and file | VIEW; file argument |
| Playnite, Pegasus, Lutris, Steam | program and file | file argument, to be confirmed |

## Checks

- Every Android command above through `adb shell am start`, from cold, while a game runs, with the flags above, with a file inside and outside the library, and with a file that is no game. The Android emulator needs 7.4 GB of free disk space.
- Desktop: file argument with spaces and accents in the path, exit codes, save kept.
- In real front ends as far as possible, with nothing but their own way to add an emulator.
- Only on the user's Thor: which app gets the second display when a game starts and when it is closed.
- Telling makers of front ends about the standard is public and needs the user's yes each time.
