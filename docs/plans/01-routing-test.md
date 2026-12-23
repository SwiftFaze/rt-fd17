# Step 1: routing test

**Goal:** find out how Live 12 handles MIDI from our VST3 before building on it.
**Branch:** `feat/routing-test`

## Why first

Everything depends on another track receiving our notes, on time, with none left hanging.
None of that has been checked in Live yet.

## Build

1. Project skeleton, following RT-TOIL's:
   - `CMakeLists.txt`: C++17, static MSVC runtime, `fd17_dsp` (no JUCE), `fd17_tests`,
     option `FD17_PLUGIN`.
   - `src/plugin/CMakeLists.txt`: JUCE 8.0.18-security, the same tag as RT-TOIL, target `RtFd17`.
   - `.gitignore`: `build/`, `.deps/`, `renders/`.
   - To skip the JUCE download, configure with
     `-DFETCHCONTENT_SOURCE_DIR_JUCE=C:/Users/Rob/IdeaProjects/rt-toil/.deps/juce-src`.
2. Plugin identity:
   - `PRODUCT_NAME "RT-FD17"`, `COMPANY_NAME "RAWT"`, `BUNDLE_ID "com.rawt.rt-fd17"`,
     `PLUGIN_MANUFACTURER_CODE Rawt`, `PLUGIN_CODE Fd17`.
   - `IS_SYNTH TRUE`, `VST3_CATEGORIES Instrument`, MIDI input and output on. Expected to
     be what Live needs: a MIDI track feeds MIDI to an instrument, and RT-TOIL's effect
     type would have to sit after one.
   - A silent stereo output.
   - Keep `JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0`.
3. A steady test pattern: C3 on every 1/16, half a step long, placed to the sample from
   the song position. It plays while Live plays, or while Run is on.
4. A bare window, thrown away in step 3:
   - Run.
   - Channels: all on 1, or alternating 1 and 2.
   - The last MIDI note received, and the song position.
   - A tile that drags out a fixed one-bar `.mid`, to test step 6's drag early.
5. On stop, bypass and Run off, send a note-off for each sounding note. Not "all notes
   off", which is a controller message and may not get through.
6. `tools/HostCheck.cpp`: loads the built `.vst3`, checks it's listed as an instrument that
   takes and makes MIDI, and checks the note times at block sizes 64, 512 and 2048.

## Rob tries in Live

Setup: RT-FD17 on MIDI track A. A synth on MIDI track B, `MIDI From` track A, then
`RT-FD17` in the second chooser, Monitor on In.

| # | Try | Want |
|---|---|---|
| 1 | Press play | The synth plays |
| 2 | Record track B for 8 bars and look at the clip | Notes on the grid, or all late by the same amount |
| 3 | Stop mid-note, 10 times | Nothing hangs |
| 4 | Switch the device off mid-note | Nothing hangs |
| 5 | Loop one bar | No doubled or missing notes at the seam |
| 6 | Live stopped, Run on | Notes keep coming |
| 7 | A MIDI clip on track A | The window shows its notes |
| 8 | Alternate channels, record track B | See whether the channels survive |
| 9 | Drag the tile onto a track | A one-bar MIDI clip |
| 10 | Freeze or export with the synth on track B | The synth is in the audio |

Write the results in this file, under "Results".

## If it fails

- **Not offered in `MIDI From`, or silent:** try the effect type on an audio track, then
  stop and revisit the format with Rob. Fallbacks: hosting the synth inside the plugin, a
  virtual MIDI port, or a Max for Live device.
- **Uneven timing (2):** measure it. Step 2 can't fix jitter that Live adds.
- **Hangs when switched off (4):** the host may stop calling us before we can send the
  note-offs. Look for a workaround, or write it down as a known limit.
- **Channels survive (8):** tell Rob. A channel per node becomes possible later.

## Done when

- The host check passes.
- 1 to 7 and 9 work in Live, or Rob has accepted what doesn't.
- The results are written down here.

## Results

Built 2026-12-23. The engine tests and the host check pass. Not tried in Live yet:
Rob chose to build every step first and test at the end.

A device switched off with its switch may get no more calls from Live. If that happens
mid-note, the note-off is sent when it is switched on again, so test 4 may show a note
that hangs until then.
