#pragma once

// The chords under the melody, built on the nodes that hit the chord wires or taken from a
// progression that goes round with the song, and how the chord and bass wires play them.

#include "Scale.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace fd17
{

inline constexpr int maxChords = 8, fewestVoices = 2, mostVoices = 5, highestLift = 2;
inline constexpr float shortestHold = 0.05f;
inline constexpr std::array<double, 4> chordBeats { 2.0, 4.0, 8.0, 16.0 }; // how long a chord can last
inline constexpr std::array<int, 3> strikesPerChord { 1, 2, 4 };

struct Harmony
{
    int count = 4;
    std::array<int, maxChords> degrees { 0, 3, 2, 4, 0, 1, 3, 4 }; // steps of the scale, from the root
    int lasts = 1;                              // of chordBeats
    int voices = 3;
    bool open = false;                          // every second voice an octave up
    int chordStrikes = 0, bassStrikes = 0;      // of strikesPerChord
    float chordHold = 0.95f, bassHold = 0.95f;  // of the time to the next strike
    int lift = 0;                               // of the melody, in octaves
    float follow = 0.0f;                        // how many melody notes move to the nearest note of the chord
    bool fromNodes = true;                      // or from the progression

    bool operator== (const Harmony& o) const
    {
        return count == o.count && std::equal (degrees.begin(), degrees.begin() + count, o.degrees.begin()) && lasts == o.lasts
            && voices == o.voices && open == o.open && chordStrikes == o.chordStrikes && bassStrikes == o.bassStrikes
            && chordHold == o.chordHold && bassHold == o.bassHold && lift == o.lift && follow == o.follow && fromNodes == o.fromNodes;
    }
};

// Which chord plays at a place in the song.
inline int chordIndexAt (const Harmony& h, double beat)
{
    const auto n = (int64_t) std::floor (beat / chordBeats[(size_t) h.lasts] + 1.0e-9);
    return (int) (((n % h.count) + h.count) % h.count);
}

// Chords are named by the step of the scale they're built on, within an octave.
inline int degreeOf (int scale, const Harmony& h, int chord) { return h.degrees[(size_t) chord] % scales[(size_t) scale].count; }
inline int degreeOfStep (int scale, int step) { return step - scales[(size_t) scale].count * floorDiv (step, scales[(size_t) scale].count); }

// A voice of a chord in semitones from the root: every other step of the scale. That would
// be a cluster in the chromatic one, so there it's a minor chord.
inline int chordTone (int scale, int degree, int voice)
{
    constexpr int minor[] { 0, 3, 7, 10, 14 };
    return scales[(size_t) scale].count == 12 ? degree + minor[voice] : stepToSemitones (scale, degree + 2 * voice);
}

// The octave around the root: 7 below to 4 above. Keeping every chord in it moves each voice
// as little as a pianist's hand would.
inline int aroundRoot (int semitones) { return semitones - 12 * floorDiv (semitones + 7, 12); }

using Voicing = std::array<int, mostVoices>;

// The chord as played, lowest first. Returns how many voices.
inline int voiceChord (int scale, const Harmony& h, int degree, Voicing& out)
{
    for (int v = 0; v < h.voices; ++v)
    {
        auto at = aroundRoot (chordTone (scale, degree, v));
        while (std::find (out.begin(), out.begin() + v, at) != out.begin() + v)
            at += 12; // small scales come round to the same note
        out[(size_t) v] = at;
    }
    std::sort (out.begin(), out.begin() + h.voices);
    if (h.open)
        for (int v = 1; v < h.voices; v += 2)
        {
            auto at = out[(size_t) v] + 12;
            while (std::find (out.begin(), out.begin() + h.voices, at) != out.begin() + h.voices)
                at += 12;
            out[(size_t) v] = at;
        }
    return h.voices;
}


// The nearest note of the chord, in any octave. Halfway between two goes down.
inline int snapToChord (int scale, const Harmony& h, int degree, int semitones)
{
    int best = 100;
    for (int v = 0; v < h.voices; ++v)
    {
        const auto tone = chordTone (scale, degree, v);
        const auto away = tone - semitones - 12 * floorDiv (tone - semitones + 6, 12); // -6 to 5
        if (std::abs (away) < std::abs (best) || (std::abs (away) == std::abs (best) && away < best))
            best = away;
    }
    return semitones + best;
}

} // namespace fd17
