#pragma once

// Where the nodes are. A position depends only on the place in the song, until a speed is
// changed by hand, or the motion runs free: then each node carries on from where it was.

#include "Patch.h"
#include "Rng.h"

#include <cstdint>

namespace fd17
{

struct Point { double x = 0.0, y = 0.0; };

// Chance as a smooth curve: from one random level to the next over each whole number, the
// same wherever it's asked from. A stream is a place to start in the one list of levels.
class Drift
{
public:
    static uint32_t stream (int seed, int axis, int which) { return (uint32_t) hashOf ((uint64_t) seed, (uint64_t) axis, (uint64_t) which); }

    template <typename Number>
    static Number at (Number place, uint32_t stream) // -1 to 1
    {
        const auto cut = (int) place; // much quicker than floor
        const auto whole = cut - (place < (Number) cut ? 1 : 0);
        const auto t = place - (Number) whole;
        const auto i = (uint32_t) whole + stream;
        const auto a = (Number) levels[i % size], b = (Number) levels[(i + 1) % size];
        return a + (b - a) * t * t * ((Number) 3 - (Number) 2 * t);
    }

private:
    static constexpr uint32_t size = 1024;
    static std::array<float, size> makeLevels()
    {
        std::array<float, size> all;
        Rng rng (0xd21f7);
        for (auto& level : all)
        {
            const auto v = rng.bipolar(); // leaning outwards, so nodes reach the edges
            level = (v < 0.0f ? -1.0f : 1.0f) * std::pow (std::abs (v), 0.6f);
        }
        return all;
    }
    inline static const std::array<float, size> levels = makeLevels();
};

// -1 to 1. Both of these start at zero and peak at a quarter.
inline double waveAt (Wave wave, double cycles)
{
    const auto t = cycles - std::floor (cycles);
    if (wave == Wave::Sine)
        return std::sin (6.283185307179586 * t);
    return t < 0.25 ? 4.0 * t : t < 0.75 ? 2.0 - 4.0 * t : 4.0 * t - 4.0;
}

// One node's swing along one axis. The random wave is one path that all nodes follow, as
// they do the others. FM and AM differ from node to node, which pulls the ribbon apart, but
// a bunch shares them and stays together.
struct Swing
{
    Swing (const AxisLfo& l, int axis, int group, float howFar = 1.0f)
        : lfo (l), amp (l.amp * howFar), path (Drift::stream (l.seed, axis, l.ownPaths ? 300 + group : 0)), speeds (Drift::stream (l.seed, axis, 100 + group)), swings (Drift::stream (l.seed, axis, 200 + group)) {}

    bool isPlain() const { return lfo.wave != Wave::Random && lfo.fm <= 0.0f && lfo.am <= 0.0f; }

    // Fully up, a node goes from backwards at twice the speed to forwards at four times. It
    // never strays more than a cycle, so it stays near the song.
    template <typename Number, typename Shape>
    Number at (Number cycles, Shape&& shape) const
    {
        const auto bent = lfo.fm > 0.0f ? cycles + (Number) lfo.fm * Drift::at (cycles, speeds) : cycles;
        const auto v = lfo.wave == Wave::Random ? Drift::at (bent * (Number) 2, path) : shape (bent);
        const auto less = lfo.am > 0.0f ? (Number) lfo.am * ((Number) 0.5 + (Number) 0.5 * Drift::at (cycles, swings)) : (Number) 0;
        return (Number) amp * v * ((Number) 1 - less);
    }
    double at (double cycles) const { return at (cycles, [this] (double c) { return waveAt (lfo.wave, c); }); }

    const AxisLfo& lfo;
    float amp;
    uint32_t path, speeds, swings;
};

// The field turned clockwise by part of a turn, shrunk just enough that nothing leaves it.
struct Turn
{
    explicit Turn (double turns)
    {
        const auto angle = 6.283185307179586 * (turns - std::floor (turns));
        const auto c = std::cos (angle), s = std::sin (angle), fit = 1.0 / (std::abs (c) + std::abs (s));
        along = c * fit;
        across = s * fit;
    }
    Point operator() (Point p) const { return { p.x * along + p.y * across, p.y * along - p.x * across }; }
    double along, across;
};

// Cycles a beat for one node. Capped, so a node never outruns the ticks it's looked at on.
inline double nodeRate (const AxisLfo& lfo, int group, double speed, double bpm)
{
    const auto base = lfo.sync ? 1.0 / cycleBeats[(size_t) cycleIndex (lfo.freq)] : freeHz (lfo.freq) * 60.0 / bpm;
    return std::min (16.0, base * speed * (1.0 + group * variationRatio (lfo.variation)));
}

class Motion
{
public:
    // Lines the nodes up with the song again.
    void restart (const Patch& p, double speed, double bpm)
    {
        offset = {};
        rates = ratesOf (p, speed, bpm);
        turned = 0.0;
        turning = turnsPerBeat (p.spin) * speed;
    }

    // The song went from one place to another, and the nodes stay where they are.
    void carry (double from, double to)
    {
        for (size_t axis = 0; axis < 2; ++axis)
            for (size_t i = 0; i < maxNodes; ++i)
                offset[axis][i] += (from - to) * rates[axis][i];
        turned += (from - to) * turning;
    }

    // Call before asking for positions. If a speed changed since last time, every node
    // stays where it is at this beat and goes on from there.
    void update (const Patch& p, double speed, double bpm, double beat)
    {
        const auto now = ratesOf (p, speed, bpm);
        for (size_t axis = 0; axis < 2; ++axis)
            for (size_t i = 0; i < maxNodes; ++i)
                if (now[axis][i] != rates[axis][i])
                    offset[axis][i] += (beat - p.lag ((int) i)) * (rates[axis][i] - now[axis][i]);
        rates = now;
        const auto turningNow = turnsPerBeat (p.spin) * speed;
        turned += beat * (turning - turningNow);
        turning = turningNow;
    }

    double quickest (int node) const { return std::max ({ rates[0][(size_t) node], rates[1][(size_t) node], std::abs (turning) }); } // cycles a beat

    Point at (const Patch& p, int node, double beat) const
    {
        const auto i = (size_t) node;
        const auto group = p.groupOf (node);
        const auto reach = p.reach (node);
        beat -= p.lag (node); // a bunch follows its first along the same way
        const Point at { Swing (p.x, 0, group, reach).at (beat * rates[0][i] + group * phaseCycles (p.x.phase) + offset[0][i]),
                         Swing (p.y, 1, group, reach).at (beat * rates[1][i] + group * phaseCycles (p.y.phase) + 0.25 + offset[1][i]) };
        return turning == 0.0 && turned == 0.0 ? at : Turn (beat * turning + turned) (at);
    }

private:
    using PerNode = std::array<std::array<double, maxNodes>, 2>;
    static PerNode ratesOf (const Patch& p, double speed, double bpm)
    {
        PerNode r;
        for (int i = 0; i < maxNodes; ++i)
        {
            r[0][(size_t) i] = nodeRate (p.x, p.groupOf (i), speed, bpm);
            r[1][(size_t) i] = nodeRate (p.y, p.groupOf (i), speed, bpm);
        }
        return r;
    }

    PerNode offset {}, rates {};
    double turned = 0.0, turning = 0.0; // the spin's offset and rate
};

} // namespace fd17
