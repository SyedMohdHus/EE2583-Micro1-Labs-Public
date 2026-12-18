# 3D printed parts

Made for a campus makerspace that runs Bambu Lab P1S / X1 Carbon FDM printers (256 mm cube build area) plus a Raise3D Pro3 Plus, and the print request form takes **STL files only**. Each STL is already in its print orientation.

**v5 (Nov 13): everything under a hidden floor.** The box is 177 x 118 x 105 mm. The Viva board, the MPLAB Snap, the front-panel parts (OLED, LEDs, IR receiver) and the whole latch (tower, servo, bolt) sit under a drop-in floor panel. The lid has a long catch (67 mm) that comes down through a slot in the floor to reach the bolt. When you open the lid you see a clean floor with one small slot and about 50 mm of storage space. The tower and bolt are the same parts as before, so Plate 1 still works.

Board sizes were measured from a photo with a tape measure: Viva board 100 x 100 mm, corner holes 5 mm in, Snap 35 mm wide and sticking out about 57 mm including its USB socket. The board with its parts and the Snap are treated as one 15 mm tall block.

| File | What it is | Print notes |
|---|---|---|
| `IRLock_box.stl` | 177 x 118 x 105 mm box: ledges for the floor panel, a mount wall for the latch tower, 4 standoffs for the Viva board, a rest pad under the Snap, front wall with OLED window, 2 LED holes, IR hole, DC jack hole and ATmega USB slot, right wall with the Snap USB hole, hinge knuckles | open side up |
| `IRLock_deck.stl` | the floor panel: drops in on the ledges, a slot for the lid's catch, 2 finger holes to lift it out | flat |
| `IRLock_lid.stl` | lid with alignment lip, hinge knuckles and the long catch the bolt slides into | prints upside down (top on the bed), catch pointing up |
| `IRLock_tower.stl` | latch tower: servo shelf + bolt channel, screws to the mount wall inside the box | lying on its back plate |
| `IRLock_bolt.stl` | sliding bolt with the slot for the horn pin | flat |
| `ir_lock.scad` | source (OpenSCAD). Change the numbers at the top and re-export | |

**Settings:** PLA, 0.2 mm layers, 3 walls, 15% gyroid. Rough weights: box 207 g, lid 75 g, floor 55 g, tower 34 g, bolt 3 g. Steps are in [PRINTING.md](PRINTING.md).

## Interactive 3D walkthrough
[IRLock_3D_walkthrough.html](IRLock_3D_walkthrough.html): download it and open it in a browser (it loads three.js from a CDN, so it needs internet). Spin the case around, open the lid, and play through opening it, a wrong code, changing the code and setting up a remote. The OLED runs a JavaScript copy of the final firmware.

## Layout under the floor (looking down, hinge on the left)
![Top view](renders/top_view_labeled.png)

- **Viva board:** on 4 standoffs on the left, 12 mm back from the front wall. Use 4 M3 self-tapping screws. The DC jack lines up with a 12 mm hole in the front wall, and the blue ATmega USB module lines up with a 14 x 14 mm slot next to it, so both cables plug in from outside.
- **MPLAB Snap:** stays plugged into the board's ICSP header and lies flat toward the right wall. A pad with side guides holds up its far end, and the hole in the right wall lets you plug in its USB with the lid closed.
- **Front panel:** the OLED window, 2 LEDs and the IR hole are all 25 mm up, in the 12 mm gap in front of the board. Hot glue the OLED behind its window.
- **Latch:** the tower stands on the box floor at the front-right, 20 mm back from the front wall, and screws to a short mount wall there (2x M3x12 from the tower side, nuts in the gap). It sits back because the long catch swings forward toward the front wall as the lid opens, and it needs that room.
- **Catch:** hangs 67 mm down from the lid, passes through the 8 x 31 mm slot in the floor, and the bolt slides into the hole near its tip.

## How the latch works
An M2x8 screw goes through the servo horn hole about 14 mm from the center, with a nut on top, so it sticks up as a pin. The pin rides in the bolt's slot. When the servo swings 90 degrees (1 ms to 2 ms pulse), the bolt slides about 20 mm into or out of the catch on the lid.

The model was checked for collisions: nothing overlaps (board, Snap, OLED and floor included), the lid opens to 120 degrees once unlocked with the catch clearing the floor slot and the front wall (about 5 mm to spare), and it can't lift when locked.

**Hardware:** 2x M3x30 + nuts (hinge pins), 2x M3x12 + nuts (tower to its mount wall), 1x M2x8 + nut (horn pin), the servo's own screws, 4x M3 self-tapping screws for the Viva board.

**If something is off, edit `ir_lock.scad`:** `deck_z0` (floor height), `tower_dy` (tower setback), `slot_y0` (catch slot), `pcb_hole_inset`, `jack_from_end`, `usb_from_end`, `snap_yc_on_board`, `snap_out`, `stack_h`, and the servo numbers.

The parts haven't been printed yet, so expect to tweak a clearance or two.

![Front view](preview_front.png)

## What the finished prints look like
![All printed parts](renders/IRLock_final_prints.png)

The blue servo, green board, dark Snap and blue OLED in the renders are only for reference. They are not printed. Single views are in `renders/`.
