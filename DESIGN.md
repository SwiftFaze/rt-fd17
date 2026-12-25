---
name: RT-FD17
description: A MIDI generator drawn as a targeting display, a sibling of RT-TOIL. A red strip that is the Random button, a wireframe box where coloured nodes pass through walls, and outlined shelves; green-black by default, or pale.
colors:
  ground: "#111412"
  raised: "#191d1a"
  sunk: "#0c0e0d"
  line: "#262b27"
  line-strong: "#4c544e"
  mid: "#8a928b"
  text: "#eceee9"
  dim: "#a0a7a0"
  red: "#ff3b2f"
  on: "#0c0e0d"
  obi-ink: "#0c0e0d"
  node-1: "#edbba0"
  node-2: "#74a6c3"
  node-3: "#d5c895"
  node-4: "#ab93bf"
  node-5: "#acd4ad"
  node-6: "#c18da0"
  node-7: "#92d5dc"
  node-8: "#ba9770"
  node-9: "#bac5f4"
  node-10: "#99a575"
  node-11: "#e1b8dd"
  node-12: "#c58e8d"
  paper-ground: "#e7e9e3"
  paper-raised: "#f1f2ee"
  paper-sunk: "#dee1da"
  paper-line: "#c8ccc4"
  paper-line-strong: "#8c938b"
  paper-mid: "#646b64"
  paper-text: "#111412"
  paper-dim: "#4a514b"
  paper-red: "#e0301f"
  paper-on: "#e7e9e3"
  paper-node-1: "#86563b"
  paper-node-2: "#134e6a"
  paper-node-3: "#71632d"
  paper-node-4: "#543c66"
  paper-node-5: "#476f48"
  paper-node-6: "#67354a"
  paper-node-7: "#206f78"
  paper-node-8: "#614013"
  paper-node-9: "#57608e"
  paper-node-10: "#434d1a"
  paper-node-11: "#7c5378"
  paper-node-12: "#6a3637"
typography:
  obi:
    fontFamily: "Archivo Expanded ExtraBold"
    fontSize: "58pt"
    fontWeight: 800
    lineHeight: 1
  catalogue:
    fontFamily: "Archivo Expanded ExtraBold"
    fontSize: "30pt"
    fontWeight: 800
    lineHeight: 1
  wordmark:
    fontFamily: "Archivo Expanded ExtraBold"
    fontSize: "17pt"
    fontWeight: 800
    lineHeight: 1
  body:
    fontFamily: "Archivo Medium"
    fontSize: "15pt"
    fontWeight: 500
    lineHeight: 1.3
  label:
    fontFamily: "Martian Mono Medium"
    fontSize: "12pt"
    fontWeight: 500
    lineHeight: 1
    letterSpacing: "0.033em"
  value:
    fontFamily: "Martian Mono Medium"
    fontSize: "11pt"
    fontWeight: 500
    lineHeight: 1
rounded:
  none: "0px"
spacing:
  hairline: "1px"
  gap: "8px"
  pad: "16px"
---

# Design System: RT-FD17

## Overview

**Creative North Star: "Lock on".**

RT-FD17 is RT-TOIL's sibling: the same red strip down the left edge that is the Random button, with stripes at its foot that switch the theme, the same two typefaces, the same square corners. Where RT-TOIL is a printed cover, RT-FD17 is a targeting display: thin lines on green-black, a wireframe box seen at an angle, and a reticle that closes on whatever you click.

The code is a copy of RT-TOIL's, not shared: a fix to a control has to be made in both.

## Colours

The neutrals lean green. The red is RT-TOIL's `#ff3b2f`.

**The Node Colour Rule.** Each of the 12 nodes has one muted colour. It appears only on that node, its trail, its hits, its line in PITCH, the title of its box, and its notes in the history. Never on a button or a background. Colour is never the only sign: every node has a number and a line of its own in PITCH, and pointing at one marks the other.

**The Red Rule.** Red is what's happening or what's set: a rail that sounds, a lock-on, the mark on a control, the Random strip, and Run while it's on.

**The White Picks Rule.** What's picked, or switched on, is in the text colour.

## Layout

A fixed 1280 x 908 canvas, scaled by the host window with its shape locked. The strip is 92 wide, then 16 of air, 1156 of content and 16 of air.

| Band | Top | Height | Holds |
|---|---|---|---|
| Head | 0 | 56 | Wordmark, number, back, forward, favourite, favourites, reset, settings; Hide UI, Free and Run at the right |
| Field | 56 | 518 | The field, 932 wide, 8 of air, then PITCH, 216 wide |
| MOTION | 582 | 90 | X and Y, a line each; Speed, Spin, Nodes, Bunch, Solo, Loose |
| CHORDS | 680 | 100 | Where they come from, the chords, and how each part plays them |
| History | 788 | 120 | The history strip and Drag MIDI |

A shelf is a hairline outline with brackets on its corners and its name upright at its left. No fills. MOTION, PITCH and CHORDS have a dice and a lock of their own; those for rails and notes are in their boxes. The scale and the root have a lock each.

**The Box Rule.** What belongs to one thing is shown when that thing is picked, in a box docked at the field's right, 248 x 304. It never floats and never covers the walls, which move over to make room.

**Hide UI** (or `H`) gives the whole window to the field, which drifts slowly. Its buttons go when the mouse rests. Escape brings the rest back.

## The field

- **The box:** the nodes move across its front, up is velocity, and pitch runs from the back to the front. Drag the empty part to turn it, or choose Front to see it flat.
- **Rails:** walls through the box, from front to back. Each has a tag with what it adds and a bar for how long its notes ring. Dashes are chance: the more gaps, the less often it plays. A small arrow marks one that plays from one side only. One that sounds fills with red.
- **Nodes:** outlined squares, 6 px, filled while they sound, each with a trail and faint marks on the walls behind it, below it and beside it.
- **Hits:** a puff of dots in the node's colour where it went through. The last three are shown close up at the right.
- **Lock-on:** a click on a node closes four red corners on it, with crosshairs and a readout, and follows it.
- **Handles:** a picked rail has two, to widen it, and is moved by its middle.
- **Opacity** fades the grid and the rails and leaves the nodes.

The field is drawn at most 75 times a second. With 12 nodes and 8 rails a frame takes about 5 ms, and `fd17_hostcheck` fails over 8. Where Windows asks for less motion, the lock-on and the turns are instant.

## Components of its own

- **Dial:** a ring of ticks, a thin arc and a red mark, with the value in the middle. The name is under it.
- **Cell:** an outlined box with its value written in it and a red line along its foot. For values that sit in rows.
- **Range bar:** a line with two red handles.
- **Pitch list:** a line for each node: the number mutes it, the note locks on to it, and dragging along the line sets it, from the root in the middle.
- **Chords:** a box each, with its name, its notes as lines, and a red line along its foot while it plays.
- **Direction picker:** three cells drawn at the angle the rail lies at.

## The history

Notes in node colours, fainter when quieter, hairlines at the bars, and a stronger line with the number where a roll landed. The selection is a pale wash with an outline. The tile at the right says what it will drag, and brightens when pointed at.
