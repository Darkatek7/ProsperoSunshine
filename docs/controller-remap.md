# Button swaps per game

Some players need a different button layout in each game: the console's own accessibility remapping is one layout for
every game, and changing it by hand before each game takes time (GitHub issue 74). The host can swap buttons of the
controllers of a stream per game instead: a file names the game and the buttons that trade places, and the host applies
them while that game has the screen. Without the file nothing changes.

## The file

`/data/prosperosunshine/button_remap.txt`, a plain text file, one line per game:

```
# Lines starting with # are comments; a # after a line comments out the rest of it.
PPSA01234 cross=circle l1=r1
CUSA12345 square=triangle l2=r2   # PS4 game: Square and Triangle, and the two triggers
```

- The first word is the game's title ID, four letters and five digits (`PPSA01234`, `CUSA12345`), in upper or lower case.
  `APPS` on the control socket lists the installed games with theirs.
- Each word after it is a swap, `a=b`: pressing `a` presses `b` in the game and pressing `b` presses `a`. Buttons always
  swap in pairs, so no button is lost and none is pressed twice.
- Names, in any case: `cross`, `circle`, `square`, `triangle`, `l1`, `r1`, `l2`, `r2`, `l3`, `r3`, `up`, `down`,
  `left`, `right` (the D-pad).
- A game named on two lines takes the later one.

## What can't swap, and why

| Not allowed | Why |
|---|---|
| PS, Create, the touchpad | The console's menus: the host decides per player who may press them (`ps_button_all_players`, the profiles allowed in the console's menus), and a swap must not get around that. Create also arrives as a tap of its own (Select held in Moonlight). |
| Options | The game's pause menu. A swap onto Options could leave a player who presses ✕ stuck in the pause menu. |
| L2 or R2 with anything but each other | Games read the triggers as an analog value. `l2=r2` moves the value with the button; a trigger swapped with a face button would arrive as a button without a pull, or a pull without a button. |
| A button in two swaps on one line | That would no longer be a swap. |

A line with anything wrong (an unknown name, a title ID that isn't one, a button twice) is left out as a whole, so a typo
never applies half of what was meant. `sunshine.log` says which line and why, as a warning:

```
PS5 input: button_remap.txt line 3: "x" isn't a button that can swap (cross circle square triangle l1 r1 l2 r2 l3 r3 up down left right), line left out
```

## When it applies

- The host reads the file again within 2 s after it changes, in a running stream too, and never per button press. A file
  over 64 KiB disables swaps. The log shows up to eight warnings per read. Deleting the file swaps nothing from then on.
- About every half second while a controller of a stream is on the console, the host looks which game has the screen
  (the same look the web page and the "game in front" checks use). The home screen, the console's own apps, and the home
  screen over a game left running swap nothing; the control center over a game leaves the game's swaps on. When the
  console can't tell who has the screen for a moment, the last swaps stay.
- The log says each change: `PS5 input: button swaps cross=circle l1=r1 (PPSA01234)`, and `PS5 input: button swaps none
  (the system's screen)` when they end.
- The swaps apply to every controller of every stream, as the console gets them, including a controller another player
  drives while it was passed to them (Players tab). The keyboard pad (keyboard and mouse as a controller,
  [keyboard-profiles.md](keyboard-profiles.md)) goes the same way: the swaps come on top of its game's key profile, so Enter
  presses ○ in a game with `cross=circle`. The console's own controllers are not the host's and never swap.
- The host's own controller chords go by the buttons the client sent, before any swap: switching profile (L1+L2+R1+R2
  held), taking a profile over (Up+Triangle held) and the touchpad combination stay where they are in every game.
- The web page's controller tester shows the buttons after the swap, as the game gets them.
- A button held down while the swaps change (coming back from the home screen with ✕ held, say) goes to the console as
  its new button at the controller's next change.
- Up to half a second after the first controller of a stream comes onto the console, before the first look, its buttons
  may still use the standard layout.

## Code

The file's format and the swap itself are portable and tested on the build host: `src/input/button_remap.hpp`,
`tests/button_remap_test.cpp`. The host reads the file and picks the swaps in `poll_pad_output`
(`src/sunshine/input_ps5.cpp`) and applies them right before each state goes to the console (`apply_gamepad` in
`src/sunshine/input_pads_ps5.cpp`, `drive` in `src/sunshine/input_pass_ps5.cpp`).

## Trigger travel and resistance (0.9.2)

Open **Test controller** before applying any swaps. Reset the peaks, pull each trigger fully and note its peak.
If R2 consistently stops at 180, for example, try this line with your game's title ID.

```text
PPSA01234 r2_max=180
```

`l2_max` and `r2_max` accept 32 through 255. Values up to the digital threshold (8) stay unchanged. From there,
the host scales the pull up to 255 at the chosen maximum. Lower values shorten the usable travel. Remove the
option to restore normal travel. Calibration applies to the physical side before an optional `l2=r2` swap.
The controller test shows the resulting input, including swaps.

Adaptive resistance follows a trigger swap back to the corresponding finger. To test a game without resistance,
add `effects=off` to its line or use that option alone. This leaves vibration enabled at its configured level.
The layout applies to all players of the game, including a guest driving a passed controller.
