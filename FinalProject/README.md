# Final Project: IR Remote Rhythm Lock

A lock box opened with a TV remote. The password is a sequence of button presses **plus the rhythm** between them. The right code swings a servo latch open; a wrong code beeps and you can try again. At power-up it walks you through pairing the remote and then setting your own rhythm code. An OLED with a 4-bar metronome (2 s per bar) guides you while you type.

**Final version: tested and working on the real board.**

## Folders
| Folder | What's in it |
|---|---|
| [code/](code) | PIC16F1829 firmware (XC8). `final/` is the finished lock, `test/` is a part-by-part hardware test, `servo_test/` just toggles the latch to check the servo range, `benchmark/` is the mid-project build, `atmega_ir_test/` is an IR test bench |
| [hardware/](hardware) | Wiring on the Viva 5.4 board, pin map, breadboard layout, perfboard connection drawings, parts list |
| [3d/](3d) | Printable box, lid, floor panel, latch tower, bolt and servo arm (STL + OpenSCAD source) |

## Hardware at a glance
- **MCU:** PIC16F1829 on the Viva 5.4 board, 4 MHz internal, programmed with the MPLAB Snap (LVP)
- **IR receiver:** 38 kHz receiver (TSOP4838 type) on RA2 (INT). Any NEC / Samsung-code remote, paired at power-up
- **OLED:** 0.96" SSD1306 I2C on RB4 (SDA) / RB6 (SCL)
- **Servo:** SG90 / MG90S on RC5 (CCP1 PWM). Locked 2.4 ms, unlocked 1.0 ms
- **Buzzer:** through a 2N3904 on RC4, 2.7 kHz tone for events, 1 kHz tick for the metronome
- **LEDs:** green RC0 (unlocked), red RC1 (locked). They always match the latch
- **Button:** RA4. Tap = lock, hold 5 s = pair a new remote, hold 10 s = change the code (old code first)
- **Power:** 5 V 2 A adapter

## How to use it
1. **Power on.** Pair the remote: press 1, 2 ... 9, 0 and a LOCK key, about a second apart.
2. **Set the code.** Tap your keys with the rhythm you want (3 to 8 keys, 1 to 4 bars between them), tap the button, then enter it once more to confirm.
3. **Locked.** Enter the code on the remote to open it. The metronome restarts on every key, so for a gap of N bars, press the next key when bar N fills.

More detail in [code/final/README.md](code/final/README.md).
