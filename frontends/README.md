# Beep & Watch in your front end

Pick your front end, copy the text, and start your Game & Watch games from there. A game opens straight away with your own artwork, layout, controls and saved game. **Exit game** in the menu brings you back.

## First, once

1. Open Beep & Watch and choose the folder with your games and artwork. On Android this lets it start every game, also from front ends that only send a file name.
2. In the front end, use the same folder of zips. They are named as in MAME, such as `gnw_dkong.zip`.

## Any other front end

Every front end that lets you add an emulator can start Beep & Watch. It has to call the app and hand it one thing: the zip of the game. Look for "custom emulator", "add emulator" or "add player".

### Android

| It asks for | Enter |
|---|---|
| Package | `app.beepwatch` |
| Activity or component | `app.beepwatch/.GwActivity` (in full: `app.beepwatch.GwActivity`) |
| Action | `android.intent.action.VIEW` |
| Data | the address of the game file (`content://` or `file://`) |
| Extra, only if it cannot send an address | name `rom`, type text, value the path of the game file |
| File type | `zip` |

As one line, with the address or with the path:

```
-n app.beepwatch/.GwActivity -a android.intent.action.VIEW -d {file.uri}
```

```
-n app.beepwatch/.GwActivity -e rom {file.path}
```

Put your front end's own word for the file in place of `{file.uri}` or `{file.path}`: `%ROM%`, `{rom}` and so on. Some want `am start ` in front. Use the address if you can. With the path, the game has to be in the folder you chose in Beep & Watch.

### Windows, Mac and Linux

| It asks for | Enter |
|---|---|
| Program | `BeepWatch.exe` on Windows, `/Applications/BeepWatch.app/Contents/MacOS/BeepWatch` on a Mac, `BeepWatch` on Linux |
| Arguments | `--fullscreen "{file.path}"` |
| File type | `zip` |

Keep the quotation marks, for paths with spaces.

### What happens then

1. The app takes the game from the user's library by its file name. If it is not there, it reads the file it was given and recognises the game by its content.
2. The game opens with the user's artwork, layout, controls and saved game. No library or start picture comes first.
3. **Exit game** in the menu saves the game and closes the app, so the front end is in front again. On a computer the program ends with code 0, or 3 if the game could not be started.

### If it does not work

| You see | Try |
|---|---|
| Beep & Watch opens with a message about the file | Choose the folder with your games in the app once |
| The front end crashes or reports an error on Android | The line with the path (`-e rom`) |
| Nothing starts on a computer | The full path of the program |

## Android

### Cocoon

Entry for its Game & Watch platform: [cocoon/player.yaml](cocoon/player.yaml)

```yaml
  - name: Beep & Watch
    app: app.beepwatch/.GwActivity
    action: view
    game: uri
    files: [zip]
```

Cocoon takes its emulators from [its own list](https://github.com/inssekt/CocoonFE/tree/main/android), in `gameandwatch.yaml`.

### iiSU

Add [iisu/emulator.json](iisu/emulator.json) to the `emulators` of Game & Watch in iiSU's `emulators.json`, which other users report under `Android/media/` in the folder `emulators` of iiSU. If the app is not recognised, add [iisu/supported_emulator.json](iisu/supported_emulator.json) to `supported_emulators.json` as well. Keep a copy of both files first.

```
app.beepwatch/.GwActivity -e rom %ROM%
```

This sends the path, so the game has to be in the folder you chose in Beep & Watch.

### ES-DE

Copy both files from [es-de/android](es-de/android) into `ES-DE/custom_systems`, start ES-DE again and put your games in `ROMs/gameandwatch`. Beep & Watch is then the first emulator for Game & Watch, and ES-DE's own choices stay. If you already have files with these names there, add the entries to yours instead.

### Daijishō

Beep & Watch is in [Daijishō's own list](https://github.com/TapiocaFox/Daijishou/tree/main/platforms). Download the **Nintendo - Game & Watch** platform again and choose **Beep & Watch** as the player.

To add it by hand instead, add a player with these arguments to your Game & Watch platform. As a file: [daijisho/player.json](daijisho/player.json).

```
-n app.beepwatch/.GwActivity
 -a android.intent.action.VIEW
 -d {file.uri}
```

Accepted file names: `^(.*)\.(?:zip)$`

### LaunchBox for Android

**Manage emulators > Add > Custom Emulator (With Code)**, then:

```
-n app.beepwatch/.GwActivity -a android.intent.action.VIEW -d {file.uri}
```

### NeoStation

Entry for its system `gw`, for Android and computers: [neostation/emulator.json](neostation/emulator.json). It comes from [NeoStation's own list](https://github.com/misobadev/neostation-frontend/tree/main/assets/systems).

### Pegasus

Copy [pegasus/android.metadata.pegasus.txt](pegasus/android.metadata.pegasus.txt) into the folder with your games as `metadata.pegasus.txt`.

## Windows, Mac and Linux

| Front end | What to enter |
|---|---|
| **ES-DE** | Both files from [es-de/windows](es-de/windows), [es-de/macos](es-de/macos) or [es-de/linux](es-de/linux) into `ES-DE/custom_systems`. They list the places where ES-DE looks for the app |
| **LaunchBox / Big Box** | Add an emulator, choose `BeepWatch.exe`, default command line `--fullscreen`, platform Nintendo Game & Watch |
| **Playnite** | Add an emulator with a custom profile: `BeepWatch.exe`, arguments `--fullscreen "{ImagePath}"`, file types `zip` |
| **Pegasus** | [pegasus/desktop.metadata.pegasus.txt](pegasus/desktop.metadata.pegasus.txt) as `metadata.pegasus.txt` beside your games. If `BeepWatch` is not found, write its full path |
| **Steam, Lutris and others** | The program is `BeepWatch`, the arguments are `--fullscreen "/path/to/gnw_dkong.zip"` |

On a Mac the program is `/Applications/BeepWatch.app/Contents/MacOS/BeepWatch`.

## iPhone and iPad

A link opens a game that is in the app's library, for example from Shortcuts: `beepwatch://play/gnw_dkong`

## What has been tried

These entries follow what each front end documents or uses for other emulators. They have not been tried in every front end yet. If one works or needs a change, please [tell us](https://github.com/DrRetroMod/Beep-and-Watch/issues) with the name and version of your front end.

## For makers of front ends

Please include Beep & Watch. One entry gives your users 56 Game & Watch games, on two displays where the device has them, and saves each of them the setup by hand. You are welcome to copy everything in this folder into your project, without asking.

- The way to start a game is the same on every version and will not change: see [docs/LAUNCHING.md](../docs/LAUNCHING.md) for the full promise, errors and exit codes.
- Android package `app.beepwatch`, activity `.GwActivity`. Files: `.zip`.
- If something is missing for your front end, open an [issue](https://github.com/DrRetroMod/Beep-and-Watch/issues) and we will look at it.
