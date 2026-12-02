# Hardware test

Flash this **before** the final code to check every part of the lock one at a time. It uses the same pins and the same OLED, IR and servo code as `../final/main.c`, so if a part passes here it'll work in the lock.

**Button:** tap = next test. Hold 2 s = back to test 1.

At power-on both LEDs light, the buzzer beeps once and the screen says HW TEST.

| # | Test | What you should see | If it fails |
|---|---|---|---|
| 1 | OLED | Whole screen flips black/white every second | Blank screen: check SDA RB4 / SCL RB6, 5V/GND, address 0x3C. Some dead dots = bad screen |
| 2 | BUTTON | `RA4: UP` / `RA4: DOWN` follows the button, press count goes up. 3 taps moves on | Stuck on DOWN: button wired to the wrong legs (try the diagonal pair). Never changes: RA4 not reaching the button, or the Lab 3 RA4 jumper is still on |
| 3 | LEDS | Green, red, both, off, repeating, and the screen says which | One stays dark: LED backwards (long leg toward the PIC pin) or 330R missing |
| 4 | BUZZER | Half-second beeps taking turns: **A** = held on steady, **B** = 2.7 kHz tone. Whichever is louder tells you the buzzer type: A louder = active buzzer, B louder = passive buzzer (the final code should then play a tone) | Silent: check 2N3904 legs (flat side facing you: E B C), 1k on the base. Beeps all the time except on the beat: module is active-low, set `BUZZ_ON 0` |
| 5 | SERVO | Swings LOCK (2.4 ms) and UNLOCK (1.0 ms) every 2 s | Jitters or the PIC resets: servo needs its own 5V with GND shared, add the 470uF cap. Wrong angles: change `SERVO_LOCK` / `SERVO_UNLOCK` (16 us per step) and copy the numbers into final main.c |
| 6 | IR + REMOTE | Top line `RA2=1 idle (ok)`. Each key press shows the type, leader times, address, command and counts | See below |
| 7 | ALL | Any remote key toggles OPEN / LOCKED: servo, LEDs, beep and screen together | Resets when the servo moves = supply sags, same fix as test 5 |

## Reading the IR screen (test 6)

```
6/7 IR + REMOTE
RA2=1 idle (ok)
SAMSUNG 32bit OK      <- type (NEC/LG, SAMSUNG, NEC repeat, OTHER, JUNK)
Lead  4480/ 4470      <- leader mark / space in us
Addr 07 07            <- Samsung sends the address twice
Cmd  02 (~FD ok)      <- command and its inverted copy (they matched)
OK    12 Bad    0
Rep    0 Same    3    <- same code this many times in a row
```

- **Samsung TV code:** leader about 4500 / 4500. **NEC / LG:** about 9000 / 4500.
- Press each key a few times. The command should be the same every time and different for every key. `Same` goes up when you hold or repeat a key.
- `RA2=0 IR / stuck` when no button is pressed = the receiver output is low all the time. That's not a 38 kHz IR receiver (the old obstacle sensor did this), or it's wired wrong. A TSOP4838 / VS1838 sits high (1) and pulses low.
- Lots of `JUNK` = the receiver sees the remote but the frame is cut up: try closer, out of direct sunlight, and put a 100 nF cap across the receiver's VCC/GND.
- `OTHER` = the remote is on a code that isn't Samsung or NEC. Put the universal remote on a Samsung or LG TV code. The final code can still learn it, but Samsung/NEC are checked best.
- Nothing at all: check the receiver pins (OUT, GND, VCC differ between parts), OUT goes to RA2.

## Building

New XC8 project (XC8 **v3.10**), device PIC16F1829, Snap as the hardware tool, Set as Main Project, add `main.c` and `font8x8.h`. Make and Program Device. When you're done testing, open the final project and program that one back on.
