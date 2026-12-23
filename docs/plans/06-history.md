# Step 6: history

**Goal:** never lose a good moment. Everything played in the last 10 minutes can be
dragged into Live as a MIDI clip.
**Branch:** `feat/history`
**Needs:** step 5, and step 1's drag test.

## Recording

- Always on. There is no Rec button.
- The audio thread passes finished notes through a lock-free queue. The message thread
  keeps them in `src/plugin/History`.
- Per note: start and length in beats, pitch, velocity, node.
- Also kept: bar lines, tempo, and each roll's number.
- It has its own clock, in beats, that only runs while notes can play. Four passes of a
  loop are four passes, side by side. Time spent stopped takes no room.
- It keeps 10 minutes or 60,000 notes, whichever comes first.
- If the queue ever fills, notes are lost from the history, never from the output.

## The strip

120px along the foot, in place of RT-TOIL's deck:
- A piano roll in node colours, scaled to the pitches in view.
- Bar lines, and a tick with the number wherever a roll landed.
- Follows the newest notes, until you scroll back.

| Do | Result |
|---|---|
| Drag across | Selects, snapped to bars. Shift for free |
| Drag the selection | Drags it out as `.mid` |
| Drag the tile at the right | The selection, or the last 4 bars |
| Wheel | Zooms at the mouse |
| Double-click | Clears the selection and follows again |

It keeps recording during a selection, which stays on the notes it was drawn over.

## The file

- Type 0, 960 ticks a beat, channel 1.
- Starts at the start of the selection, so a selection on the bar lands on the bar.
- Notes exactly as played, quantizing included. A note is in if it starts inside the
  selection, and is cut at the end of it.
- No tempo in the file, so the clip follows the Live set.
- Named `RT-FD17 0427 4 bars.mid`, after the roll it starts in.
- Written to the temp folder and cleaned up at the next launch. This assumes that Live
  copies the notes into its set, which step 1's drag test should confirm by deleting the
  file afterwards.

## Saving

With the project, compressed, with a format number. Measure a full history: if it's over
1 MB or takes over 50 ms to save, bring the limit down and tell Rob.

## Tests

- Unit: the 10-minute limit, loops, bar snapping, cutting at the end, an empty selection.
- Read an exported file back and compare each note with what was played.
- Host check: play 8 bars, export, compare with the MIDI that came out. Save, reopen, same
  history. A screenshot with a full strip.

## Rob tries

Roll for five minutes, then go back and drag out three good moments. Each should sound the
way it did the first time.

## Done when

That works, and `README.md` covers routing, wires, Random and the history. That's v1.

## Results

Built 2026-12-23. An exported clip has the same notes as the MIDI that came out, to a tick.
A full history of 60,000 notes is 345 KB before compression and takes about 4 ms to pack.

Different from the plan:
- Tempo isn't kept, as nothing uses it: the file has none.
- Old files are cleaned up when a new one is written, once they're a day old.

Dragging into Live hasn't been tried yet, nor whether Live keeps the notes once the file is gone.
