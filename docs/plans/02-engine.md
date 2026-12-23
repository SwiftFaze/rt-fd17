# Step 2: engine

**Goal:** a patch and a song position go in, exact notes come out. Plain C++, no JUCE, no
allocation while playing.
**Branch:** `feat/engine`
**Needs:** step 1 passed.

## Files

| File | Holds |
|---|---|
| `src/dsp/Rng.h` | Copied from RT-TOIL |
| `src/dsp/Patch.h` | `Patch`, `AxisLfo`, `Node`, `Wire`, limits, the starting patch |
| `src/dsp/Scale.h` | Scales, steps to semitones, snapping |
| `src/dsp/Motion.h` | Node positions, and carrying on after a Freq change |
| `src/dsp/Crossing.h` | Whether, when and where a move crosses a wire |
| `src/dsp/NoteQueue.h` | Waiting and sounding notes, fixed size |
| `src/dsp/Engine.h/.cpp` | Ties them together per block |
| `tests/EngineTests.cpp` | RT-TOIL's small test harness, allocation counter included |

`Patch` holds what a number means: motion, wires, node pitches, scale and root. The NOTES
controls, Transpose and Speed come in with each block as `Settings`.

## How it works

**Field.** Both axes run -1 to 1. Wires use the same coordinates.

**Ticks.** Nodes are looked at 192 times a beat, on ticks counted from the start of the
song, never from the start of a block. The same bar gives the same notes at any block size.

**Position,** for node `i` (from 0) on one axis:

    cycles = time * freq * speed * (1 + i * variation) + i * phase + offset[i]
    x      = amp * wave(cycles)

`time` is beats when synced and seconds when not. Y adds a quarter cycle. `offset` is 0 at
the start of playback. When Freq, Speed or Variation changes, each node's offset is set so
that it stays where it is. With nothing touched, the position depends only on the song
position and can't drift.

**Crossing.** Each node's move from one tick to the next is a short straight line, tested
against each wire. Ending exactly on a wire counts for one tick only. The crossing gives:
- the time, between the ticks;
- the place along the wire, 0 at the soft end and 1 at the loud end, for velocity;
- the side it came from, for Direction;
- the node's speed, for Motion.

Positions can be worked out ahead, so a tick is computed when the block reaches its start,
and its notes go out at the exact sample with no latency.

**From crossing to note,** in this order:
1. Skip muted nodes and the wrong direction.
2. Chance: a hash of the number, wire, node and tick. Never a running generator.
3. Quantize: `out = t + strength * (nextLine - t)`. One note per node per grid step.
4. Length: `length * wire * (reference speed / speed) ^ motion`. The speed ratio is held
   between 1/4 and 4, and a note is never under 5 ms.
5. Queue it. Waiting notes and note-offs are counted in samples, so they survive a loop.
6. When it sounds: pitch, then end any note already on that pitch.

**Pitch.** Node step in the scale, plus the wire's semitones, snapped to the scale (a tie
goes down), plus root, Transpose and the MIDI latch. Out of MIDI range folds by octaves.

**Transport.**
- Start, or a jump of more than 1/100 beat from where we expected: offsets back to 0, no
  crossing counted across the jump.
- Loop: the same, but waiting and sounding notes finish.
- Stop with Run off: drop waiting notes, end sounding ones.
- Stop with Run on: carry on from the last song position at Live's tempo.
- Incoming notes are read before our own at the same sample, and aren't passed through.

## Order of work, test first

1. `Scale`: every scale, negative steps, ties, folding.
2. `Motion`: sine and triangle, phase spread, no movement at the moment Freq changes, and
   the same place after a restart.
3. `Crossing`: hit, miss past the end, exact landing counted once, both directions,
   velocity place, a parallel move, two wires in one tick.
4. `NoteQueue`: order, same pitch, the louder of two, full queue.
5. `Engine`: quantize at 0, 50 and 100%, one per step, Chance at 0, 50 and 100%, Length and
   Motion, latch and its reset, stop, loop, jump, Run.

## Tests on the whole engine

- The same notes to the sample at block sizes 1, 64, 512 and 2048.
- Starting at bar 17 gives what playing through bar 17 gave, with nothing touched and
  after the first bar, so held notes don't matter.
- Every note-on has a note-off, over 1,000 random patches with random stops and loops.
- No allocations.
- 12 nodes and 8 wires at full speed: under 1% of one core at 48 kHz.

## Limits to set by ear in step 3

Freq range, Variation range, and the reference speed for Motion. Start with 1/4 to 16 bars
or 0.01 to 4 Hz, Variation up to 25%, and the average speed of the starting patch.

## Done when

All tests pass with `ctest`, and the results of step 1's timing test still hold.
