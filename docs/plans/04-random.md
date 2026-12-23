# Step 4: Random

**Goal:** press R, get a good pattern, every time.
**Branch:** `feat/random`
**Needs:** step 3.

## Rolling

`src/dsp/Roll.h/.cpp`:

    Patch makeRoll (int number, const Patch& base, const Locks&, const RollSettings&);

1. Try up to 16 candidates, each seeded from the number and the try.
2. Play each silently for 8 bars of 4/4 at 120 BPM and count its notes, after Chance and
   before Quantize.
3. Keep the first inside the Density range, or else the closest.

Counting at a fixed tempo and before Quantize means a number depends only on the locks,
what they hold, the Sync switches and Density, never on the song or the NOTES controls.

**Recipes.** As in RT-TOIL, a roll starts from a hand-tuned recipe and varies it, so it
sounds designed. First set, to be tuned by ear:

| Recipe | Motion | Wires |
|---|---|---|
| Ribbon | Tight phase, slow | 2 to 3, near vertical |
| Swarm | High Variation | 4 to 6, short, any angle |
| Pendulum | Wide X, small Y | A fan from one side |
| Orbit | X and Y nearly equal | A cross or a star |
| Cage | Medium, triangle wave | 4 forming a box |
| Sparse | 1 to 4 nodes, slow | 1 to 2, long, low Chance |

Node pitches come in shapes too: rising, falling, V, clusters, wide leaps.

**Sections.**

| Section | Rolled by Random | Rolled by its own dice |
|---|---|---|
| MOTION | both LFOs except Sync, node count | the same |
| WIRES | number, places, settings | the same |
| PITCH | node pitches | node pitches, scale, root |
| NOTES | nothing | quantize, Strength, Length, Motion, velocity range |

A lock stops both Random and that section's dice. If everything Random rolls is locked,
Random does nothing.

## On the audio thread

The Random parameter rolls there, so `makeRoll` can't allocate and must be quick. Counting
can use coarser ticks than playing: start with 24 a beat.

**Measure it before building on it.** Worst case, 16 tries at 12 nodes and 8 wires, must
take under 0.5 ms. If it doesn't, a background thread keeps the rolls for the next 16
sixteenths ready, since their numbers are known from the song position. Don't cut the
tries for automation only: a number has to mean the same thing everywhere.

## Landing

Now, Beat or Bar, using the host's time signature. While a roll waits, a new one replaces
it. When it lands: nodes jump silently, sounding notes finish, notes waiting for the grid
are dropped.

## Around it

Copied from RT-TOIL's `Processor` and `Library`, with their behaviour:
- Back, forward, reset (undone by Back), favourites, `R`, arrows, `F`.
- An automated roll plays on top until playback starts again. Touching a control keeps it.
- Automated numbers come from the nearest sixteenth.

Density, landing and locks are saved with the project. Favourites are shared by every copy.

## Tests

- The same number and settings always give the same patch, on either thread.
- Over all 10,000 numbers at the default Density, at least 95% land inside it, and none is
  silent. Print the spread, as `toil_tests stats` does.
- The same at narrow settings, 1 to 4 and 32 to 64, with the pass rates printed.
- Locked sections come through untouched.
- Every rolled wire is inside the field and long enough.
- No allocations, and the time limit above.
- Host check: automated Random gives the same notes on two renders.

## Rob tries

50 rolls in a row, noting the numbers of the dull ones. The recipes get tuned from that.

## Done when

The tests pass, and Rob says rolling is worth doing.
