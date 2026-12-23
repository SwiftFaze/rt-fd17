#pragma once

// Step 1 only: a steady C3 on every sixteenth, to find out how Live handles our MIDI.
// Replaced by the engine in step 3.

#include <cstdint>
#include <functional>

namespace fd17
{

struct Transport
{
    double ppq = 0.0; // beats, at the first sample of the block
    double bpm = 120.0;
    bool playing = false;
};

struct NoteEvent
{
    int sample = 0; // in the block
    bool on = false;
    int note = 60;  // C3 in Live
    int channel = 1;
};

class TestPattern
{
public:
    static constexpr double stepBeats = 0.25, noteBeats = 0.125;
    using Emit = std::function<void (const NoteEvent&)>;

    // run keeps it going while the song is stopped. alternate puts every other step on
    // channel 2. Emits in time order.
    void process (const Transport&, bool run, bool alternate, double sampleRate, int numSamples, const Emit&);

    // Ends the sounding note, if there is one.
    void silence (const Emit&);

    double beat() const { return position; }

private:
    void endNote (int sample, const Emit&);

    double position = 0.0; // where the next block should start
    int64_t nextStep = 0;
    bool wasActive = false, wasPlaying = false;
    bool sounding = false;
    int soundingChannel = 1;
    int64_t endsIn = 0; // samples from the start of the block, so a loop can't lose the end
};

} // namespace fd17
