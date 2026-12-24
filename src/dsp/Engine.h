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
    Part part = Part::Melody;
};

struct Hit // for the window
{
    int node = 0, wire = 0;
    float where = 0.0f;                 // 0 at the soft end, 1 at the loud one
    bool forward = false;               // the side it came from
    bool missed = false;                // Chance said no
    float inside = 0.0f, rings = 0.0f; // beats it stays in the rail, and rings after that
    int velocity = 0, pitch = -1;       // the note, when it's known already: a chord isn't until it's struck
};

inline constexpr int ticksPerBeat = 192;
inline constexpr double longestInside = 32.0, longestNote = 64.0; // beats
inline constexpr double usualSpeed = 0.6; // of a node, in field units a beat: the length Motion leaves alone

class Engine
{
public:
    static constexpr int noChord = -1;
    static constexpr int maxEvents = 1024, maxWaiting = 512, maxHits = 256;

    void prepare (double newSampleRate) { sampleRate = newSampleRate; }

    // Fills events(), in time order.
    void process (const Transport&, const Settings&, const Patch&, const NoteIn* notesIn, int numNotesIn, int numSamples);

    // Ends every sounding note and forgets the waiting ones. Fills events().
    void silence();

    // A new sound: the nodes line up with the song again and waiting notes are dropped.
    // Sounding ones finish, but for a chord and its bass, which make way for the new ones.
    void newPatch() { numWaiting = 0; realign = true; }

    const NoteEvent* events() const { return out.data(); }
    int numEvents() const { return numOut; }
    const Hit* hits() const { return plucked.data(); }
    int numHits() const { return numPlucked; }

    double beat() const { return position; }  // where the next block should start
    bool isActive() const { return active; }  // notes can come
    int chord (const Patch& p) const { return p.harmony.fromNodes ? chordNow : degreeOf (p.scale, p.harmony, chordIndexAt (p.harmony, position)); } // or noChord
    int transposedTo() const { return latch; } // the last note received, or -1
    Point nodeAt (const Patch& p, int node) const { return motion.at (p, node, position); }

private:
    struct Waiting
    {
        int64_t due = 0; // samples from the start of the block
        int node = 0, velocity = 0, step = 0, wirePitch = 0; // a chord's step is which voice, and a bass's its node's
        int64_t length = 0;
        Part part = Part::Melody;
        bool follows = false; // moves to the chord
        double beat = 0.0;    // where in the song, for the chord of the progression
        int chord = noChord;  // the one it's part of, when they come from the nodes
    };
    int nearestNode (const Patch&, Part, double beat) const;
    double leaves (const Patch&, int node, const Wire&, double entered) const; // the beat it goes out of the rail
    int chordOf (const Waiting&, const Patch&) const; // its degree, or noChord
    struct Sounding { bool on = false; int64_t endsIn = 0; int64_t startedAt = -1; int node = 0; Part part = Part::Melody; };
    struct Plucked { bool on = false; int node = 0, velocity = 0, wirePitch = 0; float stretch = 0.0f; double until = -1.0e9; }; // on again while the node is inside

    void emit (const NoteEvent&);
    void end (int pitch, int64_t sample);
    void tick (int64_t index, double start, double beatsPerSample, const Transport&, const Settings&, const Patch&);
    void wait (const Waiting&);
    void show (const Hit&);
    void strike (int64_t index, double start, double beatsPerSample, const Settings&, const Patch&);
    int pitchOf (const Waiting&, const Settings&, const Patch&) const; // or -1 for a voice the chord has lost
    void moveTo (double beat, bool carryOn, const Transport&, const Settings&, const Patch&);
    void play (const Settings&, const Patch&, const NoteIn*, int numNotesIn, int numSamples);

    double sampleRate = 48000.0;
    Motion motion;
    double position = 0.0;
    int64_t nextTick = 0;
    bool active = false, wasPlaying = false, wasFree = false, realign = false;
    int64_t chanceShift = 0; // running free, Chance goes by the motion's ticks and not the song's
    int latch = -1;
    // The first of a bunch to hit a wire waits for the grid, and the rest keep their distance
    // from it, so a chord stays one.
    struct Lead { double when = -1.0e9, delay = 0.0; int64_t line = 0; int node = -1; };
    std::array<std::array<Lead, maxWires>, maxNodes> leads {}; // by group
    std::array<int64_t, maxNodes> lastStep {}; // of the grid, that each node played on

    // Chord and bass wires don't play when they're hit, but on the next strike of the
    // progression. Where playback starts, or a sound does, there's always one.
    std::array<Plucked, numParts> plucks {};
    bool opening = false;
    int struckChord = noChord;                       // the last one a node chose, as far as the ticks have got
    int chordNow = noChord;                          // and the one that sounds

    std::array<Waiting, maxWaiting> waiting {}; // soonest first, at the same sample chords first and then the louder
    int numWaiting = 0;
    std::array<Sounding, 128> sounding {};
    int numSounding = 0;

    std::array<NoteEvent, maxEvents> out {};
    int numOut = 0;
    std::array<Hit, maxHits> plucked {};
    int numPlucked = 0;
};

} // namespace fd17
