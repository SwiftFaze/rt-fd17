// Tests for Random.
//
//   fd17_roll_tests          run everything
//   fd17_roll_tests stats    also print how the 10,000 rolls behave

#include "Harness.h"
#include "dsp/Engine.h"
#include "dsp/Roll.h"

#include <chrono>
#include <cstring>
#include <map>
#include <set>

using namespace fd17;

namespace
{
bool printStats = false;

Locks locked (std::initializer_list<Section> sections)
{
    Locks l;
    for (const auto s : sections)
        l.on[(size_t) s] = true;
    return l;
}

int inside (const Patch& base, const Locks& locks, const Density& d, int every = 1)
{
    int good = 0, silent = 0, count = 0;
    std::array<int, 8> spread {};
    for (int n = 0; n < numRolls; n += every)
    {
        const auto notes = notesPerBar (makeRoll (n, base, locks, d));
        good += notes >= (float) d.least && notes <= (float) d.most ? 1 : 0;
        silent += notes <= 0.0f ? 1 : 0;
        ++spread[(size_t) std::clamp ((int) std::log2 (std::max (1.0f, notes)), 0, 7)];
        ++count;
    }
    if (printStats)
    {
        std::printf ("      %d to %d a bar: %.1f%% inside, %d silent. From 1, 2, 4, 8, 16, 32, 64:", d.least, d.most, 100.0 * good / count, silent);
        for (int i = 0; i < 7; ++i)
            std::printf (" %.0f%%", 100.0 * spread[(size_t) i] / count);
        std::printf ("\n");
    }
    CHECK (silent == 0);
    return good * 100 / count;
}

TEST (density, "rolls land inside the density range, and none is silent")
{
    const auto base = startingPatch();
    CHECK (inside (base, {}, {}) >= 97);
    CHECK (inside (base, {}, { 1, 4 }, 5) >= 90);
    CHECK (inside (base, {}, { 32, 64 }, 5) >= 90);
    CHECK (inside (base, {}, { 12, 16 }, 5) >= 80);
}

TEST (densityWithLocks, "with one section locked, the other makes up for it")
{
    const auto base = startingPatch();
    CHECK (inside (base, locked ({ Section::Motion }), {}, 5) >= 90);
    CHECK (inside (base, locked ({ Section::Wires }), {}, 5) >= 90);
    auto hz = base;
    hz.x.sync = hz.y.sync = false;
    CHECK (inside (hz, {}, {}, 5) >= 95);
    CHECK (! makeRoll (5, hz, {}, {}).x.sync);
}

TEST (estimate, "the quick count agrees with what the engine plays")
{
    auto close = 0, all = 0;
    for (int n = 0; n < 200; ++n)
    {
        auto p = makeRoll (n * 7, startingPatch(), {}, {});
        for (auto& w : p.wires)
            w.chance = 1.0f; // chance is an average in one and dice in the other
        Engine e;
        e.prepare (48000.0);
        Settings s;
        s.grid = 0.0;
        int hits = 0;
        for (double beat = 0.0; beat < 32.0; beat += 4096.0 / 24000.0)
        {
            e.process ({ beat, 120.0, true }, s, p, nullptr, 0, 4096);
            for (int h = 0; h < e.numHits(); ++h) // it counts the melody
                hits += p.wires[(size_t) e.hits()[h].wire].part == Part::Melody ? 1 : 0;
        }
        const auto wanted = notesPerBar (p);
        ++all;
        close += std::abs ((float) hits / 8.0f - wanted) <= std::max (1.0f, wanted * 0.12f) ? 1 : 0;
    }
    if (printStats)
        std::printf ("      %d of %d within 12%%\n", close, all);
    CHECK (close >= all * 95 / 100);
}

TEST (repeatable, "a number always gives the same sound")
{
    const auto base = startingPatch();
    for (int n = 0; n < numRolls; n += 13)
        CHECK (makeRoll (n, base, {}, {}) == makeRoll (n, base, {}, {}));
    auto changed = base; // by what a roll replaces
    changed.wireCount = 1;
    changed.nodes[3].step = 9;
    changed.x.amp = 0.1f;
    for (int n = 0; n < 200; ++n)
        CHECK (makeRoll (n, base, {}, {}) == makeRoll (n, changed, {}, {}));
    CHECK (makeRoll (1, base, {}, {}) != makeRoll (2, base, {}, {}));
}

TEST (locks, "locked sections come through untouched, the scale and root each with its own lock")
{
    auto base = startingPatch();
    base.scale = 7;
    base.root = 51;
    const auto sameWires = [] (const Patch& a, const Patch& b) { return a.wireCount == b.wireCount && std::equal (a.wires.begin(), a.wires.begin() + a.wireCount, b.wires.begin()); };
    for (int n = 0; n < 500; ++n)
    {
        const auto m = makeRoll (n, base, locked ({ Section::Motion, Section::Scale, Section::Root }), {});
        CHECK (m.x == base.x && m.y == base.y && m.nodeCount == base.nodeCount && ! sameWires (m, base));
        const auto w = makeRoll (n, base, locked ({ Section::Wires, Section::Scale, Section::Root }), {});
        CHECK (sameWires (w, base) && ! (w.x == base.x));
        const auto p = makeRoll (n, base, locked ({ Section::Pitch }), {});
        CHECK (p.nodes == base.nodes);
        CHECK (m.scale == 7 && m.root == 51 && w.scale == 7 && w.root == 51);
        const auto own = rollSection (n, base, Section::Pitch, {}, {});
        CHECK (own.x == base.x && sameWires (own, base) && own.root >= 48 && own.root <= 67 && own.scale < 11);
        const auto wires = rollSection (n, base, Section::Wires, {}, {});
        const auto keyKept = rollSection (n, base, Section::Pitch, locked ({ Section::Scale, Section::Root }), {});
        CHECK (keyKept.scale == 7 && keyKept.root == 51 && keyKept.nodes != base.nodes);
        const auto scaleKept = rollSection (n, base, Section::Pitch, locked ({ Section::Scale }), {}), rootKept = rollSection (n, base, Section::Pitch, locked ({ Section::Root }), {});
        CHECK (scaleKept.scale == 7 && scaleKept.root == own.root && rootKept.root == 51 && rootKept.scale == own.scale);
        const auto pitchesKept = rollSection (n, base, Section::Pitch, locked ({ Section::Pitch }), {});
        CHECK (pitchesKept.nodes == base.nodes && pitchesKept.scale == own.scale);
        CHECK (wires.scale == 7 && wires.root == 51);
        CHECK (wires.x == base.x && wires.nodes == base.nodes && ! sameWires (wires, base));
    }
}

TEST (valid, "every roll is a sound the window could have made")
{
    auto base = startingPatch();
    for (int n = 0; n < numRolls; ++n)
    {
        base.scale = n % (int) scales.size();
        const auto p = makeRoll (n, base, {}, { 1 + n % 40, 1 + n % 64 });
        CHECK (p.nodeCount >= 1 && p.nodeCount <= maxNodes && p.wireCount >= 1 && p.wireCount <= maxWires);
        for (const auto& lfo : { p.x, p.y })
            for (const auto v : { lfo.freq, lfo.phase, lfo.variation, lfo.amp, lfo.fm, lfo.am })
                CHECK (v >= 0.0f && v <= 1.0f);
        for (int i = 0; i < p.wireCount; ++i)
        {
            const auto& w = p.wires[(size_t) i];
            CHECK (w.isRail() && w.width >= 0.0f && w.width <= widestRail && std::abs (w.middle()) + w.half() <= 1.0f + 1.0e-5f && w.pitch >= -24 && w.pitch <= 24 && w.chance > 0.0f && w.chance <= 1.0f && std::abs (w.stretch) <= 2.0f);
            for (const auto v : { w.softX, w.softY, w.loudX, w.loudY })
                CHECK (std::abs (v) <= 1.0f);
        }
        for (const auto& node : p.nodes)
            CHECK (std::abs (node.step) <= highestStep (p.scale));
    }
}

RollSettings withBacking()
{
    RollSettings s;
    s.chords = s.bass = Often::Always;
    return s;
}

TEST (noTemplates, "node pitches and rails follow no pattern")
{
    const auto base = startingPatch();
    const auto keyLocked = locked ({ Section::Scale, Section::Root });
    std::set<std::array<int, 5>> shapes; // the first six pitches, as steps from one to the next
    std::map<int, int> steps;            // each pitch
    std::array<int, 8> places {};        // where rails are, in eighths of the field
    int evenRuns = 0, rails = 0, across = 0, upright = 0, lines = 0, wide = 0, rolls = 0;
    RollSettings apart;
    apart.bunches = Often::Never;
    apart.octaves = { -1, 2 };
    for (int n = 0; n < numRolls; n += 5, ++rolls)
    {
        const auto p = makeRoll (n, base, keyLocked, {}, apart);
        std::array<int, 5> shape;
        for (size_t i = 0; i < 5; ++i)
            shape[i] = p.nodes[i + 1].step - p.nodes[i].step;
        shapes.insert (shape);
        evenRuns += shape[0] == shape[1] && shape[1] == shape[2] && shape[2] == shape[3] ? 1 : 0;
        for (const auto& node : p.nodes)
            ++steps[node.step];
        for (int i = 0; i < p.wireCount; ++i)
            if (const auto& w = p.wires[(size_t) i]; w.part == Part::Melody)
            {
                ++rails;
                upright += w.isUpright() ? 1 : 0;
                across += w.isUpright() != p.wires[0].isUpright() ? 1 : 0;
                lines += w.width == 0.0f ? 1 : 0;
                wide += w.width > 0.3f ? 1 : 0;
                ++places[(size_t) std::clamp ((int) ((w.middle() + 1.0f) * 4.0f), 0, 7)];
            }
    }
    CHECK ((int) shapes.size() > rolls * 98 / 100);
    CHECK (evenRuns <= rolls / 200); // five templates in six were even runs, or close to it
    const auto range = 3 * scales[(size_t) base.scale].count + 1;
    CHECK ((int) steps.size() == range);
    for (const auto& [step, count] : steps)
        CHECK (std::abs ((double) count * range / (rolls * maxNodes) - 1.0) < 0.15);
    if (printStats)
        std::printf ("      of %d rails %d%% are upright, %d%% lines and %d%% wide\n", rails, 100 * upright / rails, 100 * lines / rails, 100 * wide / rails);
    CHECK (across > rails / 12 && across < rails / 4); // a roll leans one way, but not all of it
    CHECK (std::abs (upright * 2.0 / rails - 1.0) < 0.1 && lines > rails / 10 && wide > rails / 10);
    for (const auto count : places)
        CHECK (count > rails / 40);
}

TEST (backing, "rolls bring a chord and a bass, and their wires are hit often enough to play")
{
    const auto base = startingPatch();
    int often = 0, all = 0;
    std::set<std::vector<int>> progressions;
    for (int n = 0; n < numRolls; n += 5, ++all)
    {
        auto p = makeRoll (n, base, {}, {}, withBacking());
        CHECK (p.has (Part::Chord) && p.has (Part::Bass) && p.has (Part::Melody) && p.harmony.lift >= 1);
        const auto& h = p.harmony;
        progressions.insert ({ h.degrees.begin(), h.degrees.begin() + h.count });
        for (int i = 0; i < h.count; ++i)
            CHECK (h.degrees[(size_t) i] < scales[(size_t) p.scale].count && (h.count == 1 || h.degrees[(size_t) i] != h.degrees[(size_t) ((i + 1) % h.count)]));
        for (int i = 0; i < p.wireCount; ++i) // the count takes only the melody, so call the chord's wire that
            p.wires[(size_t) i].part = p.wires[(size_t) i].part == Part::Chord ? Part::Melody : Part::Bass;
        often += notesPerBar (p) >= 1.0f ? 1 : 0;
    }
    if (printStats)
        std::printf ("      %.1f%% of chord wires are hit at least once a bar, %d progressions in %d\n", 100.0 * often / all, (int) progressions.size(), all);
    CHECK (often >= all * 95 / 100);
    CHECK ((int) progressions.size() > all * 3 / 4);
}

TEST (fullChords, "most strikes of the chord and the bass are played")
{
    std::array<int, numParts> played {}, all {};
    int patchy = 0;
    constexpr int rolls = 300;
    constexpr double beats = 64.0;
    for (int n = 0; n < rolls; ++n)
    {
        const auto p = makeRoll (n * 31, startingPatch(), {}, {}, withBacking());
        Engine e;
        e.prepare (48000.0);
        std::array<std::set<long long>, numParts> times;
        for (long long at = 0; at < (long long) (beats * 24000.0); at += 4096)
        {
            e.process ({ (double) at / 24000.0, 120.0, true }, {}, p, nullptr, 0, 4096);
            for (int i = 0; i < e.numEvents(); ++i)
                if (const auto& event = e.events()[i]; event.on)
                    times[(size_t) event.part].insert (at + event.sample);
        }
        const auto& h = p.harmony;
        for (const auto part : { Part::Chord, Part::Bass })
        {
            const auto strikes = (int) (beats / chordBeats[(size_t) h.lasts]) * strikesPerChord[(size_t) (part == Part::Chord ? h.chordStrikes : h.bassStrikes)];
            const auto got = std::min (strikes, (int) times[(size_t) part].size());
            all[(size_t) part] += strikes;
            played[(size_t) part] += got;
            patchy += part == Part::Chord && got * 4 < strikes * 3 ? 1 : 0;
        }
    }
    const auto percent = [&] (Part part) { return 100 * played[(size_t) part] / all[(size_t) part]; };
    if (printStats)
        std::printf ("      %d%% of chord strikes and %d%% of bass strikes are played, %d of %d rolls miss over a quarter\n", percent (Part::Chord), percent (Part::Bass), patchy, rolls);
    CHECK (percent (Part::Chord) >= 85 && percent (Part::Bass) >= 75);
}

// Of the notes over 16 bars, how many are struck with at least two others within 80 ms.
float struckTogether (const RollSettings& settings, int rolls)
{
    int together = 0, all = 0;
    for (int n = 0; n < rolls; ++n)
    {
        const auto p = makeRoll (n * 41, startingPatch(), {}, {}, settings);
        Settings s;
        s.grid = 0.25;
        s.strength = 0.7f;
        Engine e;
        e.prepare (48000.0);
        std::vector<long long> at;
        for (long long now = 0; now < 64 * 24000; now += 4096)
        {
            e.process ({ (double) now / 24000.0, 120.0, true }, s, p, nullptr, 0, 4096);
            for (int i = 0; i < e.numEvents(); ++i)
                if (e.events()[i].on && e.events()[i].part == Part::Melody)
                    at.push_back (now + e.events()[i].sample);
        }
        for (const auto a : at)
        {
            ++all;
            together += std::count_if (at.begin(), at.end(), [a] (long long b) { return std::abs (a - b) < 3840; }) >= 3 ? 1 : 0;
        }
    }
    return 100.0f * (float) together / (float) std::max (1, all);
}

// Whether one node goes where the other went, at most four beats before.
bool follows (const Patch& p, int a, int b)
{
    Motion m;
    m.restart (p, 1.0, 120.0);
    for (double lag = 0.0; lag <= 4.0; lag += 0.125)
    {
        double apart = 0.0;
        for (double beat = 4.0; beat < 64.0; beat += 0.25)
        {
            const auto now = m.at (p, a, beat), then = m.at (p, b, beat - lag);
            apart += std::hypot (now.x - then.x, now.y - then.y);
        }
        if (apart / 240.0 < 0.2)
            return true;
    }
    return false;
}

TEST (ownWays, "nodes go their own ways, and keep moving however few notes are wanted")
{
    int nodes = 0, following = 0, slow = 0;
    constexpr int rolls = 300;
    for (int n = 0; n < rolls; ++n)
    {
        const auto p = makeRoll (n * 31, startingPatch(), {}, {});
        CHECK (p.bunch == 1 && p.x.ownPaths && p.y.ownPaths);
        for (int a = 0; a < p.nodeCount; ++a, ++nodes)
        {
            auto any = false;
            for (int b = 0; b < p.nodeCount && ! any; ++b)
                any = a != b && follows (p, a, b);
            following += any ? 1 : 0;
        }
        slow += std::min (cycleBeats[(size_t) cycleIndex (p.x.freq)], cycleBeats[(size_t) cycleIndex (p.y.freq)]) > 16.0 ? 1 : 0;
    }
    if (printStats)
        std::printf ("      %d%% of nodes follow another, %d of %d rolls crawl\n", 100 * following / nodes, slow, rolls);
    CHECK (following * 100 <= nodes * 10);
    CHECK (slow * 100 <= rolls * 3);
}

TEST (chordsHappen, "bunches turn single notes into chords")
{
    RollSettings bunched;
    bunched.bunches = Often::Always;
    const auto with = struckTogether (bunched, 200), without = struckTogether ({}, 200);
    if (printStats)
        std::printf ("      %.0f%% of notes are struck with two others or more, %.0f%% without bunches\n", with, without);
    CHECK (with >= 50.0f && with > without + 25.0f);
}

TEST (bunchPitches, "a bunch is a low note with a chord around the root, and the melody is over it")
{
    auto base = startingPatch();
    RollSettings bunched;
    bunched.bunches = Often::Always;
    for (const auto scale : { 0, 2, 3, 8, 11 })
        for (int n = 0; n < 500; ++n)
        {
            base.scale = scale;
            const auto p = makeRoll (n, base, locked ({ Section::Scale, Section::Root }), {}, bunched);
            const auto count = scales[(size_t) scale].count;
            for (int i = 0; i < maxNodes; ++i)
            {
                const auto step = p.nodes[(size_t) i].step;
                if (p.isSolo (i))
                    CHECK (step >= 0);
                else if (p.behind (i) == 0)
                    CHECK (step <= -count);
                else
                {
                    CHECK (step >= -count / 2);
                    CHECK (stepToSemitones (scale, step) - stepToSemitones (scale, p.nodes[(size_t) i - 1].step) >= 2);
                }
            }
        }
}

TEST (settings, "Random keeps to its settings")
{
    const auto base = startingPatch();
    RollSettings s;
    s.nodes = { 3, 5 };
    s.wires = { 5, 6 };
    s.waves = { false, true, false };
    s.spin = s.bass = Often::Never;
    s.octaves = { 0, 1 };
    s.chords = Often::Always;
    s.voices = { 5, 5 };
    s.lasts = { false, false, false, true };
    for (int n = 0; n < 1000; ++n)
    {
        const auto p = makeRoll (n, base, {}, {}, s);
        CHECK (p.nodeCount >= 3 && p.nodeCount <= 5 && p.wireCount >= 5 && p.wireCount <= 6);
        CHECK (p.x.wave == Wave::Triangle && p.y.wave == Wave::Triangle && p.spin == 0);
        CHECK (! p.has (Part::Bass) && p.has (Part::Chord) && p.harmony.voices == 5 && p.harmony.lasts == 3);
        for (const auto& node : p.nodes)
            CHECK (node.step >= 0 && node.step <= scales[(size_t) p.scale].count);
    }
    s.chords = s.bunches = Often::Never;
    CHECK (makeRoll (3, base, {}, {}, s).harmony.lift == 0);
    CHECK (! rollSection (3, base, Section::Chords, {}, {}, s).has (Part::Chord));
    s.nodes = { 40, -3 };
    s.waves = {};
    s.octaves = { 2, 2 };
    const auto t = tidied (s);
    CHECK (t.nodes.low == 12 && t.nodes.high == 12 && t.waves[0] && t.octaves.low == 1 && t.octaves.high == 2);
    CHECK (tidied (RollSettings {}) == RollSettings {});
}

TEST (chordDice, "CHORDS' dice changes the chords alone, and adds wires to play them when there are none")
{
    const auto base = startingPatch();
    const auto p = rollSection (8, base, Section::Chords, {}, {}, withBacking());
    CHECK (p.has (Part::Chord) && p.has (Part::Bass) && p.wireCount == base.wireCount + 2 && p.nodes == base.nodes && p.x == base.x);
    const auto again = rollSection (9, p, Section::Chords, {}, {});
    CHECK (again.wireCount == p.wireCount && ! (again.harmony == p.harmony));
    CHECK (rollSection (8, base, Section::Chords, locked ({ Section::Wires }), {}).wireCount == base.wireCount);
    CHECK (makeRoll (8, p, locked ({ Section::Chords }), {}).harmony == p.harmony);
}

TEST (items, "Random leaves alone each thing it's told to, and only that")
{
    const auto base = makeRoll (77, startingPatch(), {}, {});
    const auto lfos = [] (const Patch& a, const Patch& b, auto what) { return a.x.*what == b.x.*what && a.y.*what == b.y.*what; };
    const auto wires = [] (const Patch& a, const Patch& b, auto what)
    {
        for (int i = 0; i < std::min (a.wireCount, b.wireCount); ++i)
            if (! (a.wires[(size_t) i].*what == b.wires[(size_t) i].*what))
                return false;
        return true;
    };
    const auto same = [&] (Item item, const Patch& a, const Patch& b)
    {
        const auto &h = a.harmony, &o = b.harmony;
        switch (item)
        {
            case Item::Wave: return lfos (a, b, &AxisLfo::wave);
            case Item::Freq: return lfos (a, b, &AxisLfo::freq);
            case Item::Phase: return lfos (a, b, &AxisLfo::phase);
            case Item::Vary: return lfos (a, b, &AxisLfo::variation);
            case Item::Amp: return lfos (a, b, &AxisLfo::amp);
            case Item::Surge: return lfos (a, b, &AxisLfo::fm);
            case Item::Swell: return lfos (a, b, &AxisLfo::am);
            case Item::Spin: return a.spin == b.spin;
            case Item::NodeCount: return a.nodeCount == b.nodeCount;
            case Item::WireCount: return a.wireCount == b.wireCount;
            case Item::Place: return wires (a, b, &Wire::softX) && wires (a, b, &Wire::softY) && wires (a, b, &Wire::loudX) && wires (a, b, &Wire::loudY);
            case Item::Parts: return wires (a, b, &Wire::part);
            case Item::WirePitch: return wires (a, b, &Wire::pitch);
            case Item::Chance: return wires (a, b, &Wire::chance);
            case Item::RailWidth: return wires (a, b, &Wire::width);
            case Item::WireLength: return wires (a, b, &Wire::stretch);
            case Item::WireDirection: return wires (a, b, &Wire::direction);
            case Item::NodePitch: return std::equal (a.nodes.begin(), a.nodes.end(), b.nodes.begin(), [] (const Node& m, const Node& n) { return m.step == n.step; });
            case Item::Mutes: return std::equal (a.nodes.begin(), a.nodes.end(), b.nodes.begin(), [] (const Node& m, const Node& n) { return m.muted == n.muted; });
            case Item::Source: return h.fromNodes == o.fromNodes;
            case Item::Progression: return h.degrees == o.degrees;
            case Item::ChordCount: return h.count == o.count;
            case Item::Lasts: return h.lasts == o.lasts;
            case Item::Voices: return h.voices == o.voices;
            case Item::Spread: return h.open == o.open;
            case Item::ChordStrikes: return h.chordStrikes == o.chordStrikes;
            case Item::ChordHold: return h.chordHold == o.chordHold;
            case Item::BassStrikes: return h.bassStrikes == o.bassStrikes;
            case Item::BassHold: return h.bassHold == o.bassHold;
            case Item::Lift: return h.lift == o.lift;
            case Item::Follow: return h.follow == o.follow;
            case Item::Bunch: return a.bunch == b.bunch;
            case Item::Solo: return a.solo == b.solo;
            case Item::Loose: return a.loose == b.loose;
            default: return true; // NOTES, below
        }
    };
    auto from = base;
    from.nodes[2].muted = true;
    from.wires[0].part = Part::Chord;
    from.bunch = 1;
    from.harmony.fromNodes = false;
    from.harmony.lift = 0;
    from.spin = 11;
    const NoteControls odd { { 1.0f, 0.123f, 0.0f, 0.456f, 3.0f, 5.0f, -0.789f, 7.0f } };
    for (int i = 0; i < numItems; ++i)
    {
        RollSettings only, without; // the one thing, and everything but
        only.chords = only.bass = without.chords = without.bass = only.bunches = without.bunches = Often::Sometimes;
        only.changes.fill (false);
        only.changes[(size_t) i] = true;
        without.changes[(size_t) i] = false;
        auto changed = false;
        for (int n = 0; n < 120; ++n)
        {
            const auto a = makeRoll (n, from, {}, {}, only), b = makeRoll (n, from, {}, {}, without);
            CHECK (same ((Item) i, b, from));
            changed = changed || ! same ((Item) i, a, from);
            for (int other = 0; other < numItems; ++other)
                CHECK (other == i || same ((Item) other, a, from));
            const auto x = rollNotes (n, odd, only), y = rollNotes (n, odd, without);
            for (int c = 0; c < numNoteControls; ++c)
            {
                const auto isThis = c <= (int) NoteControl::VelocityMax ? c + (int) Item::Quantize == i : c == (int) NoteControl::Speed && i == (int) Item::Speed;
                CHECK ((isThis ? y : x).value[(size_t) c] == odd.value[(size_t) c]);
                changed = changed || (isThis && x.value[(size_t) c] != odd.value[(size_t) c]);
            }
        }
        if (! changed)
            std::printf ("      item %d never changed\n", i);
        CHECK (changed);
    }
    RollSettings none;
    none.changes.fill (false);
    auto still = makeRoll (5, from, locked ({ Section::Scale, Section::Root }), {}, none);
    still.number = from.number;
    CHECK (still == from);
}

TEST (notes, "rolled note controls are in range, and the quietest is below the loudest")
{
    for (int n = 0; n < numRolls; ++n)
    {
        const auto c = rollNotes (n);
        CHECK (c[NoteControl::Quantize] >= 0 && c[NoteControl::Quantize] <= 6 && c[NoteControl::Length] >= 5 && c[NoteControl::Length] <= 10);
        CHECK (c[NoteControl::VelocityMin] < c[NoteControl::VelocityMax] && c[NoteControl::VelocityMax] <= 127 && c == rollNotes (n));
    }
}

TEST (cost, "rolling never allocates, and is quick enough for the audio thread")
{
    const auto base = startingPatch();
    std::vector<double> took;
    took.reserve (numRolls);
    allocations = 0;
    countAllocations = true;
    for (int n = 0; n < numRolls; ++n)
    {
        const auto from = std::chrono::steady_clock::now();
        const auto p = makeRoll (n, base, {}, { 60, 64 }); // hard to hit, so it uses every try
        took.push_back (std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - from).count() + (p.number < 0 ? 1 : 0));
    }
    countAllocations = false;
    CHECK (allocations == 0);
    std::sort (took.begin(), took.end());
    std::printf ("      a hard roll takes %.0f us, 99%% under %.0f\n", took[took.size() / 2], took[took.size() * 99 / 100]);
    auto busiest = base;
    busiest.nodeCount = maxNodes;
    busiest.wireCount = maxWires;
    auto best = 1.0e9;
    for (int i = 0; i < 200; ++i)
    {
        const auto from = std::chrono::steady_clock::now();
        volatile auto notes = notesPerBar (busiest);
        (void) notes;
        best = std::min (best, std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - from).count());
    }
    std::printf ("      8 tries at 12 nodes and 8 wires: %.0f us\n", best * 8.0);
    CHECK (best * 8.0 < 500.0);
    busiest.x.wave = busiest.y.wave = Wave::Random;
    busiest.x.fm = busiest.y.fm = busiest.x.am = busiest.y.am = 1.0f;
    busiest.spin = 5;
    best = 1.0e9;
    for (int i = 0; i < 200; ++i)
    {
        const auto from = std::chrono::steady_clock::now();
        volatile auto notes = notesPerBar (busiest);
        (void) notes;
        best = std::min (best, std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - from).count());
    }
    std::printf ("      the same with everything random: %.0f us\n", best * 8.0);
    CHECK (best * 8.0 < 1300.0); // a block of 64 at 48k, only when automation rolls
}

} // namespace

int main (int argc, char** argv)
{
    printStats = argc > 1 && std::strcmp (argv[1], "stats") == 0;
    const auto timed = registry().size() - 1; // the last measures time, so it runs with nothing beside it
    if (argc > 1 && std::strcmp (argv[1], "timed") == 0)
        return runTests (timed);
    if (argc > 3 && std::strcmp (argv[1], "part") == 0) // part 0 4: the first quarter of the others
        return runTests ((size_t) std::atoi (argv[2]), (size_t) std::max (1, std::atoi (argv[3])), timed);
    return runTests();
}
