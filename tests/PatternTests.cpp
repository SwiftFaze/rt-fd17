// Tests for the note generator. No framework: each TEST registers itself, CHECK records a
// failure and carries on, and the exit code is the number of failed checks.

#include "dsp/TestPattern.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

using namespace fd17;

namespace
{

struct Test { std::string name; std::function<void()> body; };
std::vector<Test>& registry() { static std::vector<Test> tests; return tests; }
int failures = 0;
struct Registrar { Registrar (const char* n, std::function<void()> f) { registry().push_back ({ n, std::move (f) }); } };

#define TEST(id, description) static void id(); static Registrar reg_##id (description, id); static void id()
#define CHECK(cond) do { if (! (cond)) { ++failures; std::printf ("    FAILED line %d: %s\n", __LINE__, #cond); } } while (false)

constexpr double sr = 48000.0;

struct Heard { long long sample; bool on; int channel; };

// Plays a pattern in blocks and keeps what it sent, in samples since the start.
struct Player
{
    TestPattern pattern;
    std::vector<Heard> heard;
    long long now = 0;
    double ppq = 0.0, bpm = 140.0;
    bool playing = true, run = false, alternate = false;

    double beatsPerSample() const { return bpm / (60.0 * sr); }
    TestPattern::Emit emit() { return [this] (const NoteEvent& e) { heard.push_back ({ now + e.sample, e.on, e.channel }); }; }
    void block (int n)
    {
        pattern.process ({ ppq, bpm, playing }, run, alternate, sr, n, emit());
        now += n;
        if (playing)
            ppq += n * beatsPerSample();
    }
    void play (long long samples, int size)
    {
        while (samples > 0)
        {
            const auto n = (int) std::min<long long> (samples, size);
            block (n);
            samples -= n;
        }
    }
    std::vector<long long> starts() const
    {
        std::vector<long long> s;
        for (const auto& h : heard)
            if (h.on)
                s.push_back (h.sample);
        return s;
    }
    // Every start has an end before the next start, and nothing is left sounding.
    bool paired() const
    {
        auto on = false;
        for (const auto& h : heard)
        {
            if (h.on == on)
                return false;
            on = h.on;
        }
        return ! on;
    }
};

TEST (blockSizes, "the same notes to the sample at any block size")
{
    std::vector<std::vector<long long>> all;
    for (const auto size : { 1, 64, 441, 512, 2048 })
    {
        Player p;
        p.play (200000, size);
        all.push_back (p.starts());
    }
    CHECK (all[0].size() == 39); // 200,000 samples is 9.72 beats
    for (const auto& starts : all)
        CHECK (starts == all[0]);
}

TEST (onGrid, "notes start on the first sample of each sixteenth")
{
    Player p;
    p.play (200000, 512);
    const auto starts = p.starts();
    for (size_t i = 0; i < starts.size(); ++i)
        CHECK (starts[i] == (long long) std::ceil ((double) i * 0.25 / p.beatsPerSample() - 1.0e-4));
}

TEST (stops, "stopping ends the note at once and sends nothing more")
{
    Player p;
    p.play (600, 512);
    CHECK (p.heard.size() == 1);
    p.playing = false;
    p.play (50000, 512);
    CHECK (p.heard.size() == 2);
    CHECK (p.paired());
    CHECK (p.heard.back().sample == 600);
}

TEST (loops, "a one-bar loop plays sixteen evenly spaced notes each pass")
{
    Player p;
    const auto barSamples = 4.0 / p.beatsPerSample();
    for (int pass = 0; pass < 20; ++pass)
        while (p.ppq < 4.0)
        {
            const auto left = (long long) std::ceil ((4.0 - p.ppq) / p.beatsPerSample() - 1.0e-6);
            p.block ((int) std::min<long long> (512, left));
            if (p.ppq >= 4.0 - 1.0e-9)
            {
                p.ppq = std::max (0.0, p.ppq - 4.0); // starts again part of a sample in
                break;
            }
        }
    const auto fullPasses = p.now / barSamples;
    CHECK (std::abs ((double) p.starts().size() - fullPasses * 16.0) <= 1.0);
    const auto starts = p.starts();
    for (size_t i = 1; i < starts.size(); ++i)
        CHECK (std::abs ((double) (starts[i] - starts[i - 1]) - barSamples / 16.0) <= 2.0);
}

TEST (jumps, "a jump in the song never leaves a note without an end")
{
    Player p;
    for (int i = 0; i < 500; ++i)
    {
        p.block (512);
        if (i % 7 == 3)
            p.ppq = (double) ((i * 37) % 64) + 0.13;
    }
    p.playing = false;
    p.block (512);
    CHECK (p.starts().size() > 20);
    CHECK (p.paired());
}

TEST (runs, "Run keeps it going while the song is stopped, and off ends it")
{
    Player p;
    p.playing = false;
    p.play (50000, 512);
    CHECK (p.heard.empty());
    p.run = true;
    p.play (48000, 512); // 2.33 beats
    CHECK (p.starts().size() == 10);
    p.run = false;
    p.block (512);
    CHECK (p.paired());
}

TEST (carriesOn, "with Run on, stopping the song doesn't break the rhythm")
{
    Player p;
    p.run = true;
    p.play (50000, 512);
    p.playing = false;
    p.play (50000, 512);
    const auto starts = p.starts();
    CHECK (starts.size() == 20);
    for (size_t i = 1; i < starts.size(); ++i)
        CHECK (std::abs ((double) (starts[i] - starts[i - 1]) - 0.25 / p.beatsPerSample()) <= 1.0);
}

TEST (channels, "alternate channels end each note on the channel it started on")
{
    Player p;
    p.alternate = true;
    p.play (100000, 512);
    p.playing = false;
    p.block (512);
    CHECK (p.paired());
    int expected = 1;
    for (size_t i = 0; i + 1 < p.heard.size(); i += 2)
    {
        CHECK (p.heard[i].channel == expected && p.heard[i + 1].channel == expected);
        expected = 3 - expected;
    }
}

} // namespace

int main()
{
    for (const auto& test : registry())
    {
        const auto before = failures;
        test.body();
        std::printf ("%s  %s\n", failures == before ? "ok  " : "FAIL", test.name.c_str());
    }
    std::printf ("%d tests, %d failed checks\n", (int) registry().size(), failures);
    return failures;
}
