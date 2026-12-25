#pragma once

// A sound: how the nodes move, the rails they pluck and the pitches they carry. What a
// catalogue number stands for. The NOTES controls aren't part of it.

#include "Harmony.h"
#include "Rng.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace fd17
{

inline constexpr int maxNodes = 12, maxWires = 8;
inline constexpr float shortestWire = 0.05f; // the field is 2 by 2
inline constexpr float widestRail = 0.8f;

enum class Wave { Sine, Triangle, Random };

// Beats for one cycle of a synced LFO, slowest first.
inline constexpr std::array<double, 13> cycleBeats { 64, 48, 32, 24, 16, 12, 8, 6, 4, 3, 2, 1.5, 1 };

// Every knob is 0 to 1. The functions below say what that means.
struct AxisLfo
{
    Wave wave = Wave::Sine;
    bool sync = true;
    float freq = 0.5f, phase = 0.5f, variation = 0.0f, amp = 0.9f;
    float fm = 0.0f, am = 0.0f; // Surge and Swell: how far chance bends each node's speed and swing
    int seed = 0;               // which chance
    bool ownPaths = true;       // of the random wave: one for each node. Older sounds share one, a phase apart

    bool operator== (const AxisLfo& o) const
    {
        return wave == o.wave && sync == o.sync && freq == o.freq && phase == o.phase && variation == o.variation && amp == o.amp
            && fm == o.fm && am == o.am && seed == o.seed && ownPaths == o.ownPaths;
    }
};

inline int cycleIndex (float freq) { return std::clamp ((int) std::lround (freq * (float) (cycleBeats.size() - 1)), 0, (int) cycleBeats.size() - 1); }
inline float freqOfCycle (int index) { return (float) index / (float) (cycleBeats.size() - 1); }
inline double freeHz (float freq) { return 0.01 * std::pow (400.0, (double) freq); }    // 0.01 to 4 Hz
inline double phaseCycles (float phase) { return 0.5 * (double) phase * phase; }         // between neighbours, up to half a cycle
inline double variationRatio (float variation) { return 0.25 * (double) variation * variation; } // how much faster each next node is

struct Node
{
    int step = 0; // of the scale, from the root
    bool muted = false;
    bool operator== (const Node& o) const { return step == o.step && muted == o.muted; }
};

// What a wire plays: the node's own note, or the chord or bass note of the moment.
enum class Part { Melody, Chord, Bass };
inline constexpr int numParts = 3;

enum class Direction { Both, Forward, Backward }; // Forward: hit from the right of soft-to-loud

// What a node plucks. One made today is a rail: upright or level, from edge to edge, and as
// wide as it likes. A note starts when a node enters a rail and lets go after it leaves.
// Older projects have wires: thin, at any angle and of any length.
struct Wire
{
    float softX = 0.0f, softY = -0.8f, loudX = 0.0f, loudY = 0.8f; // the field is -1 to 1, up is positive
    int pitch = 0;         // semitones, -24 to 24
    float chance = 1.0f;
    float stretch = 0.0f;  // length as a power of two, -2 to 2
    Direction direction = Direction::Both;
    Part part = Part::Melody;
    float width = 0.0f;    // of a rail: 0 is a plain line, struck and let go at once

    bool isUpright() const { return softX == loudX && softY == -1.0f && loudY == 1.0f; } // a rail, loud at the top
    bool isLevel() const { return softY == loudY && softX == 1.0f && loudX == -1.0f; }   // a rail, loud at the left
    bool isRail() const { return isUpright() || isLevel(); }
    float middle() const { return isLevel() ? softY : softX; } // of a rail
    float half() const { return isRail() ? width * 0.5f : 0.0f; }
    float length() const { return std::hypot (loudX - softX, loudY - softY); }
    bool operator== (const Wire& o) const
    {
        return softX == o.softX && softY == o.softY && loudX == o.loudX && loudY == o.loudY && pitch == o.pitch
            && chance == o.chance && stretch == o.stretch && direction == o.direction && part == o.part && width == o.width;
    }
};

// Makes a wire a rail with its middle there, or as near as its width allows.
inline void placeRail (Wire& w, bool upright, float middle)
{
    const auto furthest = 1.0f - w.width * 0.5f;
    middle = std::clamp (middle, -furthest, furthest);
    w.softX = upright ? middle : 1.0f;
    w.loudX = upright ? middle : -1.0f;
    w.softY = upright ? -1.0f : middle;
    w.loudY = upright ? 1.0f : middle;
}

// Turning the whole field round its middle. How many beats a turn takes is one of cycleBeats.
inline constexpr int fastestSpin = 11;
inline double turnsPerBeat (int spin) { return spin == 0 ? 0.0 : (spin > 0 ? 1.0 : -1.0) / cycleBeats[(size_t) std::abs (spin) - 1]; }

inline constexpr int biggestBunch = 6, mostSolo = 8;

struct Patch
{
    int number = -1; // -1: never rolled
    AxisLfo x, y;
    int spin = 0; // -fastestSpin to fastestSpin, up is clockwise
    int nodeCount = 8;
    // Nodes that travel together, one just behind the other, so they hit a wire as a loosely
    // struck chord. The first few stay on their own, for the melody.
    int bunch = 1, solo = 2; // 1: every node is on its own
    float loose = 0.3f;
    std::array<Node, maxNodes> nodes {};
    int wireCount = 0;
    std::array<Wire, maxWires> wires {};
    int scale = 0;
    int root = 60; // C3 in Live
    Harmony harmony;

    bool isSolo (int node) const { return bunch <= 1 || node < solo; }
    int groupOf (int node) const { return isSolo (node) ? node : solo + (node - solo) / bunch; }
    int behind (int node) const { return isSolo (node) ? 0 : (node - solo) % bunch; } // the first of its bunch
    // In beats. Up to about a tenth for each, and no two gaps the same.
    double lag (int node) const
    {
        double beats = 0.0;
        for (int i = 0, n = behind (node); i < n; ++i)
            beats += 0.1 * loose * (0.4 + 1.2 * Rng (hashOf (0x1a6, (uint64_t) (node - i), 0)).uniform());
        return beats;
    }
    // How far it swings against the first, so that a chord is never struck quite the same.
    float reach (int node) const { return behind (node) == 0 ? 1.0f : 1.0f - 0.16f * loose * Rng (hashOf (0x5e4c, (uint64_t) node, 0)).uniform(); }

    bool has (Part part) const { return std::any_of (wires.begin(), wires.begin() + wireCount, [part] (const Wire& w) { return w.part == part; }); }

    bool operator== (const Patch& o) const
    {
        return number == o.number && x == o.x && y == o.y && spin == o.spin && nodeCount == o.nodeCount && bunch == o.bunch && solo == o.solo && loose == o.loose && nodes == o.nodes
            && wireCount == o.wireCount && std::equal (wires.begin(), wires.begin() + wireCount, o.wires.begin())
            && scale == o.scale && root == o.root && harmony == o.harmony;
    }
    bool operator!= (const Patch& o) const { return ! (*this == o); }
};

// Eight nodes and two upright rails, close to NOD-E.
inline Patch startingPatch()
{
    Patch p;
    p.x.freq = freqOfCycle (6); // two bars
    p.y.freq = freqOfCycle (5); // three bars
    p.x.phase = 0.33f; // close enough together to read as a ribbon
    p.y.phase = 0.42f;
    const int steps[maxNodes] { 0, 2, 4, 5, 7, 3, 1, -2, 6, 8, -5, 9 };
    for (int i = 0; i < maxNodes; ++i)
        p.nodes[(size_t) i].step = steps[i];
    p.wireCount = 2;
    p.wires[0].width = 0.24f;
    p.wires[1].width = 0.08f;
    p.wires[1].pitch = 12;
    placeRail (p.wires[0], true, -0.55f);
    placeRail (p.wires[1], true, 0.55f);
    return p;
}

// Beats between the strikes of the chord or the bass, and how much of that one is held.
inline double strikeBeats (const Harmony& h, Part part) { return chordBeats[(size_t) h.lasts] / strikesPerChord[(size_t) (part == Part::Bass ? h.bassStrikes : h.chordStrikes)]; }
inline double strikeHold (const Harmony& h, Part part, float stretch) { return (part == Part::Bass ? h.bassHold : h.chordHold) * std::min (1.0, std::exp2 ((double) stretch)); }

// The global controls that shape notes.
struct Settings
{
    double grid = 0.25;     // beats, 0 for off
    float strength = 1.0f;
    double length = 0.25;   // beats
    float motion = 0.0f;    // how much the speed of a hit sets the length
    int velocityMin = 30, velocityMax = 120;
    int transpose = 0;
    double speed = 1.0;     // over both axes
    bool run = false;       // keep going while the song is stopped
    bool free = false;      // the motion carries on through loops, jumps and starts
};

} // namespace fd17
