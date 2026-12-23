#pragma once

// Where the nodes are. A position depends only on the place in the song, until a speed is
// changed by hand: then each node carries on from where it was.

#include "Patch.h"

namespace fd17
{

struct Point { double x = 0.0, y = 0.0; };

// -1 to 1. A quarter cycle ahead of a plain sine for both shapes when cycles is 0.25.
inline double waveAt (Wave wave, double cycles)
{
    const auto t = cycles - std::floor (cycles);
    if (wave == Wave::Sine)
        return std::sin (6.283185307179586 * t);
    return t < 0.25 ? 4.0 * t : t < 0.75 ? 2.0 - 4.0 * t : 4.0 * t - 4.0;
}

// Cycles a beat for one node. Capped, so a node never outruns the ticks it's looked at on.
inline double nodeRate (const AxisLfo& lfo, int node, double speed, double bpm)
{
    const auto base = lfo.sync ? 1.0 / cycleBeats[(size_t) cycleIndex (lfo.freq)] : freeHz (lfo.freq) * 60.0 / bpm;
    return std::min (16.0, base * speed * (1.0 + node * variationRatio (lfo.variation)));
}

class Motion
{
public:
    // Lines the nodes up with the song again.
    void restart (const Patch& p, double speed, double bpm)
    {
        offset = {};
        rates = ratesOf (p, speed, bpm);
    }

    // Call before asking for positions. If a speed changed since last time, every node
    // stays where it is at this beat and goes on from there.
    void update (const Patch& p, double speed, double bpm, double beat)
    {
        const auto now = ratesOf (p, speed, bpm);
        for (size_t axis = 0; axis < 2; ++axis)
            for (size_t i = 0; i < maxNodes; ++i)
                if (now[axis][i] != rates[axis][i])
                    offset[axis][i] += beat * (rates[axis][i] - now[axis][i]);
        rates = now;
    }

    Point at (const Patch& p, int node, double beat) const
    {
        const auto i = (size_t) node;
        return { p.x.amp * waveAt (p.x.wave, beat * rates[0][i] + node * phaseCycles (p.x.phase) + offset[0][i]),
                 p.y.amp * waveAt (p.y.wave, beat * rates[1][i] + node * phaseCycles (p.y.phase) + 0.25 + offset[1][i]) };
    }

private:
    using PerNode = std::array<std::array<double, maxNodes>, 2>;
    static PerNode ratesOf (const Patch& p, double speed, double bpm)
    {
        PerNode r;
        for (int i = 0; i < maxNodes; ++i)
        {
            r[0][(size_t) i] = nodeRate (p.x, i, speed, bpm);
            r[1][(size_t) i] = nodeRate (p.y, i, speed, bpm);
        }
        return r;
    }

    PerNode offset {}, rates {};
};

} // namespace fd17
