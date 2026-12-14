# Flipper Zero Wi-Fi bridge enclosure

[Illustrated BOM and wiring](../README.md#bill-of-materials) · [Printable BOM and wiring diagram (PDF)](Flipper-WiFi-Bridge-BOM.pdf) · [P2S project](print/Flipper-WiFi-Bridge-P2S.3mf)

![Front view of the two-piece enclosure following both shoulders](view/front.png)

## Parts and orientation

![Sleeve, electronics and tray separated vertically](view/exploded.png)

The exploded view separates the parts to show their positions. To assemble, slide the tray **from the left**, header first. The tray is shown in teal to distinguish it from the gold sleeve. The board and OLED readout are illustrative.

![Inside of the sleeve and sliding tray](view/parts.png)

Print **one sleeve and one tray** together. The sleeve has a stepped rib that holds the 1×6 header down. The tray carries the rear release tab. Two long rails and the ledge at the right end take the load when you lift the module off the Flipper. The tab keeps the tray from sliding out sideways. There is no separate clamp or pin.

Open [rails.html](rails.html) locally to see the wire cross-section, assembly sequence and print orientation. The [STEP assembly](step/assembly.step) includes the Flipper. [module.step](step/module.step) shows just the module with its electronics.

## Sliding surfaces

The [tray nose](view/nose.png) tapers by 0.55 mm per side over 1.10 mm. The [sleeve entrance](view/mouth.png) flares by 0.45 mm per side at the lower guides over 0.80 mm. The lower rail edges have 0.20 mm bevels. The straight tracks still have 0.22 mm lateral clearance per side. The PCB pocket transitions gradually into the narrower guide.

Both ends of the [header rib](view/rib.png) rise by 0.45 mm over 0.70 mm, and the channel it passes through opens out at both ends. The rear spring has small corner bevels and a square locking face. Push the tab inward before sliding the tray back out. The accent colours in these close-ups highlight the chamfers.

In the entry test the tray begins up to 0.80 mm to either side and moves back to centre over the first 2 mm. The tray clears the sleeve along this path. This test assumes hand-guided alignment and does not model friction.

## Wire clearance

The wire bed has **2.16 mm** of clearance above a 0.64 mm floor. The case rises 8.50 mm above the Flipper. Its overall dimensions are 73.48 × 24.10 × 14.28 mm including the skirts. The ends follow the eight shoulder planes of the bare Flipper, with a 55° slope in front view.

The model assumes a 25 × 20.5 mm ESP32-C3 OLED 0.42″ board and four 26 AWG wires with **2.00 mm outside diameter**. At a section through the straight runs each centered wire has 0.08 mm clearance above and below. This is a nominal CAD fit. Insulation diameter varies, and the underside component and PCB supports use some of the space elsewhere. Check that the PCB rests on its supports without pressure on the wires.

![Single-layer wire routing with the PCB hidden](view/wires.png)

## Print and clean up

- [Editable Bambu Studio project](print/Flipper-WiFi-Bridge-P2S.3mf) and [sliced plate](print/Flipper-WiFi-Bridge-P2S.gcode.3mf) for a Bambu Lab P2S, 0.4 mm High Flow nozzle, Textured PEI and gold Bambu PLA Sparkle. Match the AMS slot before printing.
- Use the saved orientation. The sleeve sits on its angled end and the tray rests on its long side. The two STL files are also in print orientation.
- 0.16 mm layers, Arachne, four walls, 25% infill, 8 mm brim, automatic normal supports with Snug style and a 22° threshold. Estimated total 1 h 07 min and 10.83 g. The [plate view](view/plate.png) highlights supports in teal. Everything prints in one filament.
- Remove the brim and clear the rails, six pin openings, USB-C pocket and header rib. **Remove the support strip from the long slot just inside the rear spring** before bending it. The slot is open through the tray. Support the root and lift out the strip with fine tweezers. Check that the tab can deflect inward and return freely.

## Assembly

![Board seated in the tray with the display up and header on the right](view/loaded.png)

1. Try the empty tray first. Looking at the Flipper screen, slide it in from the left with the six holes leading. The rear tab should settle into the rectangular opening as the right end seats. Check that the tray stays captured. Release it before fitting the electronics.
2. Trial-fit the bare PCB. Lift the antenna end roughly 1.5 mm, slide USB-C into the left pocket and lower the board onto its supports. The OLED faces the window.
3. Solder with the parts out of the plastic. Use the wiring view above. Route black from GND to pin 11 around the rear of the board, clear of the spring. Run red from 3V3 to 9, blue from GPIO20 to 13 and green from GPIO21 to 14 along the front. Keep all four in a single layer. Leave the insulation on the signal wires up to the final short connections to the posts.
4. Only trim the solder side of the header. The model uses flush ends on pins 10 and 12 and 1.8 mm tails on 9, 11, 13 and 14. Keep the rear edge of the header plastic clear of solder near 12–14 for the retaining rib. Seat the wired PCB, then insert the header into its six holes. Confirm that the wire bends clear the rib and the tab.
5. [Slide the loaded tray in](view/slide.png) with the module off the Flipper. Stop if anything catches. Check that the tab has engaged and the header is seated before plugging in.
6. For disassembly, remove the module from the Flipper. Press the tab inward about 0.75 mm through the [rear opening](view/rear.png) with a blunt tip and slide the tray toward the OLED end. See the [exposed spring](view/latch.png).

![Tray sliding into the sleeve](view/slide.png)

## Checks and rebuilding

Both printed STLs are single watertight solids. The geometry checks cover the closed assembly, 60 mm of continuous slide with a 0.04 mm margin on each axis and an envelope for the depressed tab, and 83 bare-board insertion poses. The relaxed tab blocks withdrawal. Removal from the Flipper was checked at lifts of 0.4, 1.5, 3, 5 and 6 mm. Each end was sampled at 97 sections. The outer edge sits 0.56–0.74 mm vertically above the rounded shoulder. The inner mating surface uses a 0.27 mm offset.

These are geometry checks. Actual spring force, durability, support removal, insulation bends, solder fillets and fit on the physical device still need a test print.

Use a Python 3.12 virtual environment and run the following from this directory. The generator replaces the STEP and STL files. Re-slice separately after making changes.

```sh
python -m pip install -r requirements.txt
python src/rails.py
python src/verify.py
python src/check_edges.py
python src/check_board.py
```

The input [Flipper STEP](src/flipper.stp) is the Flipper Devices model. The [board STEP](src/board.step) is an approximation.
