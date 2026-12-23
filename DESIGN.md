---
name: RT-FD17
description: A MIDI generator drawn as a 90s OVA cassette cover, a sibling of RT-TOIL. A red obi that is the Random button, a field where coloured nodes pluck wires, and raised shelves for everything that shapes them; dark on ink, light on bone paper.
colors:
  ink: "#0c0c12"
  ink-raised: "#14141c"
  ink-sunk: "#08080c"
  ink-line: "#2a2a36"
  ink-line-strong: "#454556"
  bone: "#f0ece4"
  bone-dim: "#a3a2b3"
  bone-faint: "#85849a"
  obi-red: "#ff3b2f"
  scan-cyan: "#2fd2c4"
  paper: "#ebe8e0"
  paper-raised: "#f5f3ee"
  paper-sunk: "#dedad0"
  paper-line: "#cdc8bc"
  paper-line-strong: "#a39d90"
  ink-text: "#0c0c12"
  ink-dim: "#4c4b5a"
  ink-faint: "#5e5c6a"
  paper-red: "#ef3326"
  deep-cyan: "#0a6f67"
  obi-ink: "#0c0c12"
  node-1: "#c7592d"
  node-2: "#1e97f9"
  node-3: "#f4d237"
  node-4: "#d4a4fd"
  node-5: "#7ddc5a"
  node-6: "#d73d80"
  node-7: "#91d7e7"
  node-8: "#c19873"
  node-9: "#5567ff"
  node-10: "#eff6ac"
  node-11: "#d341d1"
  node-12: "#f8e2ed"
  paper-node-1: "#cd4823"
  paper-node-2: "#2671b1"
  paper-node-3: "#5e3708"
  paper-node-4: "#7d42c9"
  paper-node-5: "#20471f"
  paper-node-6: "#b62d67"
  paper-node-7: "#1b8295"
  paper-node-8: "#8f714d"
  paper-node-9: "#283585"
  paper-node-10: "#5c6402"
  paper-node-11: "#79217b"
  paper-node-12: "#734063"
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
  clock:
    fontFamily: "Archivo Expanded ExtraBold"
    fontSize: "22pt"
    fontWeight: 800
    lineHeight: 1
  wordmark:
    fontFamily: "Archivo Expanded ExtraBold"
    fontSize: "18pt"
    fontWeight: 800
    lineHeight: 1
  body:
    fontFamily: "Archivo Medium"
    fontSize: "15pt"
    fontWeight: 500
    lineHeight: 1.3
  label:
    fontFamily: "Martian Mono Medium"
    fontSize: "11pt"
    fontWeight: 500
    lineHeight: 1
    letterSpacing: "0.06em"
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

**Creative North Star: "The Obi Rack", with a field in the middle.**

RT-FD17 is RT-TOIL's sibling and is drawn the same way: a 90s OVA cassette cover, with a red obi down the left edge that is the Random button. Where RT-TOIL has a rack of blocks, RT-FD17 has the field: up to 12 nodes drift across it and pluck up to 8 wires. Everything else on the page shapes what happens there.

What RT-TOIL's `DESIGN.md` says about buttons, segments, dials, menus, tooltips, shelves, type and grain holds here too. This file has what's different. The code is a copy, not shared: a fix to a control has to be made in both.

## Colours

The neutrals, Obi Red and Scan Cyan are RT-TOIL's.

**The Node Colour Rule.** Each of the 12 nodes has one colour. It appears only on that node, its trail, its pitch bar, the wire it has just plucked, and its notes in the history. Never on a button, a label or a background.

**The Cyan Picks Rule.** Cyan is the picked wire, and what is selected in the history. Nothing else.

**The Red Means Now Rule.** Red is the obi, and Run while it's on.

The 12 colours are chosen to stay apart in both themes and with red-green colour blindness (the closest pair is 15 apart in CIELAB), and to stand at least 3:1 off the field. Colour is still never the only sign: pointing at a pitch bar rings its node, and pointing at a node marks its bar.

## Layout

A fixed 1280 x 800 canvas, scaled by the host window with its shape locked. The obi is 92 wide, then a 16px pad, 1156 of content and a 16px pad.

| Band | Top | Height | Holds |
|---|---|---|---|
| Head | 0 | 56 | Wordmark, number, back, forward, favourite, favourites, reset; Density and landing; Transpose, Speed, Free and Run at the right |
| Field | 56 | 490 | The field, 748 wide, 8 of air, then the 400px column |
| Shelf | 554 | 118 | MOTION, all 1156 |
| History | 680 | 120 | The history strip |

The column holds three shelves, 8px apart: PITCH (230), WIRES (122), NOTES (122). A shelf is raised, with its name upright in a 28px column and a strong line along its top. MOTION, WIRES, PITCH and NOTES each have a 20px dice and lock in their top right corner: Random's sections. The scale and the root have a lock each, right after them.

There is no settings page: everything is on this one.

## The field

- **Ground:** sunk, with hairlines at the quarters.
- **Nodes:** 10px squares in their colours, swelling to 17px as they pluck. A muted node is an outline. The one pointed at gets a ring in the text colour.
- **Trails:** 2px, fading over 40 frames in four steps. A node that jumps leaves no line.
- **Ribbon:** a 1px line in Line Strong through the nodes in order.
- **Wires:** bone, tapering from 1px at the soft end to 5px at the loud one. Chance fades them. What a wire adds is written past its loud end. A one-way wire has a small arrow on the side it's hit from. A plucked wire swells and takes the node's colour for 300 ms.
- **By hand:** double-click adds an upright wire, dragging moves it or an end, Delete removes it. The picked wire is cyan with 8px squares on its ends. A roll picks nothing.

## Components of its own

- **Pitch bars:** one for each node, up or down from the root, with lines at the octaves. The square under each mutes it. Dragging sideways draws across them. Pointing at one shows its note. Nodes not in use are faint.
- **Direction picker:** three cells with arrows at the angle the picked wire lies at.
- **Scale and root:** outline buttons that open menus. A key played in shows as `C3 > D3`.

## The history

The foot runs from the obi to the window's edge, raised, with a strong line along its top. The strip is sunk: notes in node colours, fainter when quieter, hairlines at the bars, and a stronger line with the number in 11px mono where a roll landed. The selection is a cyan wash with a cyan outline. The tile at the right says what it will drag and inverts when pointed at, like a button.

## Motion

Four things move: the chevrons, a roll, the field, and the history as notes come in.

A roll runs for 700 ms from when it lands: the obi's reel and the number's digits as in RT-TOIL, while the wires draw themselves in from their thin ends.

## Do and don't

- **Do** keep every sentence out of the window. Tooltips are a name or a short phrase.
- **Do** say **nodes**, **wires** and **pluck** everywhere the user can see.
- **Don't** round a corner, add a shadow or use a gradient.
- **Don't** use a node colour for anything that isn't that node.
- **Don't** make anything outside the field and the history repaint every frame.
