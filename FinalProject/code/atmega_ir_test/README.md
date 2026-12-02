# IR test bench: ATmega decodes, PIC shows it on the OLED

The ATmega reads the IR remote and prints each press on the Serial Monitor.
It also sends the same info to the PIC over one wire, and the PIC shows it on
the OLED: the key (big), protocol, address, command, raw code and press count.

- `atmega_ir_test.ino`: ATmega sketch (Arduino IDE, board "Arduino Uno")
- `pic_oled_display/`: PIC program (`main.c` + `font8x8.h`, XC8 v3.10)
- `pic_oled_display_single_file.c`: same PIC program with the font pasted in. Use this one if MPLAB says it can't find `FONT8`.

See "Test results Nov 25" at the bottom for how the first try went.

## Wiring

Pull the IR receiver OUT off PIC RA2 first (or use a second receiver).

| From | To | Note |
|---|---|---|
| IR receiver OUT | ATmega **D2** | |
| IR receiver VCC | **5V** | |
| IR receiver GND | **GND** | |
| ATmega **D3** | PIC **RB5** (right PIC header, 9th socket from the top) | same jumper as Lab 3 |
| OLED SDA | PIC **RB4** (right header, 8th socket) | |
| OLED SCL | PIC **RB6** (right header, 10th socket) | |
| OLED VCC | **5V** | |
| OLED GND | **GND** | |

The ATmega and PIC are on the same board, so GND is already shared. If you
ever run the ATmega off a separate board, add a GND wire between them.

Right PIC header, top to bottom: VSS, RA0, RA1, RA2, RC0, RC1, RC2, **RB4**, **RB5**, **RB6**.

## ATmega side

1. Arduino IDE > Tools > Manage Libraries > search **IRremote** > install the 4.x version.
2. Board Arduino Uno, port = the CP2102's COM port. Upload `atmega_ir_test.ino`.
3. Serial Monitor at **115200** baud. Each press shows:

```
#1  Key: 5  Protocol: Samsung  Addr: 0x707  Cmd: 0x9  Raw: 0xF6090707  Bits: 32
```

The key names are filled in for a Samsung TV code (address 0x707) and an LG
TV code (NEC, address 0x04). Other remotes show `?` but the codes still show up.

## PIC side

1. New XC8 project (v3.10) for PIC16F1829, Snap as the hardware tool,
   Set as Main Project. Add `main.c` and `font8x8.h`.
2. Make and Program Device.
3. The OLED shows "IR TEST / Waiting for ATmega on RB5...". When the ATmega
   starts it sends a "ready" line, then each press updates the screen:

```
     5        (big)

Samsung
Addr 0x707
Cmd  0x9
Raw F6090707
Press #1
```

Holding a button shows `(held)` on the bottom line.

## If the OLED stays blank or never updates

- Blank OLED: check SDA/SCL aren't swapped and that the OLED has 5V.
- OLED shows "Waiting" but never updates while the Serial Monitor shows
  presses: check the D3 to RB5 wire. "bad line" on the bottom means bytes came
  in garbled (loose wire, or the PIC isn't at 4 MHz).

## Upload not working (stk500_getsync / not in sync)

- **Reset line:** the CP2102's **DTR** pin should go to the ATmega RESET pin
  through a **0.1 uF cap**. TX -> RX and RX -> TX (crossed), GND to GND.
- **Manual reset:** press and let go of the ATmega reset right when the IDE
  switches from "Compiling" to "Uploading". Try a few times, timing is tight.
- **Old Bootloader:** board Arduino Nano, Processor "ATmega328P (Old Bootloader)".
- **"Access is denied":** close Serial Monitor / other programs on that port,
  unplug and replug the dongle, pick the port again.
- **Still nothing:** the chip may have no bootloader. Ask the TA.

## Test results Nov 25

- **ATmega:** uploads and runs fine.
- **OLED:** showed "bad line". Most likely the PIC caught the ATmega's startup
  line halfway through, so it got a chopped line. Should clear on the next good press.
- **IR module:** turned out to be an IR obstacle sensor, not a 38 kHz remote
  receiver. Raw marks were 12.75 ms long with ~64 ms gaps and nothing decoded.
  A real receiver is on order (TSOP4838, or a DORHEA 38 kHz receiver module).
- **Power:** the Viva ATmega header VDD seemed unpowered with only the Snap
  powering the board. Use the DC jack (or the CP2102 USB) when testing the ATmega.
- **Fallback:** an Arduino Nano on the breadboard running the same sketch.
  IR OUT to Nano D2, Nano D3 to PIC RB5, and a GND wire between the Nano and the Viva.
