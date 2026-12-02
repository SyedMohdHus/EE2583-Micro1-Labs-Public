# Servo range test

Tiny test program: a tap on the button (RA4) toggles LOCKED / UNLOCKED, nothing else runs (no IR, OLED or buzzer). It uses the same servo setup and pulse widths as `../final/main.c`, so it shows exactly where the latch goes.

| State | Servo pulse | LED |
|---|---|---|
| LOCKED (at power-up) | `SERVO_LOCK` 150 = 2.4 ms | red (RC1) |
| UNLOCKED | `SERVO_UNLOCK` 62 = 1.0 ms | green (RC0) |

To try other positions change the two numbers at the top (16 us per step, keep it between about 31 = 0.5 ms and 156 = 2.5 ms so the servo doesn't hit its end stop), then copy the ones that work into the final `main.c`.

Build: new XC8 v3.10 project, PIC16F1829, Snap, add `main.c`. It uses 147 words of flash.
