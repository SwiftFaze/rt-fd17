#include "Roll.h"

#include "Motion.h"
#include "Rng.h"

#include <utility>

namespace fd17
{

namespace
{
float between (Rng& r, float low, float high) { return low + (high - low) * r.uniform(); }
bool oneIn (Rng& r, int n) { return r.range (1, n) == 1; }
bool comesUp (Rng& r, Often often) { return often == Often::Always || (often == Often::Sometimes && oneIn (r, 2)); }

template <size_t size>
int pickAllowed (Rng& r, const std::array<bool, size>& allowed)
{
    auto left = r.range (1, std::max (1, (int) std::count (allowed.begin(), allowed.end(), true)));
    for (size_t i = 0; i < size; ++i)
        if (allowed[i] && --left == 0)
            return (int) i;
    return 0;
}

// Speeds are places in cycleBeats: 0 is 16 bars, 6 is 2 bars, 8 a bar, 12 a beat.
void setSpeed (AxisLfo& lfo, int cycle)
{
    cycle = std::clamp (cycle, 0, (int) cycleBeats.size() - 1);
    if (lfo.sync)
        lfo.freq = freqOfCycle (cycle);
    else // the same speed at 120, in Hz
        lfo.freq = std::clamp ((float) (std::log (2.0 / cycleBeats[(size_t) cycle] / 0.01) / std::log (400.0)), 0.0f, 1.0f);
}

void rollMotion (Patch& p, const RollSettings& settings, Rng& r)
{
    p.nodeCount = r.range (settings.nodes.low, settings.nodes.high);
    constexpr float bent[] { 0.25f, 0.5f, 0.8f }, furthest[] { 0.4f, 0.8f, 1.0f };
    for (auto* lfo : { &p.x, &p.y })
    {
        *lfo = AxisLfo { (Wave) pickAllowed (r, settings.waves), lfo->sync };
        lfo->phase = between (r, 0.08f, 1.0f);
        lfo->variation = oneIn (r, 2) ? between (r, 0.05f, 0.6f) : 0.0f;
        lfo->amp = between (r, 0.65f, 1.0f);
        lfo->seed = r.range (0, 9999);
        for (auto* bend : { &lfo->fm, &lfo->am })
            if (r.uniform() < bent[settings.bend])
                *bend = between (r, 0.1f, furthest[settings.bend]);
        setSpeed (*lfo, r.range (4, 9));
    }
    p.spin = comesUp (r, settings.spin) ? r.range (1, 9) * (oneIn (r, 2) ? 1 : -1) : 0;
    p.bunch = comesUp (r, settings.bunches) ? r.range (3, 5) : 1;
    p.solo = r.range (1, 3);
    p.loose = between (r, 0.1f, 0.6f);
}

// Puts back what Random may not change.
void keepMotion (Patch& p, const Patch& base, const RollSettings& settings)
{
    for (const auto axis : { &Patch::x, &Patch::y })
    {
        auto& lfo = p.*axis;
        const auto& was = base.*axis;
        const auto keep = [&] (Item item, auto AxisLfo::*what) { if (! settings[item]) lfo.*what = was.*what; };
        keep (Item::Wave, &AxisLfo::wave);
        keep (Item::Freq, &AxisLfo::freq);
        keep (Item::Phase, &AxisLfo::phase);
        keep (Item::Vary, &AxisLfo::variation);
        keep (Item::Amp, &AxisLfo::amp);
        keep (Item::Surge, &AxisLfo::fm);
        keep (Item::Swell, &AxisLfo::am);
        if (! settings[Item::Wave] && ! settings[Item::Surge] && ! settings[Item::Swell])
        {
            lfo.seed = was.seed;
            lfo.ownPaths = was.ownPaths;
        }
    }
    if (! settings[Item::Spin])
        p.spin = base.spin;
    if (! settings[Item::NodeCount])
        p.nodeCount = base.nodeCount;
    if (! settings[Item::Bunch])
        p.bunch = base.bunch;
    if (! settings[Item::Solo])
        p.solo = base.solo;
    if (! settings[Item::Loose])
        p.loose = base.loose;
}

// A wire that wasn't there before has nothing to keep, so it gets what a plain one has.
void keepWire (Wire& w, const Patch& base, int index, const RollSettings& settings)
{
    const auto isNew = index >= base.wireCount;
    const Wire was = isNew ? Wire {} : base.wires[(size_t) index];
    if (! settings[Item::Place] && ! isNew)
    {
        w.softX = was.softX;
        w.softY = was.softY;
        w.loudX = was.loudX;
        w.loudY = was.loudY;
    }
    const auto keep = [&] (Item item, auto Wire::*what) { if (! settings[item]) w.*what = was.*what; };
    keep (Item::RailWidth, &Wire::width);
    if (w.isRail() && settings[Item::Place])
        placeRail (w, w.isUpright(), w.middle()); // with room for the width it kept
    else if (w.isRail() && settings[Item::RailWidth])
        w.width = std::min (w.width, 2.0f - 2.0f * std::abs (w.middle())); // no wider than fits there
    keep (Item::Parts, &Wire::part);
    keep (Item::WirePitch, &Wire::pitch);
    keep (Item::Chance, &Wire::chance);
    keep (Item::WireLength, &Wire::stretch);
    keep (Item::WireDirection, &Wire::direction);
}

// A rail anywhere, clear of those that lie the same way if there's room. It mostly lies like
// the first: rails that all cross each other are hard to read and to move.
Wire anyRail (const Patch& p, Rng& r, float width, float furthest)
{
    Wire w;
    w.width = width;
    const auto upright = p.wireCount == 0 ? oneIn (r, 2) : p.wires[0].isUpright() != (r.uniform() < 0.22f);
    for (int tries = 0; tries < 8; ++tries)
    {
        placeRail (w, upright, r.bipolar() * furthest);
        if (std::none_of (p.wires.begin(), p.wires.begin() + p.wireCount, [&w] (const Wire& o)
            {
                return o.isRail() && o.isUpright() == w.isUpright() && std::abs (o.middle() - w.middle()) < o.half() + w.half() + 0.08f;
            }))
            break;
    }
    return w;
}

// Thin ones for short notes and wide ones for long, and now and then a plain line.
float anyWidth (Rng& r, int setting)
{
    if (setting == 2)
        return between (r, 0.3f, widestRail);
    if (r.uniform() < (setting == 0 ? 0.4f : 0.2f))
        return 0.0f;
    const auto u = r.uniform();
    return setting == 0 ? 0.04f + 0.14f * u : 0.04f + 0.6f * u * u;
}

Wire melodyRail (const Patch& p, Rng& r, const RollSettings& settings)
{
    auto w = anyRail (p, r, anyWidth (r, settings.railWidth), 0.85f);
    w.pitch = oneIn (r, 2) ? r.range (-5, 12) : 0;
    w.chance = oneIn (r, 4) ? between (r, 0.35f, 0.95f) : 1.0f;
    w.stretch = oneIn (r, 3) ? between (r, -2.0f, 2.0f) : 0.0f;
    w.direction = oneIn (r, 4) ? (oneIn (r, 2) ? Direction::Forward : Direction::Backward) : Direction::Both;
    return w;
}

// Near the middle, where the nodes keep passing: a chord or bass rail that's never hit is a
// hole in the music.
Wire backingRail (const Patch& p, Rng& r, Part part)
{
    auto w = anyRail (p, r, between (r, 0.1f, 0.4f), 0.4f);
    w.part = part;
    return w;
}

bool hasBacking (const Patch& p) { return p.has (Part::Chord) || p.has (Part::Bass); }

void rollWires (Patch& p, const Patch& base, const RollSettings& settings, Rng& r)
{
    p.wireCount = 0;
    const auto rolled = r.range (settings.wires.low, settings.wires.high);
    const auto total = settings[Item::WireCount] ? rolled : base.wireCount;
    const auto hasRoom = [&] { return settings[Item::WireCount] || p.wireCount + 1 < total; }; // and one for the melody
    if (comesUp (r, settings.bass) && hasRoom())
        p.wires[(size_t) p.wireCount++] = backingRail (p, r, Part::Bass);
    if (comesUp (r, settings.chords) && hasRoom())
        p.wires[(size_t) p.wireCount++] = backingRail (p, r, Part::Chord);
    while (p.wireCount < total || (settings[Item::WireCount] && ! p.has (Part::Melody)))
        p.wires[(size_t) p.wireCount++] = melodyRail (p, r, settings);
    for (int i = 0; i < p.wireCount; ++i)
        keepWire (p.wires[(size_t) i], base, i, settings);
}

// A node on its own gets any note in the range, or in its upper half when there are bunches
// below it. One that's taken is drawn again, a few times, so they don't pile up. A bunch is
// a chord from the bottom up: a low note, then the rest from around the root, in steps too
// wide to clash. Close chords further down are mud.
void rollPitches (Patch& p, const RollSettings& settings, Rng& r)
{
    const auto count = scales[(size_t) p.scale].count;
    const auto lowest = settings.octaves.low * count, highest = settings.octaves.high * count;
    const auto narrowest = count >= 12 ? 3 : count >= 7 ? 2 : 1, widest = count >= 12 ? 5 : count >= 7 ? 4 : 3;
    int before = 0;
    for (int i = 0; i < maxNodes; ++i)
    {
        int step = 0;
        if (p.isSolo (i))
            for (int tries = 0; tries < 4; ++tries)
            {
                step = r.range (p.bunch > 1 ? (lowest + highest) / 2 : lowest, highest);
                if (std::none_of (p.nodes.begin(), p.nodes.begin() + i, [step] (const Node& n) { return n.step == step; }))
                    break;
            }
        else if (p.behind (i) == 0)
            step = r.range (lowest, std::min (highest, lowest + count));
        else
        {
            step = before + r.range (narrowest, widest);
            if (p.behind (i) == 1)
                step = std::max (step, r.range (-count / 2, count / 3));
        }
        while (step > highest)
            step -= count;
        p.nodes[(size_t) i] = { step, false };
        before = step;
    }
}

void keepPitches (Patch& p, const Patch& base, const RollSettings& settings)
{
    for (size_t i = 0; i < maxNodes; ++i)
    {
        if (! settings[Item::NodePitch])
            p.nodes[i].step = base.nodes[i].step;
        if (! settings[Item::Mutes])
            p.nodes[i].muted = base.nodes[i].muted;
    }
}

void rollChords (Patch& p, const RollSettings& settings, Rng& r)
{
    auto& h = p.harmony;
    const auto was = h;
    h = {};
    const auto count = scales[(size_t) p.scale].count;
    h.count = r.range (2, maxChords);
    for (int i = 0; i < maxChords; ++i) // any chord, but never the same twice running
        h.degrees[(size_t) i] = i == 0 ? r.range (0, count - 1) : (h.degrees[(size_t) i - 1] + r.range (1, count - 1)) % count;
    if (h.degrees[(size_t) h.count - 1] == h.degrees[0] && h.count > 2)
        --h.count; // nor where it comes round
    h.lasts = pickAllowed (r, settings.lasts);
    h.voices = r.range (settings.voices.low, settings.voices.high);
    h.open = oneIn (r, 2);
    h.chordStrikes = oneIn (r, 4) ? 1 : 0;
    h.bassStrikes = oneIn (r, 3) ? r.range (1, 2) : 0;
    h.chordHold = between (r, 0.75f, 1.0f);
    h.bassHold = between (r, 0.6f, 1.0f);
    const auto lift = oneIn (r, 6) ? 2 : 1;
    const auto follow = between (r, 0.3f, 0.9f);
    if (hasBacking (p) || p.bunch > 1) // with nothing under it, the melody is left as it is
    {
        h.lift = lift;
        h.follow = follow;
    }
    const auto fromNodes = oneIn (r, 2);
    h.fromNodes = settings.source == 0 || (settings.source == 1 && fromNodes);
    const auto keep = [&] (Item item, auto Harmony::*what) { if (! settings[item]) h.*what = was.*what; };
    keep (Item::Source, &Harmony::fromNodes);
    keep (Item::Progression, &Harmony::degrees);
    keep (Item::ChordCount, &Harmony::count);
    keep (Item::Lasts, &Harmony::lasts);
    keep (Item::Voices, &Harmony::voices);
    keep (Item::Spread, &Harmony::open);
    keep (Item::ChordStrikes, &Harmony::chordStrikes);
    keep (Item::ChordHold, &Harmony::chordHold);
    keep (Item::BassStrikes, &Harmony::bassStrikes);
    keep (Item::BassHold, &Harmony::bassHold);
    keep (Item::Lift, &Harmony::lift);
    keep (Item::Follow, &Harmony::follow);
}

// Brings a sound towards wanted times as many notes. More come from speed first, then nodes
// and rails. Fewer come from fewer rails, played from one side, and then fewer nodes: the
// nodes only slow down to a crawl when nothing else is left.
void adjust (Patch& p, const Patch& base, const Locks& locks, const RollSettings& settings, float wanted, bool isLast, Rng& r)
{
    wanted = std::clamp (wanted, 0.02f, 16.0f);
    // Only the melody's rails.
    const auto isMelody = [&p] (int w) { return p.wires[(size_t) w].part == Part::Melody; };
    auto melody = (int) std::count_if (p.wires.begin(), p.wires.begin() + p.wireCount, [] (const Wire& w) { return w.part == Part::Melody; });
    if (! locks[Section::Wires] && melody > 0)
    {
        while (settings[Item::WireCount] && melody > 1 && p.wireCount > settings.wires.low && wanted < 0.7f)
        {
            auto last = p.wireCount - 1;
            while (! isMelody (last))
                --last;
            std::copy (p.wires.begin() + last + 1, p.wires.begin() + p.wireCount, p.wires.begin() + last);
            wanted *= (float) melody / (float) (melody - 1);
            --melody;
            --p.wireCount;
        }
        for (int w = 0; w < p.wireCount && settings[Item::WireDirection] && wanted < 0.7f; ++w)
            if (isMelody (w) && p.wires[(size_t) w].direction == Direction::Both)
            {
                p.wires[(size_t) w].direction = oneIn (r, 2) ? Direction::Forward : Direction::Backward;
                wanted *= 1.0f + 1.0f / (float) melody;
            }
    }
    if (! locks[Section::Motion])
    {
        constexpr double slowest = 12.0; // beats a cycle
        const auto canCrawl = isLast || locks[Section::Wires];
        auto reached = 1.0f;
        for (auto* lfo : { &p.x, &p.y })
        {
            if (! settings[Item::Freq])
                break;
            const auto rate = [lfo] { return lfo->sync ? 1.0 / cycleBeats[(size_t) cycleIndex (lfo->freq)] : freeHz (lfo->freq) * 0.5; }; // at 120
            const auto before = rate();
            const auto after = canCrawl ? before * wanted : std::max (before * wanted, std::min (before, 1.0 / slowest));
            if (lfo->sync)
            {
                int best = 0;
                for (int c = 0; c < (int) cycleBeats.size(); ++c)
                    if (std::abs (std::log (1.0 / cycleBeats[(size_t) c] / after)) < std::abs (std::log (1.0 / cycleBeats[(size_t) best] / after)))
                        best = c;
                lfo->freq = freqOfCycle (best);
            }
            else
                lfo->freq = std::clamp (lfo->freq + (float) (std::log (after / before) / std::log (400.0)), 0.0f, 1.0f);
            reached *= std::sqrt ((float) (rate() / before));
        }
        wanted /= reached;
        if (settings[Item::NodeCount] && ((wanted > 1.3f && p.nodeCount < settings.nodes.high) || (wanted < 0.7f && p.nodeCount > settings.nodes.low)))
        {
            const auto n = std::clamp ((int) std::ceil ((float) p.nodeCount * wanted), settings.nodes.low, settings.nodes.high);
            wanted *= (float) p.nodeCount / (float) n;
            p.nodeCount = n;
        }
    }
    if (locks[Section::Wires])
        return;
    if (wanted > 1.3f)
    {
        for (int w = 0; w < p.wireCount; ++w)
            if (isMelody (w))
            {
                if (settings[Item::Chance])
                    p.wires[(size_t) w].chance = 1.0f;
                if (settings[Item::WireDirection])
                    p.wires[(size_t) w].direction = Direction::Both;
            }
        const auto most = settings[Item::WireCount] ? std::max (p.wireCount, settings.wires.high) : p.wireCount;
        for (int n = std::min (most, p.wireCount - melody + (int) std::ceil ((float) std::max (1, melody) * wanted)); p.wireCount < n;)
        {
            auto w = anyRail (p, r, anyWidth (r, settings.railWidth), 0.6f);
            w.pitch = oneIn (r, 2) ? r.range (-5, 12) : 0;
            keepWire (w, base, p.wireCount, settings);
            p.wires[(size_t) p.wireCount++] = w;
        }
    }
    else if (wanted < 0.75f)
        for (int w = 0; w < p.wireCount; ++w)
            if (isMelody (w) && settings[Item::Chance])
                p.wires[(size_t) w].chance = std::max (0.1f, p.wires[(size_t) w].chance * std::min (1.0f, wanted));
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
        return walk (out, lfo.wave, swing.amp, rate, from);
    constexpr auto count = countSteps + 1;
    std::array<float, count> cycles, bent;
    const auto start = (float) from, step = (float) rate, fm = lfo.fm, am = lfo.am, amp = swing.amp;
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
    std::array<float, countSteps + 1> x, y, side, along, across;
    auto total = 0.0f;
    const auto anyMelody = p.has (Part::Melody);
    if (p.spin != 0)
        for (int i = 0; i <= countSteps; ++i)
        {
            const Turn turn (turnsPerBeat (p.spin) * i / 12.0);
            along[(size_t) i] = (float) turn.along;
            across[(size_t) i] = (float) turn.across;
        }
    for (int n = 0; n < p.nodeCount; ++n)
    {
        if (p.nodes[(size_t) n].muted)
            continue;
        const auto group = p.groupOf (n);
        const auto rateX = nodeRate (p.x, group, 1.0, 120.0), rateY = nodeRate (p.y, group, 1.0, 120.0);
        const auto reach = p.reach (n);
        const auto lag = p.lag (n);
        walk (x, Swing (p.x, 0, group, reach), rateX / 12.0, group * phaseCycles (p.x.phase) - lag * rateX);
        walk (y, Swing (p.y, 1, group, reach), rateY / 12.0, group * phaseCycles (p.y.phase) + 0.25 - lag * rateY);
        if (p.spin != 0)
            for (int i = 0; i <= countSteps; ++i)
            {
                const auto fromX = x[(size_t) i], fromY = y[(size_t) i];
                x[(size_t) i] = fromX * along[(size_t) i] + fromY * across[(size_t) i];
                y[(size_t) i] = fromY * along[(size_t) i] - fromX * across[(size_t) i];
            }
        for (int w = 0; w < p.wireCount; ++w)
        {
            const auto& wire = p.wires[(size_t) w];
            if (anyMelody && wire.part != Part::Melody)
                continue;
            const auto dx = wire.loudX - wire.softX, dy = wire.loudY - wire.softY;
            const auto offset = dy * wire.softX - dx * wire.softY;
            const auto edge = wire.half() * std::sqrt (dx * dx + dy * dy); // a rail is hit where it's entered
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
                if ((low >= -edge || high < -edge) && (low >= edge || high < edge))
                    continue;
                for (int i = block; i < block + 8; ++i)
                {
                    const auto forward = side[(size_t) i + 1] > side[(size_t) i];
                    const auto from = forward ? edge : -edge;
                    const auto before = side[(size_t) i] + from, after = side[(size_t) i + 1] + from;
                    if ((before < 0.0f) == (after < 0.0f) || (wire.direction != Direction::Both && forward != (wire.direction == Direction::Forward)))
                        continue;
                    const auto t = before / (before - after);
                    const auto px = x[(size_t) i] + t * (x[(size_t) i + 1] - x[(size_t) i]) - wire.softX;
                    const auto py = y[(size_t) i] + t * (y[(size_t) i + 1] - y[(size_t) i]) - wire.softY;
                    const auto place = px * dx + py * dy;
                    if (place >= 0.0f && place <= dx * dx + dy * dy)
                        total += wire.chance;
                }
            }
        }
    }
    return total / (float) countBars;
}

RollSettings tidied (RollSettings s)
{
    const auto tidy = [] (RollSettings::Range& r, int lowest, int highest, int apart)
    {
        r.low = std::clamp (r.low, lowest, highest - apart);
        r.high = std::clamp (r.high, r.low + apart, highest);
    };
    tidy (s.nodes, 1, maxNodes, 0);
    tidy (s.wires, 1, maxWires, 0);
    tidy (s.octaves, -octavesEitherWay, octavesEitherWay, 1);
    tidy (s.voices, fewestVoices, mostVoices, 0);
    s.bend = std::clamp (s.bend, 0, 2);
    s.railWidth = std::clamp (s.railWidth, 0, 2);
    s.source = std::clamp (s.source, 0, 2);
    for (auto* o : { &s.spin, &s.bunches, &s.chords, &s.bass })
        *o = (Often) std::clamp ((int) *o, 0, 2);
    const RollSettings usual; // something has to be allowed
    if (std::none_of (s.waves.begin(), s.waves.end(), [] (bool on) { return on; }))
        s.waves = usual.waves;
    if (std::none_of (s.lasts.begin(), s.lasts.end(), [] (bool on) { return on; }))
        s.lasts = usual.lasts;
    return s;
}

Patch makeRoll (int number, const Patch& base, const Locks& locks, const Density& density, const RollSettings& settings)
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
        if (! locks[Section::Motion])
        {
            rollMotion (p, settings, r);
            keepMotion (p, base, settings);
        }
        if (! locks[Section::Wires])
            rollWires (p, base, settings, r);
        Rng pitches (hashOf ((uint64_t) number, 3, 0x9179)), chords (hashOf ((uint64_t) number, 4, 0x9179)); // the same whatever the attempt
        if (! locks[Section::Pitch])
        {
            rollPitches (p, settings, pitches);
            keepPitches (p, base, settings);
        }
        if (! locks[Section::Chords])
            rollChords (p, settings, chords);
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
                adjust (p, base, locks, settings, middle / std::max (0.1f, notes), tries == 2, r);
        }
    }
    return best;
}

Patch rollSection (int number, const Patch& base, Section section, const Locks& locks, const Density& density, const RollSettings& settings)
{
    Locks others;
    others.on.fill (true);
    others.on[(size_t) section] = false;
    if (section == Section::Pitch)
        for (const auto s : { Section::Pitch, Section::Scale, Section::Root })
            others.on[(size_t) s] = locks[s];
    auto from = base;
    if (section == Section::Chords && ! hasBacking (base) && ! locks[Section::Wires] && settings[Item::Parts] && settings[Item::WireCount])
    {
        Rng r (hashOf ((uint64_t) number, 5, 0x9179));
        for (const auto& [part, often] : { std::pair { Part::Bass, settings.bass }, std::pair { Part::Chord, settings.chords } })
            if (often != Often::Never && from.wireCount < maxWires)
                from.wires[(size_t) from.wireCount++] = backingRail (from, r, part);
    }
    return makeRoll (number, from, others, density, settings);
}

NoteControls rollNotes (int number, const NoteControls& base, const RollSettings& settings, const Locks& locks)
{
    Rng r (hashOf ((uint64_t) number, 2, 0x9179));
    NoteControls c;
    c[NoteControl::Quantize] = r.range (0, 4) == 0 ? 3.0f : 5.0f; // sixteenths, or now and then eighths
    c[NoteControl::Strength] = 1.0f;
    const int lengths[] { 7, 8, 8, 9, 9, 9, 10, 10 }; // a beat to a bar: long enough to ring into each other
    c[NoteControl::Length] = (float) lengths[r.range (0, 7)];
    c[NoteControl::Motion] = r.range (0, 1) == 0 ? r.uniform() : 0.0f;
    const auto low = r.range (15, 75);
    c[NoteControl::VelocityMin] = (float) low;
    c[NoteControl::VelocityMax] = (float) r.range (std::min (120, low + 25), 127);
    c[NoteControl::Speed] = -2.0f * r.uniform(); // a quarter to full
    for (size_t i = 0; i <= (size_t) NoteControl::VelocityMax; ++i)
        if (locks[Section::Notes] || ! settings.changes[(size_t) Item::Quantize + i])
            c.value[i] = base.value[i];
    if (locks[Section::Motion] || ! settings[Item::Speed])
        c[NoteControl::Speed] = base[NoteControl::Speed];
    c[NoteControl::Transpose] = base[NoteControl::Transpose];
    return c;
}

} // namespace fd17
