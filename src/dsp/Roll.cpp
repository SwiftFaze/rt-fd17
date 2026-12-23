#include "Roll.h"

#include "Motion.h"
#include "Rng.h"

namespace fd17
{

namespace
{
enum class Recipe { Ribbon, Swarm, Pendulum, Orbit, Cage, Sparse, Wander };
constexpr int numRecipes = 7;

float between (Rng& r, float low, float high) { return low + (high - low) * r.uniform(); }
bool oneIn (Rng& r, int n) { return r.range (1, n) == 1; }

// Speeds are places in cycleBeats: 0 is 16 bars, 6 is 2 bars, 8 a bar, 12 a beat.
void setSpeed (AxisLfo& lfo, int cycle)
{
    cycle = std::clamp (cycle, 0, (int) cycleBeats.size() - 1);
    if (lfo.sync)
        lfo.freq = freqOfCycle (cycle);
    else // the same speed at 120, in Hz
        lfo.freq = std::clamp ((float) (std::log (2.0 / cycleBeats[(size_t) cycle] / 0.01) / std::log (400.0)), 0.0f, 1.0f);
}

void rollMotion (Patch& p, Recipe recipe, Rng& r)
{
    const auto syncX = p.x.sync, syncY = p.y.sync;
    p.x = p.y = {};
    p.x.sync = syncX;
    p.y.sync = syncY;
    p.nodeCount = r.range (5, 10);
    p.x.amp = between (r, 0.75f, 1.0f);
    p.y.amp = between (r, 0.65f, 1.0f);
    auto speedX = r.range (4, 8), speedY = r.range (3, 8);
    switch (recipe)
    {
        case Recipe::Ribbon:
            p.x.phase = between (r, 0.15f, 0.4f);
            p.y.phase = between (r, 0.15f, 0.45f);
            break;
        case Recipe::Swarm:
            p.nodeCount = r.range (7, maxNodes);
            p.x.phase = between (r, 0.4f, 1.0f);
            p.y.phase = between (r, 0.4f, 1.0f);
            p.x.variation = between (r, 0.25f, 0.7f);
            p.y.variation = between (r, 0.25f, 0.7f);
            break;
        case Recipe::Pendulum:
            p.x.phase = between (r, 0.1f, 0.35f);
            p.y.phase = between (r, 0.3f, 0.9f);
            p.y.amp = between (r, 0.2f, 0.5f);
            p.x.amp = between (r, 0.9f, 1.0f);
            p.x.variation = oneIn (r, 2) ? between (r, 0.15f, 0.45f) : 0.0f;
            break;
        case Recipe::Orbit:
            speedY = speedX + (oneIn (r, 2) ? 0 : r.range (-1, 1));
            p.x.phase = between (r, 0.25f, 0.55f);
            p.y.phase = p.x.phase;
            p.y.variation = p.x.variation = oneIn (r, 3) ? between (r, 0.1f, 0.3f) : 0.0f;
            break;
        case Recipe::Cage:
            p.x.wave = p.y.wave = Wave::Triangle;
            p.x.phase = between (r, 0.2f, 0.7f);
            p.y.phase = between (r, 0.2f, 0.7f);
            break;
        case Recipe::Sparse:
            p.nodeCount = r.range (1, 4);
            p.x.phase = between (r, 0.3f, 1.0f);
            p.y.phase = between (r, 0.3f, 1.0f);
            speedX = r.range (4, 7);
            speedY = r.range (2, 6);
            break;
        case Recipe::Wander:
            p.x.wave = p.y.wave = Wave::Random;
            p.x.phase = between (r, 0.2f, 0.7f);
            p.y.phase = between (r, 0.2f, 0.7f);
            break;
    }
    if (oneIn (r, 6))
        p.x.wave = p.x.wave == Wave::Sine ? Wave::Triangle : Wave::Sine;
    // Most sounds are bent out of shape a little, some a lot.
    if (oneIn (r, 5))
        (oneIn (r, 2) ? p.x : p.y).wave = Wave::Random;
    for (auto* lfo : { &p.x, &p.y })
    {
        lfo->seed = r.range (0, 9999);
        if (oneIn (r, 2))
            lfo->fm = between (r, 0.1f, oneIn (r, 3) ? 0.9f : 0.45f);
        if (oneIn (r, 3))
            lfo->am = between (r, 0.2f, 0.7f);
    }
    setSpeed (p.x, speedX);
    setSpeed (p.y, speedY);
}

// A wire through a point at an angle, 0 being upright, either end loud.
Wire makeWire (Rng& r, float x, float y, float angle, float length)
{
    constexpr float edge = 0.96f;
    const auto dx = std::sin (angle) * length * 0.5f, dy = std::cos (angle) * length * 0.5f;
    Wire w;
    w.softX = std::clamp (x - dx, -edge, edge);
    w.softY = std::clamp (y - dy, -edge, edge);
    w.loudX = std::clamp (x + dx, -edge, edge);
    w.loudY = std::clamp (y + dy, -edge, edge);
    if (w.length() < 0.3f) // squashed into a corner
    {
        w.softX = w.loudX = std::clamp (x, -edge, edge);
        w.softY = -0.4f;
        w.loudY = 0.4f;
    }
    if (oneIn (r, 4))
    {
        std::swap (w.softX, w.loudX);
        std::swap (w.softY, w.loudY);
    }
    const int pitches[] { 0, 0, 0, 0, 0, 12, 12, -12, 7, 7, 5, 3, -5, 24 };
    w.pitch = pitches[r.range (0, 13)];
    w.chance = oneIn (r, 4) ? between (r, 0.35f, 0.9f) : 1.0f;
    w.stretch = oneIn (r, 3) ? (float) r.range (-4, 4) * 0.5f : 0.0f;
    w.direction = oneIn (r, 4) ? (oneIn (r, 2) ? Direction::Forward : Direction::Backward) : Direction::Both;
    return w;
}

void rollWires (Patch& p, Recipe recipe, Rng& r)
{
    constexpr float pi = 3.14159265f;
    p.wireCount = 0;
    const auto add = [&] (float x, float y, float angle, float length)
    {
        if (p.wireCount < maxWires)
            p.wires[(size_t) p.wireCount++] = makeWire (r, x, y, angle, length);
    };
    switch (recipe)
    {
        case Recipe::Ribbon:
            for (int i = 0, n = r.range (2, 3); i < n; ++i)
                add (-0.65f + 1.3f * ((float) i + 0.5f * r.uniform()) / (float) n + 0.1f, r.bipolar() * 0.15f, r.bipolar() * 0.35f, between (r, 1.2f, 1.9f));
            break;
        case Recipe::Swarm:
        case Recipe::Wander:
            for (int i = 0, n = r.range (4, 6); i < n; ++i)
                add (r.bipolar() * 0.75f, r.bipolar() * 0.75f, r.uniform() * pi, between (r, 0.4f, 0.8f));
            break;
        case Recipe::Pendulum:
        {
            const auto fromX = oneIn (r, 2) ? -0.2f : 0.2f;
            for (int i = 0, n = r.range (3, 5); i < n; ++i)
                add (fromX + ((float) i / (float) (n - 1) - 0.5f) * 1.3f, 0.0f, ((float) i / (float) (n - 1) - 0.5f) * between (r, 0.6f, 1.2f), between (r, 1.0f, 1.7f));
            break;
        }
        case Recipe::Orbit:
        {
            const auto turn = r.uniform() * pi;
            for (int i = 0, n = r.range (2, 4); i < n; ++i) // spokes round the middle
            {
                const auto a = turn + (float) i * 2.0f * pi / (float) n;
                add (std::sin (a) * 0.55f, std::cos (a) * 0.55f, a, between (r, 0.6f, 0.9f));
            }
            break;
        }
        case Recipe::Cage:
        {
            const auto w = between (r, 0.35f, 0.7f), h = between (r, 0.35f, 0.7f);
            add (-w, 0.0f, 0.0f, 2.0f * h);
            add (w, 0.0f, 0.0f, 2.0f * h);
            add (0.0f, h, pi * 0.5f, 2.0f * w);
            add (0.0f, -h, pi * 0.5f, 2.0f * w);
            break;
        }
        case Recipe::Sparse:
            for (int i = 0, n = r.range (1, 2); i < n; ++i)
            {
                add (r.bipolar() * 0.5f, 0.0f, r.bipolar() * 0.6f, between (r, 1.4f, 1.9f));
                p.wires[(size_t) p.wireCount - 1].chance = between (r, 0.4f, 0.85f);
            }
            break;
    }
}

void rollPitches (Patch& p, Rng& r)
{
    const auto count = scales[(size_t) p.scale].count, highest = highestStep (p.scale);
    const auto shape = r.range (0, 5);
    const auto start = r.range (-count, count / 2), stride = r.range (1, 3);
    const int homes[] { start, start + r.range (3, count + 2) };
    for (int i = 0; i < maxNodes; ++i)
    {
        int step = 0;
        switch (shape)
        {
            case 0: step = start + i * stride; break;                                   // rising
            case 1: step = start + count + 2 - i * stride; break;                       // falling
            case 2: step = start + std::abs (i - 5) * stride; break;                    // a V
            case 3: step = homes[i % 2] + r.range (-1, 2); break;                       // two clusters
            case 4: step = r.range (-highest, highest); break;                          // leaps
            default: step = start + (i % 3) * 2 + (i / 3) * count; break;               // a chord up the octaves
        }
        while (step > highest)
            step -= count;
        while (step < -highest)
            step += count;
        p.nodes[(size_t) i].step = step;
        p.nodes[(size_t) i].muted = false;
    }
}

// Brings a sound towards wanted times as many notes. Speed first, then wires and nodes.
void adjust (Patch& p, const Locks& locks, float wanted, Rng& r)
{
    wanted = std::clamp (wanted, 0.02f, 16.0f);
    if (! locks[Section::Motion])
    {
        auto reached = 1.0f;
        for (auto* lfo : { &p.x, &p.y })
        {
            const auto before = lfo->sync ? 1.0 / cycleBeats[(size_t) cycleIndex (lfo->freq)] : freeHz (lfo->freq);
            if (lfo->sync)
            {
                int best = 0;
                for (int c = 0; c < (int) cycleBeats.size(); ++c)
                    if (std::abs (std::log (1.0 / cycleBeats[(size_t) c] / (before * wanted))) < std::abs (std::log (1.0 / cycleBeats[(size_t) best] / (before * wanted))))
                        best = c;
                lfo->freq = freqOfCycle (best);
            }
            else
                lfo->freq = std::clamp (lfo->freq + (float) (std::log ((double) wanted) / std::log (400.0)), 0.0f, 1.0f);
            const auto after = lfo->sync ? 1.0 / cycleBeats[(size_t) cycleIndex (lfo->freq)] : freeHz (lfo->freq);
            reached *= std::sqrt ((float) (after / before));
        }
        wanted /= reached;
        if (wanted > 1.3f && p.nodeCount < maxNodes)
        {
            const auto n = std::min (maxNodes, (int) std::ceil ((float) p.nodeCount * wanted));
            wanted *= (float) p.nodeCount / (float) n;
            p.nodeCount = n;
        }
    }
    if (locks[Section::Wires])
        return;
    if (wanted > 1.3f)
    {
        for (int w = 0; w < p.wireCount; ++w)
        {
            p.wires[(size_t) w].chance = 1.0f;
            p.wires[(size_t) w].direction = Direction::Both;
        }
        for (int n = std::min (maxWires, (int) std::ceil ((float) std::max (1, p.wireCount) * wanted)); p.wireCount < n;)
            p.wires[(size_t) p.wireCount++] = makeWire (r, r.bipolar() * 0.6f, r.bipolar() * 0.3f, r.bipolar() * 0.8f, between (r, 1.0f, 1.8f));
    }
    else if (wanted < 0.75f)
    {
        while (p.wireCount > 1 && wanted < 0.6f)
        {
            wanted *= (float) p.wireCount / (float) (p.wireCount - 1);
            --p.wireCount;
        }
        for (int w = 0; w < p.wireCount; ++w)
            p.wires[(size_t) w].chance = std::max (0.1f, p.wires[(size_t) w].chance * std::min (1.0f, wanted));
    }
}

constexpr int countBars = 8, countSteps = countBars * 4 * 12; // twelve looks a beat

// A node's whole way along one axis. Whole cycles are taken off by going through an int, and
// both shapes are plain sums, so the compiler can work out many at once.
void walk (std::array<float, countSteps + 1>& out, Wave wave, float amp, double rate, double from)
{
    from -= std::floor (from);
    const auto step = (float) rate, start = (float) from;
    if (wave == Wave::Sine)
        for (int i = 0; i <= countSteps; ++i)
        {
            auto t = start + step * (float) i;
            t -= (float) (int) t;                     // 0 to 1
            const auto u = 2.0f * t - 1.0f;           // two parabolas, bent a little, are within 0.1% of a sine
            const auto a = -4.0f * u * (1.0f - std::abs (u));
            out[(size_t) i] = amp * (0.775f * a + 0.225f * a * std::abs (a));
        }
    else
        for (int i = 0; i <= countSteps; ++i)
        {
            auto t = start + 0.25f + step * (float) i;
            t -= (float) (int) t;
            out[(size_t) i] = amp * (1.0f - std::abs (4.0f * t - 2.0f));
        }
}

// The same for one bent by chance. One thing at a time, over the whole way.
void walk (std::array<float, countSteps + 1>& out, const Swing& swing, double rate, double from)
{
    const auto& lfo = swing.lfo;
    if (swing.isPlain())
        return walk (out, lfo.wave, lfo.amp, rate, from);
    constexpr auto count = countSteps + 1;
    std::array<float, count> cycles, bent;
    const auto start = (float) from, step = (float) rate, fm = lfo.fm, am = lfo.am, amp = lfo.amp;
    for (int i = 0; i < count; ++i)
        cycles[(size_t) i] = start + step * (float) i;
    bent = cycles;
    if (fm > 0.0f)
        for (int i = 0; i < count; ++i)
            bent[(size_t) i] += fm * Drift::at (cycles[(size_t) i], swing.speeds);
    if (lfo.wave == Wave::Random)
        for (int i = 0; i < count; ++i)
            out[(size_t) i] = amp * Drift::at (bent[(size_t) i] * 2.0f, swing.path);
    else
    {
        const auto isSine = lfo.wave == Wave::Sine;
        for (int i = 0; i < count; ++i) // FM can take it back by a cycle, so start two on
        {
            auto t = bent[(size_t) i] + (isSine ? 2.0f : 2.25f);
            t -= (float) (int) t;
            const auto u = 2.0f * t - 1.0f, a = -4.0f * u * (1.0f - std::abs (u));
            out[(size_t) i] = amp * (isSine ? 0.775f * a + 0.225f * a * std::abs (a) : 1.0f - std::abs (4.0f * t - 2.0f));
        }
    }
    if (am > 0.0f)
        for (int i = 0; i < count; ++i)
            out[(size_t) i] *= 1.0f - am * (0.5f + 0.5f * Drift::at (cycles[(size_t) i], swing.swings));
}
}

float notesPerBar (const Patch& p)
{
    std::array<float, countSteps + 1> x, y, side;
    auto total = 0.0f;
    for (int n = 0; n < p.nodeCount; ++n)
    {
        if (p.nodes[(size_t) n].muted)
            continue;
        walk (x, Swing (p.x, 0, n), nodeRate (p.x, n, 1.0, 120.0) / 12.0, n * phaseCycles (p.x.phase));
        walk (y, Swing (p.y, 1, n), nodeRate (p.y, n, 1.0, 120.0) / 12.0, n * phaseCycles (p.y.phase) + 0.25);
        for (int w = 0; w < p.wireCount; ++w)
        {
            const auto& wire = p.wires[(size_t) w];
            const auto dx = wire.loudX - wire.softX, dy = wire.loudY - wire.softY;
            const auto offset = dy * wire.softX - dx * wire.softY;
            for (int i = 0; i <= countSteps; ++i)
                side[(size_t) i] = dx * y[(size_t) i] - dy * x[(size_t) i] + offset;

            // Most stretches of eight looks don't cross: their sides all have one sign.
            for (int block = 0; block < countSteps; block += 8)
            {
                auto low = side[(size_t) block], high = low;
                for (int i = 1; i <= 8; ++i)
                {
                    low = std::min (low, side[(size_t) (block + i)]);
                    high = std::max (high, side[(size_t) (block + i)]);
                }
                if (low >= 0.0f || high < 0.0f)
                    continue;
                for (int i = block; i < block + 8; ++i)
                {
                    const auto before = side[(size_t) i], after = side[(size_t) i + 1];
                    const auto forward = before < 0.0f;
                    if (forward == (after < 0.0f) || (wire.direction != Direction::Both && forward != (wire.direction == Direction::Forward)))
                        continue;
                    const auto t = before / (before - after);
                    const auto px = x[(size_t) i] + t * (x[(size_t) i + 1] - x[(size_t) i]) - wire.softX;
                    const auto py = y[(size_t) i] + t * (y[(size_t) i + 1] - y[(size_t) i]) - wire.softY;
                    const auto along = px * dx + py * dy;
                    if (along >= 0.0f && along <= dx * dx + dy * dy)
                        total += wire.chance;
                }
            }
        }
    }
    return total / (float) countBars;
}

Patch makeRoll (int number, const Patch& base, const Locks& locks, const Density& density)
{
    const auto least = (float) std::min (density.least, density.most), most = (float) std::max (density.least, density.most);
    const auto middle = std::sqrt (least * most);
    auto from = base;
    {
        Rng r (hashOf ((uint64_t) number, 1, 0x9179));
        const auto scale = r.range (0, (int) scales.size() - 2); // chromatic only by hand
        const auto root = 60 + r.range (-12, 7);
        if (! locks[Section::Scale])
            from.scale = scale;
        if (! locks[Section::Root])
            from.root = root;
    }
    auto best = from;
    auto bestMiss = 1.0e9f;
    // Two sounds, each adjusted up to three times.
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        Rng r (hashOf ((uint64_t) number, (uint64_t) attempt, 0xfd17));
        auto p = from;
        p.number = number;
        const auto recipe = (Recipe) r.range (0, numRecipes - 1);
        if (! locks[Section::Motion])
            rollMotion (p, recipe, r);
        if (! locks[Section::Wires])
            rollWires (p, oneIn (r, 4) ? (Recipe) r.range (0, numRecipes - 1) : recipe, r);
        if (! locks[Section::Pitch])
        {
            Rng pitches (hashOf ((uint64_t) number, 0, 0x9179)); // the same whatever the attempt
            rollPitches (p, pitches);
        }
        if (locks[Section::Motion] && locks[Section::Wires])
            return p; // nothing left that changes how many notes there are
        for (int tries = 0; tries < 4; ++tries)
        {
            const auto notes = notesPerBar (p);
            if (notes >= least && notes <= most)
                return p;
            const auto miss = std::abs (std::log (std::max (0.01f, notes) / middle));
            if (miss < bestMiss)
            {
                bestMiss = miss;
                best = p;
            }
            if (tries < 3)
                adjust (p, locks, middle / std::max (0.1f, notes), r);
        }
    }
    return best;
}

Patch rollSection (int number, const Patch& base, Section section, const Locks& locks, const Density& density)
{
    Locks others;
    others.on.fill (true);
    others.on[(size_t) section] = false;
    if (section == Section::Pitch)
        for (const auto s : { Section::Pitch, Section::Scale, Section::Root })
            others.on[(size_t) s] = locks[s];
    return makeRoll (number, base, others, density);
}

NoteControls rollNotes (int number)
{
    Rng r (hashOf ((uint64_t) number, 2, 0x9179));
    NoteControls c;
    const int grids[] { 3, 3, 4, 5, 5, 5, 5, 6, 7, 7 }; // mostly eighths and sixteenths
    c[NoteControl::Quantize] = (float) grids[r.range (0, 9)];
    c[NoteControl::Strength] = r.range (0, 2) == 0 ? 0.5f + 0.5f * r.uniform() : 1.0f;
    c[NoteControl::Length] = (float) r.range (1, 8);
    c[NoteControl::Motion] = r.range (0, 1) == 0 ? r.uniform() : 0.0f;
    const auto low = r.range (15, 75);
    c[NoteControl::VelocityMin] = (float) low;
    c[NoteControl::VelocityMax] = (float) r.range (std::min (120, low + 25), 127);
    return c;
}

} // namespace fd17
