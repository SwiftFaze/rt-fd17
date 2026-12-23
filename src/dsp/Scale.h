#pragma once

#include <array>
#include <cstdint>

namespace fd17
{

struct Scale
{
    const char* id;   // saved, never changes
    const char* name;
    int count;
    std::array<int, 12> semitones;
};

inline constexpr std::array<Scale, 12> scales { {
    { "min_pent", "Minor pentatonic", 5, { 0, 3, 5, 7, 10 } },
    { "maj_pent", "Major pentatonic", 5, { 0, 2, 4, 7, 9 } },
    { "minor", "Minor", 7, { 0, 2, 3, 5, 7, 8, 10 } },
    { "major", "Major", 7, { 0, 2, 4, 5, 7, 9, 11 } },
    { "dorian", "Dorian", 7, { 0, 2, 3, 5, 7, 9, 10 } },
    { "phrygian", "Phrygian", 7, { 0, 1, 3, 5, 7, 8, 10 } },
    { "lydian", "Lydian", 7, { 0, 2, 4, 6, 7, 9, 11 } },
    { "mixolydian", "Mixolydian", 7, { 0, 2, 4, 5, 7, 9, 10 } },
    { "harm_minor", "Harmonic minor", 7, { 0, 2, 3, 5, 7, 8, 11 } },
    { "whole", "Whole tone", 6, { 0, 2, 4, 6, 8, 10 } },
    { "hirajoshi", "Hirajoshi", 5, { 0, 2, 3, 7, 8 } },
    { "chromatic", "Chromatic", 12, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } },
} };

inline constexpr int octavesEitherWay = 2;

inline int floorDiv (int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

inline int highestStep (int scale) { return scales[(size_t) scale].count * octavesEitherWay; }

// Semitones above the root for a step of the scale, which can be negative.
inline int stepToSemitones (int scale, int step)
{
    const auto& s = scales[(size_t) scale];
    const auto octave = floorDiv (step, s.count);
    return octave * 12 + s.semitones[(size_t) (step - octave * s.count)];
}

// The nearest note of the scale. Halfway between two goes down.
inline int snapToScale (int scale, int semitones)
{
    const auto& s = scales[(size_t) scale];
    const auto inScale = [&] (int v)
    {
        const auto pitchClass = v - floorDiv (v, 12) * 12;
        for (int i = 0; i < s.count; ++i)
            if (s.semitones[(size_t) i] == pitchClass)
                return true;
        return false;
    };
    for (int away = 0; away < 12; ++away)
    {
        if (inScale (semitones - away))
            return semitones - away;
        if (inScale (semitones + away))
            return semitones + away;
    }
    return semitones;
}

// Brings a note into MIDI's range by octaves.
inline int foldToMidi (int note)
{
    while (note < 0)
        note += 12;
    while (note > 127)
        note -= 12;
    return note;
}

} // namespace fd17
