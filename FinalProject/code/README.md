# Code

**`final/` is the finished lock code, use this one.** See [final/README.md](final/README.md).

`test/` is the part-by-part hardware test and `servo_test/` just toggles the latch with the button to check the servo range.

`benchmark/` is the mid-project benchmark build (XC8, PIC16F1829, 4 MHz). `i2c.h` and `SSD1306.h` are the course headers from the Micro 1 Practicum, unchanged.

The final code was tested and works on the board. The benchmark build below is the older Nov 14 version.

## Building in MPLAB
New XC8 project (XC8 **v3.10**), device PIC16F1829, Snap as the hardware tool, Set as Main Project. Add `main.c`, `i2c.h` and `SSD1306.h` from inside the IDE (copying lab8.X / practicum.X works too).

## Benchmark demo script
1. Power on. The OLED shows "IR LOCK" and the latch shows LOCKED with the red LED on.
2. Press remote buttons. Each press beeps and shows `Code:` (32-bit), `Btn:` (command byte) and `Gap:` (ms since the last press). Holding a button counts once.
3. Press the push button. The servo swings to UNLOCKED with the green LED and a double beep. Press it again to lock.

**Tuning:** if the latch moves the wrong way or not far enough, change `SERVO_LOCK` / `SERVO_UNLOCK` (62 = 1 ms, 125 = 2 ms). If a remote shows nothing, it's probably not NEC/Samsung (Sony and Philips use other protocols). Try another remote, or tell me which one it is and I'll add that protocol.

## Next after the benchmark
- Learn mode: save the remote's button codes
- Password = button sequence + gaps, checked with a tolerance (about ±25% or ±200 ms)
- Fail beep, 3 fails then 10 s lockout, growing to a 60 s cap, with a countdown on the OLED
- Change password after 2 correct entries in a row
- Save the password in the PIC's 256-byte EEPROM so it survives power off
