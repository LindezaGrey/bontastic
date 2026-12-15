# BT-02 print list

Print at 100% in millimetres.

| STL | Quantity | Part |
|---|---:|---|
| shell.stl | 1 | Housing with two M3 dock nut pockets |
| backplate.stl | 1 | Rear plate with regulator seat |
| base-pcb.stl | 1 | ATOM base with PCB guide and pocket cutouts |
| cap-socket.stl | 1 | ATOM cap with clearance for the nut pockets |
| side-stop.stl | 2 | Adjustable printer stops |
| usb-clamp.stl | 1 | USB-C socket clamp |

## Dock assembly


1. With the shell empty, fill the left and right side dock with a hex nut and secure with screw. Later there will be no space to put the nut in.
2. Mount the Regulator on the backplate
3. Solder the 4 wires to the printer (Power, Ground, DTR, RX)
4. Slide the cables through the Dock hole and solder them to the Pin headers
5. Put in the Hex Nuts for the dock and lightly tighten the dock
6. Wire the regulator
7. Place the Hex nuts for the Backplate
8. Lightly fasten the Backplate
9. Insert the printer at an angle. Guide the PCB behind the single front arm, toward the backplate.
10. Insert right and left stop and tighten
11. Tighten all screws
12. Place AtomS3 on top


## Hardware

| Location | Socket head screws | M3 hex nuts |
|---|---|---:|
| ATOM dock | 2 × M3 × 8 mm | 2 |
| Side stops | 2 × M3 × 8 mm | 2 |
| USB clamp | 2 × M3 × 12 mm | 2 |
| Backplate | 4 × M3 × 12 mm | 4 |

## Models and sources

The sheets use the [40C3 style guide](https://events.ccc.de/congress/2026/infos/styleguide/). See NOTICES.txt for credits and font licenses.

To regenerate the printable parts, run `uv run --with manifold3d --with trimesh python generat_stl.py`.
