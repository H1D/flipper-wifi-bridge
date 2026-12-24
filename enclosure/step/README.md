# Print the enclosure with matching layer lines

Place both parts on the **45° bevel between the roof and the back**. The lines then run lengthwise across the joint beside the OLED window. Use the same fixed layer height for both parts.

[Download the Bambu Studio project for P2S](../print/Flipper-WiFi-Bridge-Aligned-P2S.3mf?raw=true) · [Download the printer-neutral 3MF](../print/Flipper-WiFi-Bridge-Aligned.3mf?raw=true)

![The teal tray and gold sleeve assembled with parallel layers across the seam](../view/aligned-layers.png)

Both files contain the sleeve and spring-tab tray as separate objects. Keep the saved orientation and slice for your printer. The P2S project includes support settings and painted supports. The printer-neutral file contains geometry only. The [original P2S project](../print/Flipper-WiFi-Bridge-P2S.3mf) and the separate STLs use a different layout.

## Starting from STEP

Import [sleeve.step](sleeve.step) and **one** tray at 100% in millimetres. Choose [tray.step](tray.step) for the spring tab or [tray-plain.step](tray-plain.step) for a friction fit. Move the two parts apart on the plate.

Use **Lay on Face** on the orange faces below. Alternatively, rotate both parts **−135° around X** from their original STEP positions and drop each onto the bed. The plain tray uses the same small face at the closed end.

![Bed contact faces in orange. Select the long bevel along the sleeve and the small triangular patch beside the tray tab.](../view/aligned-faces.png)

## Check the slice

Both models should measure **23.15 mm high** before slicing. Only about **9 mm²** of the tray touches the bed. Use an **8 mm outer brim** and keep supports enabled inside the parts.

Step through the layer preview. Check under the OLED window, the spring tab and the lower tray rail. Also check the **two inner ledges of the sleeve** and the **tray edges around the PCB and six header holes**. Automatic supports alone missed six stretches here, including a 47 mm run along the sleeve. The P2S project includes painted supports for these areas. If you import STEP or the printer-neutral 3MF, paint any missing supports before printing.

![Plate views with the sleeve channel and six tray holes facing forward. Red supports reach the long inner ledge of the sleeve, the window, the spring tab and the tray rail.](../view/aligned-plate.png)

The colours identify the parts and supports. The lines are spaced farther apart for clarity. Print everything in one filament.

The P2S project uses a 0.4 mm High Flow nozzle, Textured PEI, Bambu PLA Matte, 0.16 mm layers, four walls, 25% infill and Snug supports at 30° with 0.18 mm top interface spacing. Bambu Studio estimates **1 h 02 min and 12.86 g** for PLA Matte. A P2S test print used white PLA Silk+ with the same orientation and support placement. The fit after support removal still needs checking.

Clear the rails, window and pin holes, then dry-fit the empty case. For the locking pin, cut a **23.6 mm** length of **Ø1.75 mm** filament. See the [assembly guide](../README.md#assembly) for insertion and release.

## Reference models

[enclosure.step](enclosure.step) shows the sleeve, tray and pin together. [module.step](module.step) adds the electronics. [assembly.step](assembly.step) shows the module on the Flipper Zero.
