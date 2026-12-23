#pragma once

#include "Patch.h"

#include <cstdint>

namespace fd17
{

inline constexpr int numRolls = 10000;

enum class Section { Motion, Wires, Pitch, Notes };
inline constexpr int numSections = 4;

struct Locks // what Random leaves alone, by Section
{
    std::array<bool, numSections> on {};
    bool operator[] (Section s) const { return on[(size_t) s]; }
};

struct Density { int least = 4, most = 32; }; // notes a bar
inline constexpr int highestDensity = 64;

// The sound with this catalogue number: its motion, wires and node pitches, apart from what
// is locked. It starts from a hand-tuned recipe, and is played silently and adjusted until
// it lands in the density range. The same number, locks, locked parts, Sync switches and
// density always give the same sound. Never allocates: the audio thread rolls too.
Patch makeRoll (int number, const Patch& base, const Locks&, const Density&);

// One section's own dice. PITCH's rolls the scale and the root as well.
Patch rollSection (int number, const Patch& base, Section, const Density&);

// Notes a bar over eight bars of 4/4 at 120, after Chance and before Quantize.
float notesPerBar (const Patch&);

} // namespace fd17
