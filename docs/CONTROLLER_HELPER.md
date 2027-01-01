# Controller guide (0.0.6, new drawing in 0.0.7)

A drawing of a controller on which only the buttons the current game uses are coloured and labelled. It shows what each button does without taking a display away from the game.

## The drawing

- One simple controller of our own, for all games: D-pad, two sticks, four face buttons, L1, L2, R1, R2, Start, Select. Unused parts stay grey.
- Buttons that do the same thing have the same colour. The label is always there too, so colour is never the only sign.
- Labels use the words printed on the unit (Jump, Eject, Hit), as in the controls editor. Buttons with the same action share one label where they are next to each other.
- It is drawn from the controls in force, with everything the player has changed for this game or for all games. Never from a fixed list.
- Letters on the face buttons, and the names of the others, are those of the controller in use, where SDL knows them; otherwise only their places are shown, with L1, L2, R1, R2, Start and Select. "Button letters" overrides that, for each controller.
- Light and dark, readable at arm's length on the lower display of an AYN Thor (3.9 inches).

As built in 0.0.7:

- Six calm colours, each with a light and a dark tone; no game needs more than four. Game A, Game B and Time are grey. White letters on the buttons.
- Names stand at the sides, level with their button, joined by a straight line. Upright, and beside the picture in the library, they are a list: every row has the same form, the buttons beside the name or, where one row would not fit, below it.
- Menu, Next layout and Swap stand in a row at the bottom, with the button in force. On devices with a Back key that is the one for the menu, and the small button is called Select.
- The game's logo, cut from its artwork, is above the drawing when a game starts. If it takes longer than 0.8 seconds the name stands there as text and stays. The library shows no logo.

## Only with a controller

- The helper exists only while a controller is connected and SDL knows it as a gamepad. Built-in controls, as on the AYN Thor, count.
- Without one there is no helper anywhere: no start screen, no picture in the game list, no "Controller guide" in the controls. On computers the keyboard has a guide of its own (0.1.0, below), touch buttons name themselves.
- A controller connected later: the game list and an open menu show the helper at once. A running game is never interrupted; the start screen comes the next time a game starts.
- The last controller disconnected: the helper disappears, the game list goes back to the full picture, an open start screen closes.
- "First time for each game" counts only when the start screen was really shown, so a game first opened without a controller still gets it later.
- With several controllers, the one used last decides the letters.
- Devices that only pretend to be a gamepad (some phones list their sensors or keys as one) must not bring it up: it needs at least a D-pad or stick and face buttons.

## Where it shows

1. **Game list, two displays.** The second display keeps the picture of the highlighted game and gets the helper beside it: below wide units, next to tall ones. The picture stays the larger of the two. It follows the highlight without delay or flicker. On one display the list stays as it is.
2. **When a game starts,** over the game's display, as a start screen with the game's name.
   - *Show controls guide*: **First time** for each game (standard), Every time, Never.
   - *Hide controls guide*: **On button press** (standard), After 3 seconds, After 5 seconds. Not shown when the guide never is. A press or tap always closes it.
   - Two displays: only on the main one, the upper display of the Thor, also when the screens are swapped or a game uses both. The other display already shows what it will show in play (touch controller, or its part of the game), but still: a tap there only closes the start screen.
   - The press that closes it does nothing in the game. The game does not run while it shows.
   - Games started from a front end behave the same.
3. **When paused, two displays.** The menu is on one display, the helper on the other.
4. **Menu > Controls, "Controller guide".** Opens the helper by itself, with the choice of the letters below it. Buttons pressed there light up in the drawing and do nothing in the game. Back, Esc, the menu button or a tap closes it.

Both settings are under Settings > Controls. It never stays on screen during play.

## The keyboard (0.1.0)

On computers the same guide exists for the keyboard, with the same settings, colours and ways to close it. It comes up when the keyboard was used last or no controller is there; the controller's when one was used last. "First time" counts for each of the two.

- A drawing of the keyboard: letters of the active layout, the shape with a flat or a tall Enter, the names of the other keys as on a Mac or a PC. Keys the game uses are coloured, the app's own (menu, layout, sound, volume, full screen) are grey, all others quiet.
- Below it, what they do, as the player has set it. In games for two the same button has one colour for both players.
- Below it first the keys one plays with, at full size. Then, smaller and quieter, Game A, Game B, Time, Alarm, ACL and the app's own. The room above the keyboard, below it and below the list is the same.
- Keys of the number block are shown only where they are the only ones for something. Letters the typeface does not have are shown as on an American keyboard.
- Nothing about the keyboard is stored, and no maker's logo is drawn.

## Done when

- The drawing matches the controls in force in all 56 games (test), also after changes by the player.
- No label is cut off or overlaps, in all games, on the lower display of the Thor and in a small window.
- Opening, closing and starting were tried on the virtual device with two displays, and with one.
- No press reaches the game when the helper closes.
- Connecting and disconnecting were tried in the list, on the start screen, in the menu and during play.
