# RT-FD17

A MIDI generator for Ableton Live, a sibling of
[RT-TOIL](https://github.com/SwiftFaze/rt-toil). Nodes drift around a field and pluck wires
stretched across it. Every pluck is a note.

It makes no sound itself: it plays another track's synth.

## Using it

**Routing in Live.** Put RT-FD17 on a MIDI track. On the synth's track, set `MIDI From` to
that track, pick RT-FD17 in the box under it, and set Monitor to In. Press play, or **Run**
to hear it with Live stopped.

**The field.** One to twelve nodes drift on two LFOs, one sideways and one up and down.
Each is a sine, a triangle or a random path. Surge makes each node speed up and slow down by
chance, and Swell makes it swing wider and narrower. Spin turns the whole field round its
middle, either way. Speed slows everything, down to a sixteenth.
When a node crosses a wire, its note plays. Where it hits sets how loud: the thin end of a
wire is quiet, the thick end loud.

**Wires.** Double-click to add one, up to eight. Drag it, or its ends, to move it, and press
Delete to remove it. The picked wire's Pitch is added to every note played on it, Chance
sets how often it answers, Length stretches its notes, and it can be hit from both sides or
just one.

**Bunches.** Bunch sets how many nodes travel together, one just behind the other. They hit a
wire almost at once, so single notes make a chord. Loose is how far apart they strike, and
Quantize moves the whole chord, never the notes in it. The first few nodes, set by Solo, stay
on their own for the melody. Lift takes those up in octaves.

**Chord and bass wires.** A wire plays a part: Melody, Chord or Bass. A melody wire plays the
note of the node that hits it. A chord wire plays a whole chord built on that node's pitch,
close around the root. A bass wire plays that node's note two octaves down, or the nearest one
that fits the chord. Both wait for the next strike, then hold; with no hit, that strike is left
out. There is always one where playback starts. Set CHORDS to **Steps** to take the chords from
a progression you draw instead of from the nodes. Lasts is how long each chord stays, Strikes
how often it can be played, Hold how long it rings, and Follow moves some of the melody to it.

**Free.** The nodes follow the song, so a loop plays the same notes each time round. With
**Free** on they carry on regardless, and every pass is different. A render won't repeat
either: drag what you like out of the history.

**Pitch.** Each bar is a node's note, kept in the scale. The square under it mutes the node.
A key played into the track moves everything to that root until playback stops.

**Notes.** Quantize and Strength pull notes to the grid. Length is a note value, and Motion
makes faster nodes play shorter notes. Vel Min and Max set how quiet and loud wires play.

**Random.** The red strip, or `R`. Every roll has a number and lands between Fewest and Most
melody notes a bar, right away or on the next beat or bar. Every pitch and wire is drawn by
itself, with no templates. The gear sets what it draws from, and lists every
control: lit ones Random changes, and a click makes it leave one alone. Each
section has a dice for itself and a lock that keeps Random away. The scale and the root have
locks of their own, on to begin with: open them and Random, or the dice in PITCH, changes the
key too. Left and right arrows go back and forward, `F` keeps a favourite, and the circular
arrow starts over.

**Automation.** Automate **Random** to roll from the song. The same place in the song always
gives the same roll, so every render plays the same notes.

**History.** Everything played in the last ten minutes, saved with the project. Drag across
it to select whole bars (Shift for any length), then drag the selection into Live as a clip.
**Drag MIDI** takes the selection, or the last four bars. The wheel zooms, Shift and the
wheel scroll, and a double-click goes back to now.

The design is in `docs/design.md`, with a plan for each step in `docs/plans`, and the look in
`DESIGN.md`.

## Building

Needs Visual Studio 2022 Build Tools with C++, and CMake 3.22 or later. JUCE is downloaded
on the first run.

```
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release
```

To check the plugin the way a DAW would load it:

```
build/src/plugin/fd17_hostcheck_artefacts/Release/fd17_hostcheck build/src/plugin/RtFd17_artefacts/Release/VST3/RT-FD17.vst3 renders
```
