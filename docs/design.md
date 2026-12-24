# RT-FD17: design

A MIDI generator for Ableton Live 12, in the same world as RT-TOIL. Up to 12 nodes drift
around a field and pluck wires stretched across it. Every pluck is a note. One big Random
button rolls the motion, the wires and the pitches.

Inspired by Antonio Blanca's NOD-E for Reaktor. The two-LFO motion comes from there; the
wires are ours.

Decided with Rob on 2026-12-23, and changed that day and the next after Rob had tried it. Rows marked † were filled in while planning and are open
to change.

## Decisions

| Part | Decision |
|---|---|
| Output | MIDI only, channel 1. No built-in sound. Another track picks it up with `MIDI From` |
| Motion | One X LFO and one Y LFO shared by all nodes. Each has Wave (sine, triangle, random), Freq (Hz or synced, synced by default), Phase, Variation, Amp, Surge (FM), Swell (AM). Spin turns the whole field |
| Nodes | 1 to 12, 8 by default. Each has a pitch and a mute |
| Time | Locked to the song. Run keeps it going while Live is stopped. Free lets the motion carry on through loops, jumps and starts |
| Speed | x1/16 to x1, over both axes |
| Freq changes | Nodes carry on from where they are, and line up with the song again when playback starts or loops |
| Wires | Up to 8 segments with a soft end and a loud end. Where a wire is hit sets the velocity |
| Parts | Each wire plays Melody (the node's note), Chord or Bass |
| Bunches | 1 to 6 nodes travel together and strike a wire as a loose chord. Solo nodes stay apart, for the melody. What Random uses by default |
| Chords | Built on the pitch of the node that hits the chord wire, or from a progression of 1 to 8 steps. Each lasts 1/2 to 4 bars. Chord and bass wires play on the strikes and hold |
| Wire settings | Part, Pitch (-24 to +24 semitones, snapped to the scale), Chance, Length (x1/4 to x4), Direction (both ways or one way) |
| Pitch | A slider per node in scale steps, ±2 octaves around the root. About 12 scales, minor pentatonic by default |
| MIDI in | Transposes, latched and exact. Never rolls |
| Notes | Quantize 1/4 to 1/32 and triplets, or off, with Strength. Default 1/16 at 100%. Length with Motion (0 by default). Velocity Min and Max |
| Random | Rolls everything that isn't locked: motion, wires, pitches, chords, NOTES, scale and root. No templates |
| Random settings | A page behind the gear, with every control and whether Random changes it. Saved with the project; a new copy starts with the last ones set |
| Sections | MOTION, WIRES, PITCH, NOTES and CHORDS, each with a dice and a lock. Scale and root have their own locks, on by default, which PITCH's dice respects too |
| Density | A range in melody notes per bar, 4 to 32 by default. Every roll lands inside it |
| Landing | Now, Beat or Bar. Now by default |
| History | The last 10 minutes, saved with the project. Select and drag out as `.mid` |
| Host parameters | Random, Run, Transpose, Speed, Quantize, Strength, Length, Motion, Velocity Min, Velocity Max, Free. Nothing else |
| Start | 8 moving nodes and two vertical wires |
| Numbers | `FD 0000`. Same number, locks, Density and settings: same roll |
| Look | RT-TOIL's, copied in rather than shared |

## Details

- **Transpose reference.** The note played becomes the root, octave included. Root C3: D3
  moves everything up 2 semitones, D4 up 14.
- **Latch.** Goes back to the set root when playback stops or starts.
- **Quantize only delays.** A note waits for the next grid line. If a node hits twice in
  one grid step, only the first plays.
- **Same pitch again.** The sounding note ends before the new one starts. Two nodes on the
  same pitch at the same moment make one note, the louder. †
- **Late pitch.** A quantized note takes its pitch when it sounds, not when the wire was
  hit, so a key change on the bar line applies to notes snapped to that line. †
- **Y starts a quarter cycle ahead of X**, or equal speeds would draw a diagonal line. †
- **Jumps are silent.** A node moved by a roll, a wave change or a song jump plucks
  nothing on the way. †
- **Muted nodes** keep moving, dimmed, and pluck nothing. †
- **Sync stays as set.** Random rolls speeds, not the Sync switches. †
- **NOTES are host parameters**, but Back, Reset and favourites carry them too, since Random
  rolls them. An automated roll can't set parameters, so its NOTES play over them. One that is
  then changed goes its own way. †
- **Random motion comes from the song position**, like everything else, so a render repeats.
  The random wave is one path all nodes follow; Surge and Swell differ from node to node. Surge never
  takes a node more than a cycle from where it would be. †
- **Free is the exception:** what plays depends on what played before. Rolling, or switching it
  off, lines the nodes up with the song again. †
- **Chords wait for their line.** A hit on a chord or bass wire plays on the next strike, so
  they land on the beat. With no hit since the last one, that strike rests. Playback, a jump
  or a new sound always opens with the chord, held to the next strike. †
- **Bunches** follow their first node along the same way, up to about a tenth of a beat apart,
  and share its Phase, Vary, Surge and Swell. The first to hit a wire sets how far the whole
  bunch waits for the grid. Rob asked for NOD-E's chords, which come from single notes landing
  together: with bunches 68% of notes did in a test of 200 rolls, without them 20%. †
- **Voicing.** Every other step of the scale, each voice kept within 7 semitones below and 4
  above the root, so chords change by small steps. The bass is two octaves lower. †
- **A held key is left alone.** A melody note on a key the chord is holding goes up an octave. †
- **Spin** shrinks the field just enough, as it turns, that no node leaves it. It's always in
  time with the song. †
- **Tempo while stopped** is Live's current tempo.
- **Automated Random** takes its number from the song position, as in RT-TOIL, and plays
  on top of your own patch until playback starts again.

## Not in v1

A preview sound, cables and modulation of the motion, contact between nodes, a channel per
node, replaying the history in the plugin, Mac and Linux builds.

## Steps

One branch and one PR per step. Each ends with something Rob can try.

| # | Plan | Ends with |
|---|---|---|
| 1 | [Routing test](plans/01-routing-test.md) | Proof that Live takes our MIDI |
| 2 | [Engine](plans/02-engine.md) | Tested note generation, no window |
| 3 | [Field](plans/03-field.md) | A plain but playable plugin |
| 4 | [Random](plans/04-random.md) | Rolls, locks, back and forward |
| 5 | [Look](plans/05-look.md) | The Obi Rack window |
| 6 | [History](plans/06-history.md) | Dragging MIDI into Live |

Step 1 gates the rest. Steps 2 to 6 run in order.
