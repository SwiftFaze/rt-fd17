#pragma once

#include "Patch.h"

#include <cstdint>

namespace fd17
{

inline constexpr int numRolls = 10000;

// What can be locked. The first four have a dice as well. PITCH's rolls the scale and the
// root too, unless they're locked.
enum class Section { Motion, Wires, Pitch, Notes, Scale, Root };
inline constexpr int numSections = 6, numDice = 4;

struct Locks // what Random leaves alone, by Section
{
    std::array<bool, numSections> on {};
    bool operator[] (Section s) const { return on[(size_t) s]; }
};

struct Density { int least = 4, most = 32; }; // notes a bar
inline constexpr int highestDensity = 64;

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
NoteControls rollNotes (int number);

// The sound with this catalogue number: its motion, wires, pitches, scale and root, apart from
// what is locked. It starts from a hand-tuned recipe, and is played silently and adjusted until
// it lands in the density range. The same number, locks, locked parts, Sync switches and
// density always give the same sound. Never allocates: the audio thread rolls too.
Patch makeRoll (int number, const Patch& base, const Locks&, const Density&);

// One section's own dice: MOTION, WIRES or PITCH.
Patch rollSection (int number, const Patch& base, Section, const Locks&, const Density&);

// Notes a bar over eight bars of 4/4 at 120, after Chance and before Quantize.
float notesPerBar (const Patch&);

} // namespace fd17
