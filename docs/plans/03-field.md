# Step 3: field

**Goal:** a plugin Rob can play. Every control works; the look comes in step 5.
**Branch:** `feat/field`
**Needs:** step 2.

## Build

1. `src/plugin/Parameters`: the 10 host parameters, with ids that never change:
   `random`, `run`, `transpose`, `speed`, `quantize`, `strength`, `length`, `motion`,
   `vel_min`, `vel_max`. `random` does nothing until step 4. If Min is above Max, the
   engine swaps them.
2. `src/plugin/Processor`: replaces the test pattern with the engine.
   - Edits reach the audio thread as a whole patch, the way RT-TOIL's `Incoming` does.
   - Saving: XML with a format number from the start, parameters and patch.
   - Hits and node positions go to the window through a lock-free queue.
3. `src/plugin/Field`: the centre of the window.
   - Draws wires, nodes, the ribbon through the nodes and a fading trail behind each.
   - A plucked wire flashes in the node's colour.
   - Reads the engine's position, so what you see is what plays.
4. Wires by hand:

   | Do | Result |
   |---|---|
   | Double-click empty field | New wire there, selected |
   | Drag an end | Moves that end |
   | Drag the body | Moves the wire |
   | Click | Selects it |
   | Delete, or its × | Removes it |

   Ends stay inside the field, a wire can't be shorter than 0.05, and the loud end is
   drawn heavier than the soft one. At 8 wires, a double-click does nothing.
5. Plain panels, placed roughly as in step 5: MOTION, PITCH (12 sliders, mute, scale,
   root), WIRE (the selected one), NOTES, Run.
6. Copy RT-TOIL's `Style`, `Controls` and fonts now, minus the block, cable and mover code
   (`Dial` loses its `MoverChip` and drag-and-drop). The panels use them unstyled.
7. Delete step 1's test window and pattern.

## Checks

- Host check: the 10 parameters and no others; save and reopen gives the same notes;
  editing while playing leaves no hanging notes; a screenshot of the window.
- Unit tests for the wire editing maths: hit area, limits, moving by the body.

## Rob tries in Live

- Load it and route it. The starting patch should already make a tune.
- Draw a wire across the ribbon while it plays.
- Turn Freq during playback: smooth, no burst of notes.
- Play a clip into it to change key.
- Set the ranges left open in step 2, by ear.

## Done when

The checks pass, it's installed to `R:\MUSIC\PLUGINS\vst3` (Live closed or the plugin
unloaded first), and Rob has made something with it by hand.
