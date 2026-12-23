# Step 5: look

**Goal:** put it next to RT-TOIL and see one family.
**Branch:** `feat/look`
**Needs:** step 4.

## First

Write this repo's `DESIGN.md` from RT-TOIL's: keep the colours, type, buttons, shelves and
named rules, drop the blocks, cables and modulation, add the field, nodes and wires. Then
get Rob's OK on a drawn mock-up before writing any of it in C++. RT-TOIL's cable design
showed that changes are much cheaper there.

## Layout

Fixed 1280 x 800, scaled by the host with its shape locked. The obi is 92 wide, then a
16px pad, 1156 of content and another 16px pad.

| Band | Top | Height | Holds |
|---|---|---|---|
| Head | 0 | 56 | Wordmark, `FD 0427`, back, forward, favourite, list, reset, Transpose, Speed, Run |
| Field | 56 | 490 | The field, 748 wide, then 8, then a 400 column |
| Shelf | 554 | 118 | MOTION (764), 8, RANDOM (384) |
| History | 680 | 120 | Empty until step 6 |

The right column, top to bottom, 8 apart: PITCH 230, WIRE 122, NOTES 122.

- **MOTION** is one shelf with an X half and a Y half (Wave, Sync, Freq, Phase, Variation,
  Amp), then the node count.
- **RANDOM** has Density and Now / Beat / Bar.
- Each section's dice and lock sit on its own shelf. WIRES' are on the WIRE shelf.

Two changes from the sketch Rob approved, both to confirm on the mock-up:
- NOTES moves from the bottom row to the right column. Four shelves don't fit in 1156.
- No gear. Density and landing are on the page and the theme is on the chevrons, which
  leaves the settings page with nothing to hold.

## Colour

- **Nodes:** 12 of RT-TOIL's block colours, chosen to be told apart in both themes. The
  Sound Colour Rule becomes the Node Colour Rule: a node's colour appears only on that
  node, its trail, its slider, the wire it just hit and its notes in the history.
- **Wires:** bone. Selected: cyan, which here only means focus.
- **Red** still means now: the obi, and Run while it's on.
- Check the 12 against each other and the ground, colour blindness included. Colour is
  never the only sign: hovering a slider lights its node, and the other way round.

## Motion

RT-TOIL allows movement in two places. The field is a third: nodes, trails and flashes.
- The roll: letters land R to M, digits roll, and the new wires draw themselves in from
  their soft ends. 650 ms, or from the moment the roll lands if it waits for a beat or bar.
- 60 frames a second for the field only. It repaints itself, not the window.

## Copy from RT-TOIL

`Obi`, `Chevrons`, `SwitchedOff`, the grain, `drawRail`, the outline and icon buttons,
`Segments`, `Dial`, the menus and tooltips. The No Sentences Rule applies.

## Checks

- Host check screenshots, dark and light: start, a busy patch (12 nodes, 8 wires), a wire
  selected, mid-roll, switched off, and at 2/3 and 2x size.
- Nothing cut off or overlapping in any of them.
- Window open on the busy patch: note how much CPU it takes, and keep it no higher than
  RT-TOIL's window.
- Every control has a tooltip of about six words at most.

## Done when

Rob has it open beside RT-TOIL in Live and is happy with both themes.
