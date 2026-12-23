# Flipper Zero Wi-Fi bridge enclosure

[Illustrated BOM and wiring](../README.md#bill-of-materials) · [Printable BOM and wiring diagram (PDF)](Flipper-WiFi-Bridge-BOM.pdf) · [P2S project](print/Flipper-WiFi-Bridge-P2S.3mf)

![Front view of the enclosure following both shoulders](view/front.png)

## Parts and orientation

![Upper sleeve in gold, tray in teal and filament pin in red](view/parts.png)

The enclosure has **three parts**. Print the upper sleeve and lower tray. Cut a straight **23.6 mm** length of **Ø1.75 mm** filament for the locking pin. The colours distinguish the parts in the illustrations.

The sleeve has a built-in stepped rib that holds the 1×6 header down. Two long rails and the ledge at the right end take the load when you lift the module off the Flipper. The pin keeps the tray from sliding out sideways.

[Exploded view with electronics](view/exploded.png) · [Header and wire detail](view/detail.png)

Open [rails.html](rails.html) locally to see the wire cross-section, assembly sequence and print orientation. [enclosure.step](step/enclosure.step) contains just the three mechanical parts. The [STEP assembly](step/assembly.step) includes the Flipper. [module.step](step/module.step) shows just the module with its electronics.

## Rear tab

![The grooved end of the spring finger over the upper screw recess](view/finger.png)

The default tray has a **1.02 mm thick spring tab**. Viewed from the [back](view/back.png), the tip fits into the upper-right screw recess on the OLED end. The [tapered boss on the underside](view/inside.png) catches the rim when the module lifts. The [straight arm follows the rear bevel](view/profile.png). Its inner face sits 0.26 mm off the reference plane, measured perpendicular to the bevel. The round pad has two shallow grip lines and a small chamfer underneath for a fingernail. Leave the screw in place. The outermost part of the arm stays 0.50 mm inside the back plane of the bare device.

The tab is experimental. For a friction fit on the GPIO pins alone, substitute the [plain tray STL](print/tray-plain.stl) or [plain tray STEP](step/tray-plain.step). Both trays fit the same sleeve and pin. Print one tray only.

## End faces and screen

The [smooth roof](view/top.png) has a single opening for the display. See the [matte white enclosure](view/white.png) and [grip detail](view/whitegrip.png).

At the [OLED end](view/left.png) and the [header end](view/right.png), a single centre plane joins the front and back bevels. Each centre plane runs between the original break lines at a 55° slope in front view.

The [OLED opening](view/oled.png) measures **10.45 mm across the text and 8.40 mm from top to bottom** at its narrowest point. Check all four edges with the firmware command `oled test` before final assembly. The render assumes a centred active area.

## Sliding surfaces

The end joint has a **45° internal scarf** across the top and sides. The visible gap is nominally 0.14 mm. The inner edge of the tray extends 0.39 mm past the outside edge of the sleeve. The overlap blocks the direct view into the cavity. A fine shadow line can remain. Use a sleeve and tray with matching scarf joints.

The [tray nose](view/nose.png) tapers by 0.55 mm per side over 1.10 mm. The [sleeve entrance](view/mouth.png) flares by 0.45 mm per side at the lower guides over 0.80 mm. The lower rail edges have 0.20 mm bevels. The straight tracks still have 0.22 mm lateral clearance per side. The PCB pocket transitions gradually into the narrower guide.

Both ends of the [header rib](view/rib.png) rise by 0.45 mm over 0.70 mm, and the channel it passes through opens out at both ends. The close-fitting end of the pin bore is on the screen side. The nominal diameters are 2.04 mm at the back, 2.15 mm through the tray and 1.78 mm at the front. Lead-ins guide the pin from the back. The front bore leaves just 0.03 mm of diametral clearance on paper. Print tolerances and the actual filament diameter determine the fit.

In the entry test the tray begins up to 0.80 mm to either side and moves back to centre over the first 2 mm. The tray clears the sleeve along this path. This test assumes hand-guided alignment and does not model friction.

## Wire clearance

The wire bed has **2.16 mm** of clearance above a 0.64 mm floor. The case rises 8.50 mm above the Flipper. The enclosure with the tab measures 74.28 × 24.10 × 16.98 mm including the skirts and tab. The plain version measures 73.29 × 24.10 × 14.28 mm.

The model assumes a 25 × 20.5 mm ESP32-C3 OLED 0.42″ board and four 26 AWG wires with **2.00 mm outside diameter**. At a section through the straight runs each centered wire has 0.08 mm clearance above and below. This is a nominal CAD fit. Insulation diameter varies, and the underside component and PCB supports use some of the space elsewhere. Check that the PCB rests on its supports without pressure on the wires.

![Single-layer wire routing with the PCB hidden](view/wires.png)

## Print and clean up

For matching layer lines across the joint, use the [illustrated STEP guide and aligned 3MF files](step/). Both parts rest on their rear bevels. The original projects and STL files below use a different layout.

If you have the matching sleeve with a 45° scarf joint, you can reuse it. The [tray-only project](print/Flipper-Tray-P2S.3mf) and [sliced tray](print/Flipper-Tray-P2S.gcode.3mf) use the same print settings as the full set. Allow 34 min and 5.75 g of filament for the tray alone.

- [Editable Bambu Studio project](print/Flipper-WiFi-Bridge-P2S.3mf) and [sliced plate](print/Flipper-WiFi-Bridge-P2S.gcode.3mf) for a Bambu Lab P2S, 0.4 mm High Flow nozzle, Textured PEI and white Bambu PLA Matte. Match the AMS slot before printing.
- Use the saved orientation. The sleeve sits on its angled end and the tray rests on its long side. The STL files are also in print orientation.
- 0.16 mm layers, Arachne, four walls, 25% infill, 8 mm brim, automatic normal supports with Snug style and a 22° threshold. Estimated total 1 h 06 min and 11.98 g. The [plate view](view/plate.png) highlights supports in teal. The project blocks supports inside the transverse pin bores and at the root of the spring tab. Everything prints in one filament.
- Remove the brim and clear the rails, six pin openings, USB-C pocket, header rib and pin bores. Trim the ends of the filament pin square and remove any burrs. Keep the smaller front bore intact. Support the tab at its base and remove support material from beneath the grooved pad and arm before testing the flex.

## Assembly

![Board seated in the tray with the display up and header on the right](view/loaded.png)

1. Dry-fit the empty case off the device. Looking at the screen side, slide the tray in from the left with the six holes leading. Fit and remove the pin as shown below. It should stay in place with light friction. If it binds, check the alignment and remove debris before trying again. If it slips out, try a slightly thicker section of filament.
2. Trial-fit the bare PCB. Lift the antenna end roughly 1.5 mm, slide USB-C into the left pocket and lower the board onto its supports. The OLED faces the window.
3. Solder with the parts out of the plastic. Use the wiring view above. Route black from GND to pin 11 around the rear of the board. Run red from 3V3 to 9, blue from GPIO20 to 13 and green from GPIO21 to 14 along the front. Keep all four in a single layer. Leave the insulation on the signal wires up to the final short connections to the posts.
4. Only trim the solder side of the header. The model uses flush ends on pins 10 and 12 and 1.8 mm tails on 9, 11, 13 and 14. Keep the rear edge of the header plastic clear of solder near 12–14 for the retaining rib. Seat the wired PCB, then insert the header into its six holes. Confirm that the wire bends clear the rib.
5. [Slide the loaded tray in](view/slide.png) with the module off the Flipper. Stop if anything catches. Once fully seated, the three pin bores line up.
6. **Insert the filament pin from the back towards the screen.** Centre it so [each end sits 0.25 mm below the surface](view/rear.png). Check that the tray stays closed and the header is seated before plugging in.

![Filament entering the rear bore with the tray fully seated](view/insert.png)

To fit the module, line up all six mating pins. Gently pull the grooved pad of the tab away from the back by about 1.3 mm. Seat the module straight down, then release the tab over the recess. Stop if it binds. Try the empty case first to check the tab on your device.

**Before lifting the module**, use the small chamfer under the round end to ease the tab away from the back by about 1.3 mm until the boss clears the rim. Lift straight up without twisting the pins. Leave the filament pin in place during removal.

To open the unplugged case, use a blunt tool about 1.5 mm in diameter to push the pin out from the screen side towards the back. Remove the pin completely, then slide the tray left.

## Checks and rebuilding

All three STL options are single watertight solids. The geometry checks cover the closed assembly, 60 mm of continuous slide with a 0.04 mm margin on each axis, and 83 bare-board insertion poses. A separate check sweeps the pin through the aligned bores and verifies that the installed pin blocks withdrawal. Removal of the sleeve, plain tray and header was checked at lifts of 0.4, 1.5, 3, 5 and 6 mm. Each end was sampled at 97 sections. The outer edge sits 0.33–0.74 mm vertically above the rounded shoulder. The inner mating surface uses a 0.27 mm offset.

The tab test checks interference at 0.50 mm lift with the tab relaxed. With 1.30 mm of outward tip movement, the tab clears the screw recess over an 8 mm lift with 0.04 mm added clearance. This uses a simplified cantilever deflection curve. It does not predict retention force or fatigue life.

Tab durability, pin retention, support removal, wire bends, solder fillets and the fit on a real device still need a test print.

Use a Python 3.12 virtual environment and run the following from this directory. The generator replaces the STEP and STL files. Re-slice separately after making changes.

```sh
python -m pip install -r requirements.txt
python src/rails.py
python src/verify.py
python src/check_edges.py
python src/check_board.py
python src/check_finger.py
```

The input [Flipper STEP](src/flipper.stp) is the Flipper Devices model. The [board STEP](src/board.step) is an approximation.
