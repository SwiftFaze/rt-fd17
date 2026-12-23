#pragma once

// Turns a patch and a place in the song into notes. Never allocates while playing.

#include "Crossing.h"

#include <cstdint>
#include <utility>

namespace fd17
{

struct Transport
{
    double ppq = 0.0; // beats, at the first sample of the block
    double bpm = 120.0;
    bool playing = false;
};

struct NoteIn { int sample = 0, note = 60; }; // a note received, which transposes

struct NoteEvent
{
    int sample = 0;
    bool on = false;
    int pitch = 60, velocity = 100, node = 0;
    int64_t length = 0; // samples it's meant to last
};

struct Hit { int node = 0, wire = 0; float where = 0.0f; }; // for the window

inline constexpr int ticksPerBeat = 192;
inline constexpr double usualSpeed = 0.6; // of a node, in field units a beat: the length Motion leaves alone

class Engine
{
public:
    static constexpr int maxEvents = 1024, maxWaiting = 512, maxHits = 256;

    void prepare (double newSampleRate) { sampleRate = newSampleRate; }

    // Fills events(), in time order.
    void process (const Transport&, const Settings&, const Patch&, const NoteIn* notesIn, int numNotesIn, int numSamples);

    // Ends every sounding note and forgets the waiting ones. Fills events().
    void silence();

    // A new sound: the nodes line up with the song again and waiting notes are dropped.
    // Sounding ones finish.
    void newPatch() { numWaiting = 0; realign = true; }

    const NoteEvent* events() const { return out.data(); }
    int numEvents() const { return numOut; }
    const Hit* hits() const { return plucked.data(); }
    int numHits() const { return numPlucked; }

    double beat() const { return position; }  // where the next block should start
    bool isActive() const { return active; }  // notes can come
    int transposedTo() const { return latch; } // the last note received, or -1
    Point nodeAt (const Patch& p, int node) const { return motion.at (p, node, position); }

private:
    struct Waiting
    {
        int64_t due = 0; // samples from the start of the block
        int node = 0, velocity = 0, step = 0, wirePitch = 0;
        int64_t length = 0;
    };
    struct Sounding { bool on = false; int64_t endsIn = 0; int64_t startedAt = -1; int node = 0; };

    void emit (const NoteEvent&);
    void end (int pitch, int64_t sample);
    void tick (int64_t index, double start, double beatsPerSample, const Transport&, const Settings&, const Patch&);
    void wait (const Waiting&);
    void moveTo (double beat, bool carryOn, const Transport&, const Settings&, const Patch&);
    void play (const Settings&, const Patch&, const NoteIn*, int numNotesIn, int numSamples);

    double sampleRate = 48000.0;
    Motion motion;
    double position = 0.0;
    int64_t nextTick = 0;
    bool active = false, wasPlaying = false, wasFree = false, realign = false;
    int64_t chanceShift = 0; // running free, Chance goes by the motion's ticks and not the song's
    int latch = -1;
    std::array<int64_t, maxNodes> lastStep {}; // of the grid, that each node played on

    std::array<Waiting, maxWaiting> waiting {}; // soonest first, louder first at the same sample
    int numWaiting = 0;
    std::array<Sounding, 128> sounding {};
    int numSounding = 0;

    std::array<NoteEvent, maxEvents> out {};
    int numOut = 0;
    std::array<Hit, maxHits> plucked {};
    int numPlucked = 0;
};

} // namespace fd17
