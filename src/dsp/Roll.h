#pragma once

#include "Patch.h"

#include <cstdint>

namespace fd17
{

inline constexpr int numRolls = 10000;

// What can be locked. The first five have a dice as well. PITCH's rolls the scale and the
// root too, unless they're locked.
enum class Section { Motion, Wires, Pitch, Notes, Chords, Scale, Root };
inline constexpr int numSections = 7, numDice = 5;

struct Locks // what Random leaves alone, by Section
{
    std::array<bool, numSections> on {};
    bool operator[] (Section s) const { return on[(size_t) s]; }
};

struct Density { int least = 4, most = 32; }; // notes a bar
inline constexpr int highestDensity = 64;

// How Random goes about it: the settings page.
// Everything Random can change, apart from the scale and the root, which have their locks. In
// the order they're saved in: new ones go at the end.
enum class Item
{
    Wave, Freq, Phase, Vary, Amp, Surge, Swell, Spin, NodeCount,
    WireCount, Place, Parts, WirePitch, Chance, WireLength, WireDirection, // WireLength is how long its notes ring
    NodePitch, Mutes,
    Quantize, Strength, Length, Motion, VelocityMin, VelocityMax, // by NoteControl
    Source, Progression, ChordCount, Lasts, Voices, Spread, ChordStrikes, ChordHold, BassStrikes, BassHold, Lift, Follow,
    Bunch, Solo, Loose,
    RailWidth
};
inline constexpr int numItems = 40;

enum class Often { Never, Sometimes, Always };
struct RollSettings
{
    struct Range
    {
        int low, high;
        bool operator== (const Range& o) const { return low == o.low && high == o.high; }
    };
    Range nodes { 4, 12 }, wires { 2, 5 };
    std::array<bool, 3> waves { true, true, true };            // by Wave
    int bend = 1;                                              // Surge and Swell: less, normal, more
    Often spin = Often::Sometimes, bunches = Often::Always;
    int railWidth = 1;                                         // of the melody's: narrow, mixed, wide
    Range octaves { -2, 2 };                                   // of the node pitches, from the root
    Often chords = Often::Never, bass = Often::Sometimes;      // rails of their own
    Range voices { 3, 4 };
    std::array<bool, chordBeats.size()> lasts { false, true, true, false };
    int source = 0;                                            // of the chords: the nodes, either, the progression
    std::array<bool, numItems> changes = allOn();              // by Item. The rest stay as they are

    bool operator[] (Item i) const { return changes[(size_t) i]; }
    static std::array<bool, numItems> allOn()
    {
        std::array<bool, numItems> all;
        all.fill (true);
        return all;
    }

    bool operator== (const RollSettings& o) const
    {
        return nodes == o.nodes && wires == o.wires && waves == o.waves && bend == o.bend && spin == o.spin && bunches == o.bunches && railWidth == o.railWidth
            && octaves == o.octaves && chords == o.chords && bass == o.bass && voices == o.voices && lasts == o.lasts && source == o.source && changes == o.changes;
    }
};
RollSettings tidied (RollSettings); // anything out of range brought back into it

// The NOTES controls, as their host parameters have them.
enum class NoteControl { Quantize, Strength, Length, Motion, VelocityMin, VelocityMax };
struct NoteControls
{
    std::array<float, 6> value { 5.0f, 1.0f, 3.0f, 0.0f, 30.0f, 120.0f };
    float operator[] (NoteControl c) const { return value[(size_t) c]; }
    float& operator[] (NoteControl c) { return value[(size_t) c]; }
    bool operator== (const NoteControls& o) const // hosts round
    {
        return std::equal (value.begin(), value.end(), o.value.begin(), [] (float a, float b) { return std::abs (a - b) < 1.0e-3f; });
    }
};
NoteControls rollNotes (int number, const NoteControls& base = {}, const RollSettings& = {});

// The sound with this catalogue number: its motion, wires, pitches, chords, scale and root,
// apart from what is locked. Every part of it is drawn by itself, with no templates. It is
// then played silently and adjusted until its melody lands in the density range. The same
// number, locks, locked parts, Sync switches, density and settings always give the same
// sound. Never allocates: the audio thread rolls too.
Patch makeRoll (int number, const Patch& base, const Locks&, const Density&, const RollSettings& = {});

// One section's own dice, apart from NOTES. With no wire to play them, CHORDS' adds some,
// unless WIRES is locked.
Patch rollSection (int number, const Patch& base, Section, const Locks&, const Density&, const RollSettings& = {});

// Notes a bar over eight bars of 4/4 at 120, after Chance and before Quantize. Those of the
// melody, or of everything when no wire plays one.
float notesPerBar (const Patch&);

} // namespace fd17
