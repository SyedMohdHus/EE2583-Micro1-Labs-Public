# Final code: rhythm lock with OLED metronome

`main.c` + `font8x8.h` (the 8x8 font copied out of the course SSD1306.h; the full header with its big 8x16 font doesn't fit in flash next to this code). Same wiring as the benchmark, so nothing on the board changes. See [../../hardware/README.md](../../hardware/README.md).

## Power-up order
1. **Remote setup.** Screen says REMOTE and asks for 1, 2 ... 9, 0, then a LOCK key (e.g. POWER). Press each key **once**, about a second apart (the remote is ignored for 1 s after each key). Only the first IR frame of a press counts, so holding a key, extra frames, or tapping it twice by habit can't mess it up. If a remote is already saved, a **button tap on the first screen keeps it**. Tap the button on any later key to skip that key.
2. **Code setup.** Screen says NEW CODE. Tap your code on the remote with the rhythm you want: 3 to 8 keys, each gap 1 to 4 bars (bars are 2 s). Tap the button when done (or wait ~9 s). Then enter it once more to confirm (CONFIRM screen). If it doesn't match, it asks for the new code again. A **button tap before the first key keeps the saved code** (default after a reset: 1, 2 bars, 2, 1 bar, 3, 3 bars, 4).
3. **LOCKED.** Right code = UNLOCKED. Wrong code = long beep, "Wrong, try again", stays locked. **No lockout, no cooldown**, try again right away.

The latch stays shut (red LED) through both setup steps at power-up.

## How it works
- **Metronome:** 4 bars on the bottom of the OLED fill up 1, 1-2, 1-2-3, 1-2-3-4, then start over. **One bar = 2 seconds.** **Every key you press restarts it with all bars empty**, so for a gap of N bars you press the next key when bar N fills (setting a code and entering it work the same way). While you are typing a code the buzzer ticks every bar.
- **Two different sounds:** key presses and events (open, lock, wrong, saved) beep with a **2.7 kHz** tone, which is the piezo's resonance and the loudest it gets. The **metronome tick is a lower 1 kHz double blip** ("tk-tk"), so it's different in pitch and in rhythm.
- **Forgiving timing:** each gap can be up to **0.7 s** early or late and still count. Only the time *between* keys matters.
- **Screen while you type:** row 3 shows the keys, row 4 shows how many bars each gap was. `~` means it was off by more than 0.7 s.
- **Half a code** (you stop partway) times out after about 9 s.
- **LEDs always match the latch:** one function moves the servo and sets the LEDs together. Locked = red on, green off. Unlocked = green on, red off.

## Remote decoding
- **Universal remotes:** a Samsung TV code (4.5 ms leader) or an LG / NEC TV code (9 ms leader) works best. Those frames are read as a full 32-bit code with fixed timing limits, and a frame whose command byte doesn't match its inverted copy is thrown away. A held key counts as one press.
- `Used by X` means that code already belongs to key X. The bottom row shows `Got XXXXXXXX` for each key.

## Button (RA4)
| When | Action |
|---|---|
| Unlocked, tap | Lock |
| Locked or unlocked, hold 5 s (beep), let go | **Pair a new remote**, code stays the same. Latch doesn't move. Any NEC / Samsung code remote can then open it with your code |
| Locked or unlocked, hold 10 s (beeps at 5 s and 10 s), let go | **Change the code**: screen says OLD CODE, enter the current code, then tap the new one and confirm it. Wrong old code = try again, button tap = cancel. Latch doesn't move |
| Remote setup, first screen | Keep the saved remote |
| Remote setup, later | Skip this key |
| Code setup, before any key | Keep the saved code |
| Code setup, after 3+ keys | Done |
| Power on holding it 3 s | Factory reset |
| Locked, tap | Nothing ("Use the remote") |

The LOCK key you set up on the remote also locks it. Entering the right code again while it's open (2 right in a row) starts code setup too.

## Settings (top of main.c)
| Setting | Default | What it does |
|---|---|---|
| `BEAT_MS` | 2000 | One metronome bar (ms) |
| `TOL_MS` | 700 | How far off a gap can be |
| `END_WAIT_MS` | 1000 | Wait after the last key before it checks |
| `SHOW_DIGITS` | 1 | 0 shows `*` instead of the keys |
| `SERVO_LOCK` / `SERVO_UNLOCK` | 150 / 62 | Latch positions in 16 us steps (150 = 2.4 ms, 62 = 1 ms). Raised from 125 (2.0 ms) so the latch pushes out further. Keep it at 156 (2.5 ms) or below so the servo does not hit its end stop |
| `BUZZ_TONE` | 1 | 1 = 2.7 kHz tone (loudest on a piezo / passive buzzer). 0 = plain on/off, for an active buzzer module that beeps by itself (then the metronome only differs by its double-blip pattern) |
| `METRO_TICK` | 1 | 0 = silent metronome |
| `I2C_SLOW` | 0 | 1 = old 1 ms per byte I2C wait from the course header, if the screen acts up |

## Building
New XC8 project (XC8 **v3.10**), device PIC16F1829, Snap as the hardware tool, Set as Main Project, add `main.c` and `font8x8.h`. Don't add the course `i2c.h` or `SSD1306.h`: `main.c` has its own faster I2C and OLED routines (same OLED settings as the course header).

## Testing
`test/` runs the real `main.c` on a PC with fake registers, fake IR frames (NEC and Samsung), a fake button and a fake OLED:

```
gcc -funsigned-char -DSIM -I. -Itest -o sim test/sim_test.c && ./sim
```

It checks 48 things: hold 5 s pairs a new remote while locked or open (old remote stops working, code kept), hold 10 s asks for the old code (wrong one rejected, tap cancels) before a new code is set, the metronome restarting on every key, setup stays on "Press 2" even when the code takes real time (the Nov 29 stale-clock bug), one press per key in remote setup (held keys and odd extra frames ignored), remote setup then code setup at power-up with the latch shut, LEDs matching the servo in every state, keys beep high while the metronome ticks low, exact and sloppy rhythm open it, 0.8 s off doesn't, 6 wrong codes in a row and still no lockout, the right code works straight after, held keys count once, half codes time out, LOCK key, keeping the saved remote and code with a tap, a Samsung-code universal remote, a confirm that doesn't match, changing the code while open, and factory reset at power-on. All pass.

**Tested on the real board: remote pairing, code setup, unlock / lock, LEDs and buzzer all work. This is the final version.**

Builds with XC8 v3.10 (-O2) in an MPLAB X project with the Snap as the hardware tool, about 7780 of 8192 words.
