// Tests for the history.

#include "Harness.h"
#include "dsp/History.h"
#include "dsp/Rng.h"

#include <chrono>
#include <cmath>

using namespace fd17;

namespace
{
using Kind = HistoryItem::Kind;
HistoryItem note (double at, float length, int pitch = 60) { return { Kind::NoteOn, (uint8_t) pitch, 100, 3, 0, at, length }; }
HistoryItem off (double at, int pitch = 60) { return { Kind::NoteOff, (uint8_t) pitch, 0, 0, 0, at, 0.0f }; }
HistoryItem bar (double at) { return { Kind::Bar, 0, 0, 0, 0, at, 0.0f }; }

History sixteenBars()
{
    History h;
    for (int b = 0; b < 16; ++b)
    {
        h.add (bar (b * 4.0));
        for (int n = 0; n < 4; ++n)
            h.add (note (b * 4.0 + n, 0.5f, 60 + n));
    }
    h.moveTo (64.0, 120.0);
    return h;
}

TEST (cutShort, "a note keeps its length unless its end comes early")
{
    History h;
    h.add (note (1.0, 2.0f));
    h.add (off (1.5));
    h.add (note (4.0, 1.0f, 61)); // its end never arrives
    h.add (note (6.0, 1.0f));
    h.add (off (7.2)); // late: rounding
    CHECK (h.notes()[0].length == 0.5f && h.notes()[1].length == 1.0f && h.notes()[2].length == 1.0f);
}

TEST (tenMinutes, "it forgets what's over ten minutes old, or past the most it holds")
{
    History h;
    for (int i = 0; i < 3000; ++i)
    {
        h.add (bar (i * 4.0));
        h.add ({ Kind::Roll, 0, 0, 0, i, i * 4.0, 0.0f });
        h.add (note (i * 4.0, 1.0f));
        h.moveTo (i * 4.0, 120.0);
    }
    CHECK (h.notes().size() == 301 && h.notes().front().start == 2999 * 4.0 - 1200.0);
    CHECK (h.bars().size() <= 302 && h.numberAt (h.oldest()) >= 2699);
    History many;
    for (int i = 0; i < 70000; ++i)
        many.add (note (i * 0.001, 0.1f));
    CHECK (many.notes().size() == History::mostNotes);
}

TEST (rollsInPlace, "of the rolls made while nothing plays, only the last is marked")
{
    History h;
    for (int i = 0; i < 50; ++i)
        h.add ({ Kind::Roll, 0, 0, 0, i, 8.0, 0.0f });
    CHECK (h.rolls().size() == 1 && h.numberAt (9.0) == 49 && h.numberAt (7.0) == -1);
}

TEST (snapping, "a selection goes out to the bars on both sides")
{
    const auto h = sixteenBars();
    auto s = h.snapped ({ 5.0, 6.0 });
    CHECK (s.start == 4.0 && s.end == 8.0);
    s = h.snapped ({ 4.0, 12.0 });
    CHECK (s.start == 4.0 && s.end == 12.0);
    s = h.snapped ({ 61.0, 62.0 }); // the bar still playing
    CHECK (s.start == 60.0 && s.end == 64.0);
    s = h.snapped ({ 7.0, 7.0 });
    CHECK (s.start == 4.0 && s.end == 8.0);
    s = h.lastBars (4);
    CHECK (s.start == 44.0 && s.end == 60.0);
    CHECK (History().snapped ({ 1.0, 2.0 }).length() == 4.0);
}

TEST (cutting, "a selection takes what starts in it, and cuts at its end")
{
    History h;
    h.add (note (3.9, 1.0f, 50));      // starts before
    h.add (note (4.0 - 1e-6, 1.0f, 51)); // on the line, give or take rounding
    h.add (note (7.5, 2.0f, 52));      // rings past the end
    h.add (note (8.0, 1.0f, 53));      // the next bar's
    const auto in = h.notesIn ({ 4.0, 8.0 });
    CHECK (in.size() == 2 && in[0].pitch == 51 && in[0].start == 0.0 && in[1].pitch == 52 && in[1].length == 0.5f);
    CHECK (h.notesIn ({ 5.0, 5.0 }).empty());
}

TEST (saving, "a full history comes back the same to 1/960 of a beat, small and quickly")
{
    Rng rng (8);
    History h;
    double at = 0.0;
    for (int i = 0; i < 60000; ++i)
    {
        at += rng.uniform() * 0.03;
        h.add ({ Kind::NoteOn, (uint8_t) rng.range (0, 127), (uint8_t) rng.range (1, 127), (uint8_t) rng.range (0, 11), 0, at, rng.uniform() });
        if (i % 100 == 0)
            h.add (bar (at));
        if (i % 500 == 0)
            h.add ({ Kind::Roll, 0, 0, 0, i % 10000, at, 0.0f });
    }
    const auto from = std::chrono::steady_clock::now();
    const auto data = h.save();
    const auto ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - from).count();
    std::printf ("      60,000 notes: %d KB in %.1f ms\n", (int) (data.size() / 1024), ms);
    History back;
    CHECK (back.load (data.data(), data.size()));
    CHECK (back.notes().size() == 60000 && back.bars().size() == h.bars().size() && back.rolls().size() == h.rolls().size());
    const auto origin = h.oldest();
    for (size_t i = 0; i < back.notes().size(); i += 7)
    {
        const auto &a = h.notes()[i], &b = back.notes()[i];
        CHECK (std::abs (a.start - origin - b.start) <= 0.5 / 960.0 + 1e-9 && std::abs (a.length - b.length) <= 0.5f / 960.0f + 1e-5f);
        CHECK (a.pitch == b.pitch && a.velocity == b.velocity && a.node == b.node);
    }
    CHECK (ms < 50.0 && data.size() < 700000);
}

TEST (damage, "damaged data never crashes and leaves nothing half read")
{
    const auto good = sixteenBars().save();
    Rng rng (1);
    for (int i = 0; i < 5000; ++i)
    {
        auto bad = good;
        bad.resize ((size_t) rng.range (0, (int) good.size()));
        for (int k = 0; k < 3 && ! bad.empty(); ++k)
            bad[(size_t) rng.range (0, (int) bad.size() - 1)] = (uint8_t) rng.range (0, 255);
        History h;
        if (! h.load (bad.data(), bad.size()))
            CHECK (h.isEmpty() && h.now() == 0.0);
    }
}
} // namespace

int main() { return runTests(); }
