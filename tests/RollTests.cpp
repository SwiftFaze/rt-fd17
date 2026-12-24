// Tests for Random.
//
//   fd17_roll_tests          run everything
//   fd17_roll_tests stats    also print how the 10,000 rolls behave

#include "Harness.h"
#include "dsp/Engine.h"
#include "dsp/Roll.h"

#include <chrono>
#include <cstring>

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
            hits += e.numHits();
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
            CHECK (w.length() >= 0.29f && w.pitch >= -24 && w.pitch <= 24 && w.chance > 0.0f && w.chance <= 1.0f && std::abs (w.stretch) <= 2.0f);
            for (const auto v : { w.softX, w.softY, w.loudX, w.loudY })
                CHECK (std::abs (v) <= 1.0f);
        }
        for (const auto& node : p.nodes)
            CHECK (std::abs (node.step) <= highestStep (p.scale));
    }
}

TEST (notes, "rolled note controls are in range, and the quietest is below the loudest")
{
    for (int n = 0; n < numRolls; ++n)
    {
        const auto c = rollNotes (n);
        CHECK (c[NoteControl::Quantize] >= 3 && c[NoteControl::Quantize] <= 7 && c[NoteControl::Length] >= 1 && c[NoteControl::Length] <= 8);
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
    return runTests();
}
