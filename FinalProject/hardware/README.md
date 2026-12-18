# Wiring (Viva 5.4 board + Snap)

The lock is built on the Viva 5.4 lab board, with the MPLAB Snap left plugged into the ICSP header on the bottom edge. The pins match the benchmark code in [`../code/benchmark/main.c`](../code/benchmark/main.c), so no code changes are needed.

- **Pin map:** [IRLock_wiring.svg](IRLock_wiring.svg)
- **Full wiring diagram (schematic, one sheet):** [schematic/IRLock_wiring_diagram.pdf](schematic/IRLock_wiring_diagram.pdf) (PNG and LaTeX/CircuiTikZ source in the same folder)

The Snap plugs straight into the programming header with no wires.

## Pin map
![Pin map](IRLock_wiring.svg)

## Before you start
1. Unplug all power.
2. Pull out the old lab wires: the Lab 3 jumpers (PIC RA4 to ATmega D4, RB5 to ATmega D3) and the Lab 4A pot board. The RA4 one would fight the lock's button.
3. Set the 5V / 3V3 jumper to **5V**.
4. Leave the Snap in the ICSP header (its ▲ lines up with the ▼ on the board).

A small breadboard is the +5 V / GND strip and holds the resistors and transistor. Run **VDD** (1st socket, left header) to its **+** line and **VSS** (1st socket, right header) to its **−** line. A 170-hole mini breadboard is the same width as the Snap (35 mm) and there's about 29 mm of room above the Snap under the hidden floor, so it can be taped on top of the Snap.

## 30-row breadboard layout
If you're using a 30-row breadboard (the half-size kind with + / − rails on both long sides), here's where every part and wire goes, hole by hole:

![30-row breadboard layout](IRLock_breadboard_30row.png)

Build order:
1. Link the rails: red wire top + to bottom +, black wire top − to bottom − (row 30 end).
2. Put in the parts: OLED pins c2-c5, IR receiver c8-c10 (OUT, GND, VCC), green LED c12/c13, red LED c15/c16 (long leg in 13 and 16), button across the gap at rows 19-21, 2N3904 c24-c26 (flat side down), buzzer b26 (−) / b29 (+), servo plug h27-h29 (brown, red, orange), 470 µF cap on the bottom rails at row 18 (stripe on −).
3. Resistors across the middle gap: 330 Ω e13-f13, 330 Ω e16-f16, 1 kΩ e25-f25.
4. Short jumpers to the rails: a2, a9, a12, a15, a24 to top −; a3, a10, a29 to top +; j21, j27 to bottom −; j28 to bottom +.
5. Male-to-male jumpers to the Viva: top + to VDD, top − to VSS, e4 to RB6, e5 to RB4, e8 to RA2, c19 to RA4, h13 to RC0, h16 to RC1, h25 to RC4, j29 to RC5.

This breadboard is about 8.2 × 5.5 cm, so it won't sit on top of the Snap like the mini one. Tape it next to the Viva board under the hidden floor.

## Perfboard build (soldered version)
The breadboard parts are moving onto soldered perfboards, with the Viva board still the controller. Files are in [`perfboard/`](perfboard/):

- [connections/1_hub_header_plugs.png](perfboard/connections/1_hub_header_plugs.png): what plugs into each pin of the hub's header.
- [connections/2_hub_leads_to_viva.png](perfboard/connections/2_hub_leads_to_viva.png): where each hub lead goes on the Viva headers.
- [connections/3_board2_finished.png](perfboard/connections/3_board2_finished.png): the finished input board (red LED, IR receiver, button).

The hardware test program for checking each part is in [`../code/test/`](../code/test/).

## Where each wire goes
Sockets are counted from the top of each PIC header. Both sockets in a row are the same pin.

| Part | Part pin | Goes to |
|---|---|---|
| OLED (SSD1306) | SDA | RB4 (8th socket, right header) |
| | SCL | RB6 (10th socket, right header) |
| | GND / VCC | − line / + line |
| IR receiver (VS1838B) | OUT | RA2 (4th socket, right header) |
| | GND / VCC | − line / + line |
| Servo (SG90) | orange | RC5 (5th socket, left header) |
| | brown / red | − line / + line, with a 470 µF cap across the lines (stripe to −) |
| Green LED | long leg | 330 Ω to RC0 (5th socket, right header) |
| Red LED | long leg | 330 Ω to RC1 (6th socket, right header) |
| Both LEDs | short leg | − line |
| Push button | one corner | RA4 (3rd socket, left header), no resistor (code turns on the internal pull-up) |
| | opposite corner | − line |
| 2N3904 (flat side facing you: E B C) | B (middle) | 1 kΩ to RC4 (6th socket, left header) |
| | E (left) | − line |
| | C (right) | buzzer − |
| Active buzzer | + (long leg) | + line |

Not used: RA5, RA3, RC3, RC6, RC7, RB7 (left), RA0, RA1, RC2, RB5 (right). RA0, RA1 and RA3 are the Snap's programming pins.

## Parts
| Part | Qty |
|---|---|
| SSD1306 0.96" I2C OLED (4-pin) | 1 |
| VS1838B or TSOP38238 IR receiver | 1 |
| SG90 / MG90S servo | 1 |
| Active 5 V buzzer | 1 |
| 2N3904 NPN transistor | 1 |
| Push button | 1 |
| Green + red 5 mm LED | 1 each |
| 330 Ω resistor | 2 |
| 1 kΩ resistor | 1 |
| 470 µF electrolytic cap (10 V+) | 1 |
| Mini breadboard (170-hole) | 1 |
| Male-to-female jumper wires | about 20 |

## Test
Power the board the way you do in lab, then build and program from MPLAB. The OLED shows text, the button moves the servo and swaps the LEDs, and any remote button makes a beep and shows a code.

- Blank OLED: swap SDA and SCL, then check GND/VCC against the labels on the OLED.
- Board resets when the servo moves: the 470 µF cap is missing or backwards.
- No beep: check the transistor's flat side and the buzzer's + leg.
- The board's own RGB LED may glow green or flash blue. It shares pins (RA5, RA2), so that's normal.
