# FP154-D4 prototype build

## PCB fabrication

Upload **FP154_D4_Gerbers.zip** for the front panel. The ZIP contains two copper, two mask, two paste, two legend and one profile plot plus plated and non-plated Excellon files. Gerber/ contains the original plots and the KiCad job file. Source/ contains the original position list and drill report. The main PCB has its own fabrication archive at the project root under manufacturing/.

| Property | Specification |
| --- | --- |
| Substrate | Two-layer FR-4, 1.60 mm nominal |
| Finished outline | 48.000 × 52.5785 mm along the Edge.Cuts centerline. The job summary includes the 0.05 mm plotting stroke. |
| Mounting | Four Ø2.25 mm NPTH, pitch 43 × 28 mm. Route the left flex relief to the supplied contour. |
| Via pattern | 36 × Ø0.30 mm plated holes, Ø0.60 mm lands. Tent both faces. |
| Minimum width and clearance | 0.20 mm tracks and 0.20 mm copper clearance. Minimum copper-to-edge clearance 0.50 mm. |
| Markings | Minimum 1.00 mm text height and 0.15 mm stroke. Keep the display seat free of process marks and labels. |
| Bond face | Keep solder mask continuous under the glass. The F.Adhes shape is a film outline. Exclude it from paste and automated glue dispensing. |

The stack uses 35 µm copper on each face. Select the surface finish on the fabrication order. Ask CAM to confirm the routed relief radii and board thickness. The supplied profile controls fit. Do not enlarge the recess or relocate the holes during automatic panelization.

## Assembly routes

Use either FP154_D4_BOM.csv and FP154_D4_CPL.csv or the identical JLC_Assembly/BOM.csv and JLC_Assembly/CPL.csv pair. Each pair includes 31 placements, five front and 26 rear. J703 is included once as C506794. Confirm exact sourcing and disable automatic substitution. D705–D708 are Everlight C2986030. L701 is Sunlord C38117.

J703 uses 24 signal lands at 0.50 mm pitch. Copper is 1.30 × 0.30 mm with paste at 1.25 × 0.25 mm. The stencil reduction is 0.025 mm on each edge. Anchor lands and paste measure 2.20 × 1.80 mm. Check the supplier land drawing and paste preview before authorizing assembly.

The J703 pick point is at X 8.8125, Y 35.958539, in the coordinates below. The CPL reports the custom footprint rotation of 0°. Match the connector by its footprint overlay in the bottom-side preview. In physical rear view with the button below, the solder tails point left, the flex enters from the right and its contacts face out. Confirm both anchor positions. The JLC library zero angle and origin can differ from KiCad.

Coordinate units are mm. KiCad uses the lower-left board envelope, +X right, +Y up, viewed from the front. Both sides share that datum. Angles are normalized to 0–359 degrees. Use the component preview to check backside orientation, J801 pin 1, Q701, U701, the LED cathodes and the three rectifier bands. The catalog orientation can differ from the footprint. J703 contact 1 is the upper contact in a physical rear view with the button below the display.

## Panel completion

See Separate_sourcing.csv for the bare display, adhesive, mounts and cable. Fit J703 during SMD assembly. Check the 24-contact flex in the installed socket before bonding the panel. Use Harness_A.csv for wiring and allow termination length, strain relief and service slack. Record first-article results in Checks/First_article.csv.
