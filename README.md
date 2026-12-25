# RT-FD17

A MIDI generator for Ableton Live, a sibling of
[RT-TOIL](https://github.com/SwiftFaze/rt-toil). Nodes drift around a box and pass through
rails that stand across it. Every pass is a note.

It makes no sound itself: it plays another track's synth.

## Using it

**Routing in Live.** Put RT-FD17 on a MIDI track. On the synth's track, set `MIDI From` to
that track, pick RT-FD17 in the box under it, and set Monitor to In. Press play, or **Run**
to hear it with Live stopped.

**The field.** One to twelve nodes drift on two LFOs, one sideways and one up and down.
Each is a sine, a triangle or a random path. Surge makes each node speed up and slow down by
chance, and Swell makes it swing wider and narrower. Spin turns the whole field round its
middle, either way. Speed slows everything, down to a sixteenth.
When a node enters a rail its note starts, and when it leaves, the note lets go. Where it
enters sets how loud: high up is loud. A level rail is loud at the right.

Drag the empty part to turn the box, or press **Front** to see it flat. Opacity fades the
rails and the grid. **Hide UI**, or `H`, fills the window with the
field, and Escape brings the rest back.

**Locking on.** Click a node, in the field or by its note in PITCH, and a reticle follows it. Its
box has its pitch and mute, and what all notes share: Grid and Pull bring them to the
beat, Length is a note value, By Speed makes faster nodes play shorter notes, and Velocity is a
range from quiet to loud. The arrows go to the
next node and the one before. Escape lets go.

**Rails.** **+ Rail** adds one, up to eight. Click one to open its box and get
its two handles: drag those to widen it, or its middle to move it. The wider it is, the longer
a note holds. Pitch is added to every note played on it, Chance sets how often it answers,
Ring how long its notes last after the node has left, and Plays From whether it listens to
both sides or one. The dice beside **+ Rail** rolls only the rails and keeps everything else, and the lock keeps
them from Random. The corner button turns it upright or level, and Delete removes it. Wires in
projects from before rails still play as they did, and that button makes a rail of one.

**Bunches.** Nodes go their own ways, and long notes that overlap make the harmony. For struck
chords, Bunch sets how many nodes travel together, one just behind the other. They reach a
rail almost at once, so single notes make a chord. Loose is how far apart they strike, and
Grid moves the whole chord, never the notes in it. The first few nodes, set by Solo, stay
on their own for the melody. Lift takes those up in octaves.

**Chords and bass.** A rail plays a part: Melody, Chord or Bass. A melody rail plays the
note of the node that enters it. A chord rail plays a whole chord built on that node's pitch,
close around the root. A bass rail plays that node's note two octaves down, or the nearest one
that fits the chord. Both wait for the next strike, then hold; with no hit, that strike is left
out. There is always one where playback starts. Set CHORDS to **Steps** to take the chords from
a progression instead, and drag each one up or down. Lasts is how long each chord stays, Hits
how often it can be played, Hold how long it rings, and Fit moves some of the melody to it.

**Free.** The nodes follow the song, so a loop plays the same notes each time round. With
**Free** on they carry on regardless, and every pass is different. A render won't repeat
either: drag what you like out of the history.

**Pitch.** A line for each node, kept in the scale. Drag along it to set the pitch, up or
down from the root in the middle. The number mutes the node. A key played into the track
moves everything to that root until playback stops.

**Random.** The red strip, or `R`. Every roll has a number. Every pitch and rail is drawn by
itself, with no templates. The gear sets how many melody notes a bar it makes, whether it
lands right away or on the next beat or bar, and what it draws from. It also lists every
control: lit ones Random changes, and a click makes it leave one alone. Each
section has a dice for itself and a lock that keeps Random away. The scale and the root have
locks of their own, on to begin with: open them and Random, or the dice in PITCH, changes the
key too. Left and right arrows go back and forward, `F` keeps a favourite with everything as it is, and the circular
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
ctest --test-dir build -C Release -j 4
```

To check the plugin the way a DAW would load it:

```
build/src/plugin/fd17_hostcheck_artefacts/Release/fd17_hostcheck build/src/plugin/RtFd17_artefacts/Release/VST3/RT-FD17.vst3 renders
```
