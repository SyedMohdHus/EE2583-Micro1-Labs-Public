# Printing on a Bambu P1S (makerspace)

## Get the files on the printer PC
Sign in to GitHub, open this repo, then **Code > Download ZIP**. Unzip it, and the STLs are in `FinalProject/3d/`.

## Settings for every plate
Printer **P1S**, plate **Textured PEI**, nozzle **0.4**, filament **Generic PLA**, layer height **0.20**, wall loops **3**, infill **15% gyroid**. Don't rotate or scale anything: each file loads in its print orientation.

Supports: the parts were designed to print without supports, and auto tree supports can fill the screw holes and the bolt channel. If staff want them on, use Tree (auto) and clean out the holes after.

## Plate 1: tower + bolt (about 1 h 10 min, 33 g)
Import **`Plate1_tower_bolt.stl`** (about 106 x 49 x 49 mm). Unchanged since v1, so if it's already printed, skip it.

After it's done, drop the servo into the tower and slide the bolt through the channel. If it all fits, print the box and lid.

## Plate 2: box (207 g, about 5 h at 0.20 mm)
Import **`IRLock_box.stl`** (177 x 127 x 108 mm, open side up). This one is close to the 5 h limit. If Bambu Studio says over 5 h, switch the layer height to **0.28 mm** (it prints about a third faster) or set wall loops to 2.

## Plate 3: lid (75 g, about 2-2.5 h)
Import **`IRLock_lid_v6.stl`** (177 x 133 x 70 mm, top face on the plate, the long catch pointing up). Don't use the old `IRLock_lid.stl`: it was exported mirrored, so its catch ends up over the board instead of on the bolt. Turn on a 5 mm **brim** for this one so the tall catch doesn't wobble.

## Plate 4: floor panel (55 g, about 1-1.5 h)
Import **`IRLock_deck.stl`** (171 x 113 x 3 mm, flat).

Times are estimates, so check what Bambu Studio shows after slicing.

Export each plate as **.gcode.3mf**, then submit/pay with the QR code and print.

## If something doesn't fit
Edit the numbers at the top of `ir_lock.scad` (floor height, board holes, Snap position, servo size, clearances), re-export the STL, and reprint just that part.
