# RT-FD17

A MIDI generator for Ableton Live, a sibling of
[RT-TOIL](https://github.com/SwiftFaze/rt-toil). Nodes drift around a field and pluck wires
stretched across it. Every pluck is a note.

It makes no sound itself: put it on a MIDI track, and on the synth's track set `MIDI From`
to that track, then to RT-FD17, with Monitor on In.

The design is in `docs/design.md`, with a plan for each step in `docs/plans`.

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
