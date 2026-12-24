// Tests for the note engine.

#include "Harness.h"
#include "dsp/Engine.h"
#include "dsp/Rng.h"
#include "dsp/WireEdit.h"

#include <chrono>
#include <map>
#include <set>

using namespace fd17;

namespace
{

constexpr double sr = 48000.0;

struct Heard
{
    long long sample; bool on; int pitch, velocity, node; long long length;
    bool operator== (const Heard& o) const { return sample == o.sample && on == o.on && pitch == o.pitch && velocity == o.velocity && node == o.node; }
};

struct Player
{
    Engine engine;
    Patch patch = startingPatch();
    Settings settings;
    std::vector<Heard> heard;
    long long now = 0;
    double ppq = 0.0, bpm = 120.0; // 24,000 samples a beat
    bool playing = true;

    Player() { engine.prepare (sr); }
    double beatsPerSample() const { return bpm / (60.0 * sr); }
    void keep()
    {
        for (int i = 0; i < engine.numEvents(); ++i)
        {
            const auto& e = engine.events()[i];
            heard.push_back ({ now + e.sample, e.on, e.pitch, e.velocity, e.node, e.length });
        }
    }
    void block (int n, std::vector<NoteIn> notes = {})
    {
        engine.process ({ ppq, bpm, playing }, settings, patch, notes.data(), (int) notes.size(), n);
        keep();
        now += n;
        if (playing)
            ppq += n * beatsPerSample();
    }
    void play (double beats, int size = 512)
    {
        for (auto left = (long long) std::llround (beats / beatsPerSample()); left > 0;)
        {
            const auto n = (int) std::min<long long> (left, size);
            block (n);
            left -= n;
        }
    }
    void stop() { playing = false; settings.run = false; block (64); }
    std::vector<Heard> ons() const
    {
        std::vector<Heard> v;
        for (const auto& h : heard)
            if (h.on)
                v.push_back (h);
        return v;
    }
    bool paired() const // each on has its own off, and none is left
    {
        std::map<int, bool> on;
        for (const auto& h : heard)
        {
            if (on[h.pitch] == h.on)
                return false;
            on[h.pitch] = h.on;
        }
        for (const auto& [pitch, is] : on)
            if (is)
                return false;
        return true;
    }
    bool inOrder() const
    {
        for (size_t i = 1; i < heard.size(); ++i)
            if (heard[i].sample < heard[i - 1].sample)
                return false;
        return true;
    }
};

// One node going side to side once every four beats, across one upright wire in the middle.
Player pendulum()
{
    Player p;
    p.patch = {};
    p.patch.nodeCount = 1;
    p.patch.x.freq = freqOfCycle (8); // 4 beats
    p.patch.x.wave = Wave::Triangle;
    p.patch.x.phase = p.patch.y.phase = 0.0f;
    p.patch.x.amp = 1.0f;
    p.patch.y.amp = 0.0f; // stays level
    p.patch.wireCount = 1;
    p.patch.wires[0].softX = p.patch.wires[0].loudX = 0.5f; // reached at beat 0.5 and again at 1.5
    p.settings.grid = 0.0;
    return p;
}

Patch randomPatch (Rng& rng)
{
    Patch p;
    p.number = rng.range (0, 9999);
    p.nodeCount = rng.range (1, maxNodes);
    for (auto* lfo : { &p.x, &p.y })
        *lfo = { (Wave) rng.range (0, 2), rng.range (0, 3) != 0, rng.uniform(), rng.uniform(), rng.uniform(), rng.uniform(),
                 rng.range (0, 1) ? rng.uniform() : 0.0f, rng.range (0, 1) ? rng.uniform() : 0.0f, rng.range (0, 9999) };
    p.scale = rng.range (0, (int) scales.size() - 1);
    p.root = rng.range (24, 96);
    for (auto& n : p.nodes)
        n = { rng.range (-24, 24), rng.range (0, 9) == 0 };
    p.wireCount = rng.range (0, maxWires);
    for (auto& w : p.wires)
        w = { rng.bipolar(), rng.bipolar(), rng.bipolar(), rng.bipolar(), rng.range (-24, 24), rng.uniform(), rng.bipolar() * 2.0f, (Direction) rng.range (0, 2), rng.range (0, 1) ? (Part) rng.range (0, 2) : Part::Melody };
    for (auto& w : p.wires)
        if (w.width = rng.range (0, 3) == 0 ? 0.0f : rng.uniform() * widestRail; rng.range (0, 3) != 0)
            placeRail (w, rng.range (0, 1) == 0, rng.bipolar());
    if (rng.range (0, 1))
        p.spin = rng.range (-fastestSpin, fastestSpin);
    auto& h = p.harmony;
    h.count = rng.range (1, maxChords);
    for (auto& d : h.degrees)
        d = rng.range (0, 11);
    h.lasts = rng.range (0, 3);
    h.voices = rng.range (fewestVoices, mostVoices);
    h.open = rng.range (0, 1) == 1;
    h.chordStrikes = rng.range (0, 2);
    h.bassStrikes = rng.range (0, 2);
    h.chordHold = 0.05f + 0.95f * rng.uniform();
    h.bassHold = 0.05f + 0.95f * rng.uniform();
    h.lift = rng.range (0, highestLift);
    h.follow = rng.uniform();
    h.fromNodes = rng.range (0, 1) == 1;
    p.bunch = rng.range (1, biggestBunch);
    p.solo = rng.range (0, mostSolo);
    p.loose = rng.uniform();
    return p;
}

//== Scales

TEST (scaleSteps, "steps of a scale, up, down and across octaves")
{
    CHECK (stepToSemitones (0, 0) == 0 && stepToSemitones (0, 1) == 3 && stepToSemitones (0, 5) == 12);
    CHECK (stepToSemitones (0, -1) == -2 && stepToSemitones (0, -5) == -12 && stepToSemitones (0, -6) == -14);
    for (int s = 0; s < (int) scales.size(); ++s)
    {
        CHECK (stepToSemitones (s, highestStep (s)) == 24 && stepToSemitones (s, -highestStep (s)) == -24);
        for (int step = -highestStep (s); step < highestStep (s); ++step)
        {
            CHECK (stepToSemitones (s, step) < stepToSemitones (s, step + 1));
            CHECK (snapToScale (s, stepToSemitones (s, step)) == stepToSemitones (s, step));
        }
    }
}

TEST (scaleSnap, "snapping takes the nearest note, and goes down when it's halfway")
{
    CHECK (snapToScale (3, 1) == 0); // major: C# is between C and D
    CHECK (snapToScale (0, 1) == 0 && snapToScale (0, 2) == 3 && snapToScale (0, -1) == -2);
    CHECK (snapToScale (0, 6) == 5);
    for (int v = -30; v <= 30; ++v)
        CHECK (snapToScale (11, v) == v); // chromatic
    CHECK (foldToMidi (130) == 118 && foldToMidi (-1) == 11 && foldToMidi (127) == 127);
}

//== Motion

TEST (waves, "both waves start at zero, peak at a quarter and are the same each cycle")
{
    for (const auto w : { Wave::Sine, Wave::Triangle })
    {
        CHECK (std::abs (waveAt (w, 0.0)) < 1e-9 && std::abs (waveAt (w, 0.25) - 1.0) < 1e-9 && std::abs (waveAt (w, 0.75) + 1.0) < 1e-9);
        CHECK (std::abs (waveAt (w, 7.3) - waveAt (w, 0.3)) < 1e-9 && std::abs (waveAt (w, -0.7) - waveAt (w, 0.3)) < 1e-9);
    }
}

TEST (freqCarriesOn, "changing a speed leaves every node where it is, however late in the song")
{
    auto p = startingPatch();
    p.x.variation = 0.5f;
    p.x.wave = Wave::Random;
    p.x.fm = p.y.fm = p.y.am = 0.7f;
    Motion m;
    m.restart (p, 1.0, 120.0);
    const auto far = 4003.7;
    std::array<Point, maxNodes> before;
    for (int i = 0; i < maxNodes; ++i)
        before[(size_t) i] = m.at (p, i, far);
    p.x.freq = 0.8f;
    p.y.sync = false;
    p.x.variation = 0.9f;
    m.update (p, 2.5, 131.0, far);
    for (int i = 0; i < maxNodes; ++i)
    {
        const auto now = m.at (p, i, far);
        CHECK (std::abs (now.x - before[(size_t) i].x) < 1e-6 && std::abs (now.y - before[(size_t) i].y) < 1e-6);
    }
}

TEST (chanceMotion, "the random wave, FM and AM are smooth, stay in the field, and are the same each time")
{
    auto p = startingPatch();
    p.x.wave = Wave::Random;
    p.x.fm = p.x.am = p.y.fm = p.y.am = 1.0f;
    p.x.amp = p.y.amp = 1.0f;
    Motion m, again;
    m.restart (p, 1.0, 120.0);
    again.restart (p, 1.0, 120.0);
    auto widest = 0.0;
    for (int i = 0; i < maxNodes; ++i)
        for (int t = 0; t < 40000; ++t)
        {
            const auto a = m.at (p, i, t / 100.0), b = m.at (p, i, t / 100.0 + 1.0 / ticksPerBeat);
            CHECK (std::abs (a.x) <= 1.0 && std::abs (a.y) <= 1.0);
            CHECK (std::hypot (a.x - b.x, a.y - b.y) < 0.05);
            widest = std::max (widest, std::abs (a.x));
        }
    CHECK (widest > 0.9);
    CHECK (m.at (p, 5, 901.3).x == again.at (p, 5, 901.3).x);
    auto other = p;
    other.x.seed = 8;
    CHECK (m.at (other, 5, 901.3).x != m.at (p, 5, 901.3).x);
}

TEST (fmApart, "FM moves nodes away from each other, and never strays more than a cycle")
{
    auto p = startingPatch();
    p.x.phase = 0.0f; // all in one place without it
    Motion m;
    m.restart (p, 1.0, 120.0);
    CHECK (m.at (p, 0, 10.0).x == m.at (p, 7, 10.0).x);
    p.x.fm = 0.5f;
    CHECK (std::abs (m.at (p, 0, 10.0).x - m.at (p, 7, 10.0).x) > 0.01);
}

//== Crossings

TEST (crossings, "a wire is hit along its length and nowhere else")
{
    Wire w;
    w.softX = w.loudX = 0.0f;
    w.softY = -0.5f;
    w.loudY = 0.5f;
    auto c = crossing ({ -0.1, 0.25 }, { 0.3, 0.25 }, w);
    CHECK (c.hit && std::abs (c.when - 0.25) < 1e-9 && std::abs (c.where - 0.75) < 1e-9);
    CHECK (! crossing ({ -0.1, 0.6 }, { 0.3, 0.6 }, w).hit);   // past the loud end
    CHECK (! crossing ({ -0.1, -0.6 }, { 0.3, -0.6 }, w).hit); // past the soft end
    CHECK (! crossing ({ 0.1, 0.0 }, { 0.3, 0.0 }, w).hit);    // stops short
    CHECK (! crossing ({ 0.0, -0.4 }, { 0.0, 0.4 }, w).hit);   // along it
    const auto there = crossing ({ -0.1, 0.0 }, { 0.0, 0.0 }, w).hit, on = crossing ({ 0.0, 0.0 }, { 0.1, 0.0 }, w).hit;
    CHECK (there != on); // landing exactly on it counts once
}

TEST (oneWay, "a one-way wire is hit from one side only")
{
    Wire w;
    const auto right = crossing ({ -0.1, 0.0 }, { 0.1, 0.0 }, w), left = crossing ({ 0.1, 0.0 }, { -0.1, 0.0 }, w);
    CHECK (right.hit && left.hit && right.forward != left.forward);
    for (const auto d : { Direction::Forward, Direction::Backward })
    {
        w.direction = d;
        const auto a = crossing ({ -0.1, 0.0 }, { 0.1, 0.0 }, w).hit, b = crossing ({ 0.1, 0.0 }, { -0.1, 0.0 }, w).hit;
        CHECK (a != b && a == ((d == Direction::Forward) == right.forward));
    }
}

//== Notes

TEST (onTheSample, "without Quantize a note sounds when the wire is hit")
{
    auto p = pendulum();
    p.play (8.0);
    const auto ons = p.ons();
    CHECK (ons.size() == 4);
    if (ons.size() != 4)
        return;
    const long long expected[] { 12000, 36000, 108000, 132000 };
    for (size_t i = 0; i < 4; ++i)
        CHECK (std::abs (ons[i].sample - expected[i]) <= 1);
    CHECK (ons[0].velocity == 75); // the middle of 30 to 120
    p.stop();
    CHECK (p.paired());
}

TEST (velocity, "where a wire is hit sets the velocity, and swapped limits still work")
{
    auto p = pendulum();
    p.patch.wires[0].softY = 0.0f; // hit right at the soft end
    p.patch.wires[0].loudY = 0.8f;
    p.play (1.0);
    p.patch.wires[0].softY = -0.8f;
    p.patch.wires[0].loudY = 0.0f;
    p.settings.velocityMin = 120;
    p.settings.velocityMax = 30;
    p.play (1.0);
    CHECK (p.ons().size() == 2 && p.ons()[0].velocity == 30 && p.ons()[1].velocity == 120);
}

TEST (quantize, "Quantize waits for the grid line, and Strength says how much of the way")
{
    for (const auto strength : { 0.0f, 0.5f, 1.0f })
    {
        auto p = pendulum();
        p.patch.wires[0].softX = p.patch.wires[0].loudX = 0.6f; // at beat 0.6
        p.settings.grid = 0.25;
        p.settings.strength = strength;
        p.play (1.0);
        CHECK (p.ons().size() == 1);
        if (! p.ons().empty())
            CHECK (std::abs (p.ons()[0].sample - (long long) std::llround ((0.6 + strength * 0.15) * 24000.0)) <= 1);
    }
}

TEST (oncePerStep, "a node plays once in each step of the grid")
{
    auto p = pendulum();
    p.patch.wireCount = 3;
    for (int w = 0; w < 3; ++w)
        p.patch.wires[(size_t) w].softX = p.patch.wires[(size_t) w].loudX = 0.51f + 0.05f * (float) w;
    p.play (1.0);
    CHECK (p.ons().size() == 3);
    auto q = pendulum();
    q.patch = p.patch;
    q.settings.grid = 0.25;
    q.play (1.0);
    CHECK (q.ons().size() == 1);
}

TEST (chance, "Chance drops notes, the same ones each time")
{
    size_t counts[3];
    int i = 0;
    for (const auto chance : { 0.0f, 0.5f, 1.0f })
    {
        std::vector<Heard> first;
        for (int pass = 0; pass < 2; ++pass)
        {
            auto p = pendulum();
            p.patch.wires[0].chance = chance;
            p.play (1600.0, 2048);
            if (pass == 0)
                first = p.heard;
            else
                CHECK (first == p.heard);
            counts[i] = p.ons().size();
        }
        ++i;
    }
    CHECK (counts[0] == 0 && counts[2] == 800);
    CHECK (counts[1] > 340 && counts[1] < 460);
}

TEST (lengths, "Length, the wire and Motion set how long a note lasts")
{
    const auto lengthOf = [] (float stretch, float motion, int cycle)
    {
        auto p = pendulum();
        p.patch.wires[0].stretch = stretch;
        p.settings.motion = motion;
        p.patch.x.freq = freqOfCycle (cycle);
        p.play (16.0);
        return p.ons().empty() ? 0LL : p.ons()[0].length;
    };
    CHECK (lengthOf (0.0f, 0.0f, 8) == 6000);
    CHECK (lengthOf (1.0f, 0.0f, 8) == 12000 && lengthOf (-2.0f, 0.0f, 8) == 1500);
    CHECK (lengthOf (0.0f, 1.0f, 8) == 3600); // one unit a beat, against the usual 0.6
    CHECK (lengthOf (0.0f, 1.0f, 5) > lengthOf (0.0f, 1.0f, 8));
    CHECK (lengthOf (0.0f, 0.0f, 5) == 6000);
}

TEST (samePitch, "two nodes on one pitch at once make one note, the louder")
{
    auto p = pendulum();
    p.patch.wireCount = 2;
    p.patch.nodeCount = 2; // both nodes in the same place
    p.patch.wires[0].softY = -0.8f;
    p.patch.wires[0].loudY = 0.8f;
    p.patch.wireCount = 1;
    p.play (1.0);
    CHECK (p.ons().size() == 1);
    auto q = pendulum();
    q.patch.wires[0].stretch = 2.0f;
    q.settings.length = 4.0; // still sounding when the next comes
    q.play (12.0);
    q.stop();
    CHECK (q.ons().size() == 6 && q.paired() && q.inOrder());
}

TEST (muted, "a muted node plays nothing")
{
    auto p = pendulum();
    p.patch.nodes[0].muted = true;
    p.play (8.0);
    CHECK (p.heard.empty());
}

TEST (pitches, "the wire's pitch is added and brought back into the scale")
{
    auto p = pendulum();
    p.patch.nodes[0].step = 1;     // Eb
    p.patch.wires[0].pitch = 12;
    p.settings.transpose = 2;
    p.play (1.0);
    CHECK (p.ons().size() == 1 && p.ons()[0].pitch == 77);
    auto q = pendulum();
    q.patch.wires[0].pitch = 4;    // E isn't in C minor pentatonic
    q.play (1.0);
    CHECK (q.ons().size() == 1 && q.ons()[0].pitch == 63);
}

//== Rails

// The pendulum with a rail for its wire: in at beat 0.4 and out at 0.6, then back at 1.4.
Player railed (float width = 0.2f)
{
    auto p = pendulum();
    p.patch.wires[0].width = width;
    placeRail (p.patch.wires[0], true, 0.5f);
    return p;
}

TEST (railHolds, "a note starts when a node enters a rail, and rings for Length after it leaves")
{
    auto p = railed();
    p.play (4.0);
    const auto ons = p.ons();
    CHECK (ons.size() == 2 && std::abs (ons[0].sample - 9600) <= 1 && std::abs (ons[1].sample - 33600) <= 1);
    for (const auto& h : ons)
        CHECK (std::abs (h.length - (4800 + 6000)) <= 25); // inside, and a sixteenth
    CHECK (p.heard.size() == 4 && ! p.heard[1].on && std::abs (p.heard[1].sample - 20400) <= 25 && p.paired());

    auto turns = railed (0.6f); // from 0.6 to 1.2 is out of the field: it turns round inside
    placeRail (turns.patch.wires[0], true, 0.9f);
    CHECK (turns.patch.wires[0].softX == 0.7f);
    turns.play (4.0);
    CHECK (turns.ons().size() == 1 && std::abs (turns.ons()[0].sample - 9600) <= 1 && std::abs (turns.ons()[0].length - (28800 + 6000)) <= 25);

    auto late = railed(); // Quantize starts it after the node has left
    late.settings.grid = 1.0;
    late.play (1.5);
    CHECK (late.ons().size() == 1 && late.ons()[0].sample == 24000 && late.ons()[0].length == 6000);

    auto level = pendulum(); // up and down through a level one, from the bottom at its loud, left side
    std::swap (level.patch.x, level.patch.y);
    level.patch.wires[0].width = 0.2f;
    placeRail (level.patch.wires[0], false, 0.5f);
    level.play (4.0);
    CHECK (level.ons().size() == 2 && level.ons()[0].velocity == 75 && std::abs (level.ons()[0].length - 10800) <= 25);
}

TEST (railLine, "a rail with no width is hit and let go at once, as a wire is")
{
    auto line = railed (0.0f), wire = pendulum();
    wire.patch.wires[0].softY = -0.99f;
    wire.patch.wires[0].loudY = 0.99f;
    line.play (16.0);
    wire.play (16.0);
    CHECK (line.heard == wire.heard && line.ons()[0].length == 6000);
    auto slanted = pendulum(), wide = pendulum(); // width is only a rail's
    wide.patch.wires[0].width = 0.5f;
    slanted.play (16.0);
    wide.play (16.0);
    CHECK (slanted.heard == wide.heard);
}

TEST (railSides, "a one-way rail is entered from one side only, and left by either")
{
    for (const auto d : { Direction::Forward, Direction::Backward })
    {
        auto p = railed();
        p.patch.wires[0].direction = d;
        p.play (4.0);
        CHECK (p.ons().size() == 1 && std::abs (p.ons()[0].sample - (d == Direction::Forward ? 33600 : 9600)) <= 1); // Forward is from the right
    }
}

TEST (hitsShown, "the window hears of every hit, the skipped ones too, with how long it rings")
{
    auto p = railed();
    p.block (10000);
    CHECK (p.engine.numHits() == 1 && ! p.engine.hits()[0].missed && ! p.engine.hits()[0].forward && std::abs (p.engine.hits()[0].inside - 0.2f) < 0.002f
           && p.engine.hits()[0].rings == 0.25f && std::abs (p.engine.hits()[0].where - 0.5f) < 1.0e-3f);
    auto never = railed();
    never.patch.wires[0].chance = 0.0f;
    never.block (10000);
    CHECK (never.engine.numHits() == 1 && never.engine.hits()[0].missed && never.heard.empty());
}

//== Notes in

TEST (latch, "a note in moves everything, stays, and is forgotten on stop and start")
{
    auto p = pendulum();
    p.block (512, { { 100, 62 } });
    p.play (1.9);
    CHECK (p.ons().size() == 2 && p.ons()[0].pitch == 62 && p.ons()[1].pitch == 62);
    p.playing = false;
    p.block (512);
    p.ppq = 0.0;
    p.playing = true;
    p.heard.clear();
    p.play (1.0);
    CHECK (p.ons().size() == 1 && p.ons()[0].pitch == 60);
}

TEST (latchOnTheLine, "a key change on the bar line applies to notes snapped to that line")
{
    auto p = pendulum();
    p.settings.grid = 1.0; // hit at 0.5, sounds at 1
    p.play (0.9999, 24000);
    const auto left = (int) (24000 - p.now);
    p.block (512, { { left, 65 } });
    CHECK (p.ons().size() == 1 && p.ons()[0].sample == 24000 && p.ons()[0].pitch == 65);
}

//== The song

TEST (blockSizes, "the same notes to the sample at any block size")
{
    std::vector<Heard> first;
    for (const auto size : { 64, 1, 441, 512, 2048 })
    {
        Player p;
        p.patch.wires[0].chance = 0.7f;
        p.patch.x.variation = 0.6f;
        p.patch.spin = 3;
        p.patch.bunch = 3;
        p.patch.loose = 0.7f;
        p.patch.harmony.follow = 0.5f;
        addWire (p.patch, 0.1f);
        addWire (p.patch, -0.1f);
        p.patch.wires[1].width = 0.5f;
        turnWire (p.patch.wires[1]);
        p.patch.wires[2].part = Part::Chord;
        p.patch.wires[3].part = Part::Bass;
        p.bpm = 137.0;
        p.play (24.0, size);
        p.stop();
        if (first.empty())
            first = p.heard;
        CHECK (p.heard.size() > 40);
        CHECK (p.ons().size() == (size_t) std::count_if (first.begin(), first.end(), [] (const Heard& h) { return h.on; }));
        size_t i = 0;
        for (const auto& h : first)
        {
            if (i >= p.heard.size())
                break;
            const auto& o = p.heard[i++];
            CHECK (h.on == o.on && h.pitch == o.pitch && std::abs (h.sample - o.sample) <= 1);
        }
    }
}

TEST (startAnywhere, "starting at bar 17 gives what playing through it gave")
{
    Player through, from;
    through.patch.y.variation = from.patch.y.variation = 0.4f;
    through.play (80.0);
    from.ppq = 64.0;
    from.play (16.0);
    std::vector<std::pair<long long, int>> a, b;
    for (const auto& h : through.ons())
        if (h.sample >= 68 * 24000)
            a.push_back ({ h.sample - 64 * 24000, h.pitch });
    for (const auto& h : from.ons())
        if (h.sample >= 4 * 24000)
            b.push_back ({ h.sample, h.pitch });
    CHECK (a.size() > 10 && a == b);
}

TEST (loops, "each pass of a loop plays the same notes, those on the loop point included")
{
    Player p;
    p.patch.x.freq = freqOfCycle (8);
    p.patch.y.freq = freqOfCycle (8);
    std::vector<size_t> perPass;
    for (int pass = 0; pass < 6; ++pass)
    {
        const auto before = p.ons().size();
        p.ppq = 0.0;
        p.play (4.0);
        perPass.push_back (p.ons().size() - before);
    }
    for (size_t i = 2; i < perPass.size(); ++i)
        CHECK (perPass[i] == perPass[1] && perPass[1] > 4);
    p.stop();
    CHECK (p.paired());
}

TEST (runs, "Run carries on from where the song stopped, and off is silent")
{
    Player p;
    p.settings.run = true;
    p.play (8.0);
    p.playing = false;
    const auto before = p.ons().size();
    for (int i = 0; i < 400; ++i)
        p.block (512);
    CHECK (p.ons().size() > before + 10);
    p.stop();
    const auto after = p.heard.size();
    CHECK (p.paired());
    p.play (8.0);
    CHECK (p.heard.size() == after);
}

TEST (free, "running free, the nodes carry on through a loop, a stop and a start")
{
    Player p;
    p.settings.free = true;
    p.patch.x.freq = freqOfCycle (3); // six bars, over a one bar loop
    p.patch.wires[0].chance = 0.6f;
    std::vector<std::vector<int>> passes;
    for (int pass = 0; pass < 6; ++pass)
    {
        const auto before = p.engine.nodeAt (p.patch, 3);
        p.ppq = 0.0;
        p.block (1);
        const auto after = p.engine.nodeAt (p.patch, 3);
        if (pass > 0)
            CHECK (std::hypot (after.x - before.x, after.y - before.y) < 1.0e-3);
        const auto count = p.ons().size();
        p.play (3.999);
        std::vector<int> pitches;
        for (size_t i = count; i < p.ons().size(); ++i)
            pitches.push_back (p.ons()[i].node);
        passes.push_back (pitches);
    }
    CHECK (passes[1] != passes[2] || passes[2] != passes[3]);
    p.playing = false;
    const auto stopped = p.engine.nodeAt (p.patch, 3);
    p.ppq = 64.0;
    p.block (512);
    const auto moved = p.engine.nodeAt (p.patch, 3);
    CHECK (std::hypot (moved.x - stopped.x, moved.y - stopped.y) < 1.0e-6 && p.paired());

    // Switched off, they line up with the song again.
    p.settings.free = false;
    p.block (512);
    Player song;
    song.patch = p.patch;
    song.playing = false;
    song.ppq = 64.0;
    song.block (512);
    CHECK (std::abs (p.engine.nodeAt (p.patch, 3).x - song.engine.nodeAt (p.patch, 3).x) < 1.0e-9);
}

TEST (newSound, "a new sound drops waiting notes, and what sounds finishes")
{
    auto p = pendulum();
    p.settings.grid = 1.0;
    p.play (0.75); // hit, and waiting for beat 1
    p.engine.newPatch();
    p.patch.wireCount = 0;
    p.play (4.0);
    CHECK (p.heard.empty());
    auto q = pendulum();
    q.settings.length = 1.0;
    q.play (0.75);
    q.engine.newPatch();
    q.patch.wireCount = 0;
    q.play (4.0);
    CHECK (q.heard.size() == 2 && q.paired() && q.heard[1].sample - q.heard[0].sample == 24000);
}

TEST (anything, "1,000 random patches, stopped, looped and changed at random, leave nothing sounding")
{
    Rng rng (99);
    const double grids[] { 0.0, 0.25, 1.0 / 6.0, 1.0 };
    size_t notes = 0;
    for (int i = 0; i < 1000; ++i)
    {
        Player p;
        p.patch = randomPatch (rng);
        p.bpm = 60.0 + rng.uniform() * 140.0;
        for (int b = 0; b < 60; ++b)
        {
            if (rng.range (0, 9) == 0)
                p.ppq = rng.uniform() * 64.0;
            if (rng.range (0, 14) == 0)
                p.playing = ! p.playing;
            if (rng.range (0, 14) == 0)
                p.settings.run = ! p.settings.run;
            if (rng.range (0, 9) == 0)
                p.settings.grid = grids[rng.range (0, 3)];
            if (rng.range (0, 14) == 0)
                p.settings.free = ! p.settings.free;
            if (rng.range (0, 9) == 0)
            {
                p.patch = randomPatch (rng);
                p.engine.newPatch();
            }
            if (rng.range (0, 9) == 0)
                p.settings.speed = 0.25 + rng.uniform() * 3.75;
            p.settings.motion = rng.uniform();
            p.block (rng.range (1, 4096), { { 0, rng.range (0, 127) } });
        }
        p.stop();
        notes += p.ons().size();
        CHECK (p.paired());
        CHECK (p.inOrder());
        for (const auto& h : p.heard)
            CHECK (h.pitch >= 0 && h.pitch <= 127 && (! h.on || (h.velocity >= 1 && h.velocity <= 127)));
    }
    CHECK (notes > 7000);
}

//== Chords

// The pendulum over a chord wire: C minor, then F minor, a bar each.
Player chords()
{
    auto p = pendulum();
    p.patch.scale = 2;
    p.patch.harmony.fromNodes = false;
    p.patch.harmony.count = 2;
    p.patch.harmony.degrees = { 0, 3 };
    p.patch.harmony.chordHold = p.patch.harmony.bassHold = 1.0f;
    p.patch.wires[0].part = Part::Chord;
    return p;
}

std::vector<int> pitchesAt (const std::vector<Heard>& ons, long long sample)
{
    std::vector<int> v;
    for (const auto& h : ons)
        if (std::abs (h.sample - sample) <= 1)
            v.push_back (h.pitch);
    std::sort (v.begin(), v.end());
    return v;
}

TEST (voicings, "chords are thirds in the scale, kept around the root, with no note twice")
{
    Harmony h;
    Voicing v;
    CHECK (voiceChord (2, h, 0, v) == 3 && v[0] == -5 && v[1] == 0 && v[2] == 3); // G, C, Eb
    for (int scale = 0; scale < (int) scales.size(); ++scale)
        for (int degree = 0; degree < 12; ++degree)
            for (int voices = fewestVoices; voices <= mostVoices; ++voices)
                for (const auto open : { false, true })
                {
                    h.voices = voices;
                    h.open = open;
                    const auto n = voiceChord (scale, h, degreeOfStep (scale, degree - 12), v);
                    std::sort (v.begin(), v.begin() + n);
                    CHECK (n == voices && std::adjacent_find (v.begin(), v.begin() + n) == v.begin() + n && v[0] >= -7 && v[(size_t) n - 1] <= 40);
                    for (int i = 0; i < n; ++i)
                        CHECK (scale == 11 || snapToScale (scale, v[(size_t) i]) == v[(size_t) i]);
                }
    h.lasts = 1;
    h.count = 3;
    CHECK (chordIndexAt (h, 0.0) == 0 && chordIndexAt (h, 3.99) == 0 && chordIndexAt (h, 4.0) == 1 && chordIndexAt (h, 12.0) == 0 && chordIndexAt (h, -0.5) == 2);
}

TEST (chordsOnTheLine, "a chord wire plays the chord of the moment, on its line, held to the next")
{
    auto p = chords();
    p.play (16.0);
    const auto ons = p.ons();
    CHECK (ons.size() == 12);
    CHECK ((pitchesAt (ons, 0) == std::vector<int> { 55, 60, 63 }) && (pitchesAt (ons, 96000) == std::vector<int> { 53, 56, 60 }));
    CHECK (pitchesAt (ons, 192000) == pitchesAt (ons, 0) && pitchesAt (ons, 288000).size() == 3);
    for (const auto& h : ons)
        CHECK (std::abs (h.length - 96000) <= 1);
    p.stop();
    CHECK (p.paired());

    auto twice = chords(); // two strikes a chord, with the bass under it
    twice.patch.x.freq = freqOfCycle (10); // back every two beats
    twice.patch.harmony.chordStrikes = 1;
    twice.patch.wires[(size_t) twice.patch.wireCount++] = twice.patch.wires[0];
    twice.patch.wires[1].part = Part::Bass;
    twice.play (8.0);
    CHECK (pitchesAt (twice.ons(), 48000).size() == 3 && pitchesAt (twice.ons(), 96000).size() == 4 && pitchesAt (twice.ons(), 96000)[0] == 29);

    auto missed = chords(); // out of every node's reach: the opening chord and no more
    missed.patch.wires[0].softX = missed.patch.wires[0].loudX = 0.999f;
    missed.patch.x.amp = 0.5f;
    missed.play (16.0);
    CHECK (missed.ons().size() == 3);
}

TEST (railChord, "a chord rail is struck again while a node stays inside")
{
    const auto strikes = [] (float width)
    {
        auto p = chords();
        p.patch.harmony.lasts = 0; // every two beats
        p.patch.x.freq = freqOfCycle (4); // 16 beats from side to side
        p.patch.wires[0].width = width;
        placeRail (p.patch.wires[0], true, 0.6f);
        p.play (16.0);
        p.stop();
        CHECK (p.paired());
        return p.ons().size() / 3;
    };
    CHECK (strikes (0.0f) == 3 && strikes (0.8f) == 4); // at 0, then after 2.4 and 5.6; or at 0, 2, 4 and 6
}

TEST (chordsFromNodes, "a chord is built on the pitch of the node that hit the wire, and the bass fits it")
{
    auto p = chords();
    p.patch.harmony.fromNodes = true;
    p.patch.nodes[0].step = 3 - 7; // F, below the root
    p.play (4.0);
    p.patch.nodes[0].step = 7 + 4; // G, more than an octave up
    p.play (4.0);
    CHECK ((pitchesAt (p.ons(), 0) == std::vector<int> { 53, 56, 60 }) && (pitchesAt (p.ons(), 96000) == std::vector<int> { 55, 58, 62 }));

    // Two nodes: the first hits only the chord's wire, the second only the bass's.
    auto two = chords();
    two.patch.harmony.fromNodes = true;
    two.patch.nodeCount = 2;
    two.patch.y.amp = 1.0f;
    two.patch.y.freq = 0.0f;
    two.patch.x.freq = freqOfCycle (10);
    two.patch.wires[(size_t) two.patch.wireCount++] = two.patch.wires[0];
    two.patch.wires[1].part = Part::Bass;
    two.patch.nodes[0].step = 0;
    two.patch.nodes[1].step = 0;
    two.play (4.5);
    CHECK (pitchesAt (two.ons(), 0)[0] == 36); // C, two octaves under the chord
    for (const auto step : { 1, 2, 3, 4, 5, 6 })
    {
        auto q = chords(); // the bass alone plays its node's own note
        q.patch.harmony.fromNodes = true;
        q.patch.wires[0].part = Part::Bass;
        q.patch.nodes[0].step = step;
        q.play (1.0);
        CHECK (q.ons().size() == 1 && (q.ons()[0].pitch - 60 - stepToSemitones (2, step)) % 12 == 0 && q.ons()[0].pitch < 41);
    }

    // The melody follows a node's chord too, from the same moment on.
    auto f = chords();
    f.patch.harmony.fromNodes = true;
    f.patch.harmony.follow = 1.0f;
    f.patch.nodes[0].step = 4; // G minor: G, Bb and D
    f.patch.wires[(size_t) f.patch.wireCount++] = pendulum().patch.wires[0];
    f.patch.wires[1].pitch = 1; // G# goes to G
    f.play (8.0);
    int melody = 0;
    for (const auto& h : f.ons())
        if (h.length < 48000)
        {
            ++melody;
            CHECK (h.pitch % 12 == 7);
        }
    CHECK (melody == 4);
}

TEST (chordsRestart, "a jump or a new sound ends the old chord and plays the new one at once")
{
    auto p = chords();
    p.play (5.0);
    p.patch.harmony.degrees = { 4, 5 };
    p.engine.newPatch();
    p.block (512);
    const auto at = p.heard.size();
    CHECK (at > 6 && p.heard[at - 1].on && p.heard[at - 1].sample == 120000 && std::abs (p.heard[at - 1].length - 72000) <= 1);
    int sounding = 0;
    for (const auto& h : p.heard)
        sounding += h.on ? 1 : -1;
    CHECK (sounding == 3);
    p.ppq = 1.0;
    p.block (512);
    sounding = 0;
    for (const auto& h : p.heard)
        sounding += h.on ? 1 : -1;
    CHECK (sounding == 3);
    p.stop();
    CHECK (p.paired());
}

TEST (melodyFollows, "Follow moves the melody to the chord, Lift takes it up, and a held key is left alone")
{
    auto p = pendulum();
    p.patch.scale = 2;
    p.patch.nodes[0].step = 1; // D, next to C and Eb
    p.patch.harmony.fromNodes = false;
    p.patch.harmony.follow = 1.0f;
    p.patch.harmony.lift = 1;
    p.patch.harmony.count = 1;
    p.play (8.0);
    CHECK (p.ons().size() == 4);
    for (const auto& h : p.ons())
        CHECK (h.pitch == 75);

    auto held = chords(); // C under a held C
    held.patch.harmony.count = 1;
    held.patch.wires[(size_t) held.patch.wireCount++] = pendulum().patch.wires[0];
    held.play (8.0);
    int above = 0;
    for (const auto& h : held.ons())
        above += h.pitch == 72 ? 1 : 0;
    CHECK (above == 4 && held.ons().size() == 10);
    held.stop();
    CHECK (held.paired());
}

TEST (spins, "Spin turns the field the way it says, keeps nodes inside, and carries on when changed")
{
    auto p = startingPatch();
    p.x.amp = p.y.amp = 1.0f;
    for (int spin = -fastestSpin; spin <= fastestSpin; ++spin)
    {
        p.spin = spin;
        Motion m;
        m.restart (p, 1.0, 120.0);
        auto plain = p;
        plain.spin = 0;
        Motion still;
        still.restart (plain, 1.0, 120.0);
        for (double beat = 0.0; beat < 70.0; beat += 0.13)
        {
            const auto a = m.at (p, 3, beat);
            CHECK (std::abs (a.x) <= 1.0 + 1.0e-9 && std::abs (a.y) <= 1.0 + 1.0e-9);
            if (spin == 0)
                CHECK (a.x == still.at (plain, 3, beat).x);
        }
        const auto before = m.at (p, 5, 1234.5);
        p.spin = -spin + 1 > fastestSpin ? 0 : -spin + 1;
        m.update (p, 0.5, 120.0, 1234.5);
        const auto after = m.at (p, 5, 1234.5);
        CHECK (std::abs (before.x - after.x) < 1.0e-6 && std::abs (before.y - after.y) < 1.0e-6);
    }
    const auto right = Turn (0.25) ({ 0.0, 1.0 }); // a quarter turn clockwise takes the top to the right
    CHECK (std::abs (right.x - 1.0) < 1.0e-9 && std::abs (right.y) < 1.0e-9);
}

//== Bunches

TEST (bunches, "a bunch strikes a wire as one loose chord, on the grid or off it, and solo nodes keep apart")
{
    for (const auto grid : { 0.0, 0.25 })
    {
        auto p = pendulum();
        p.settings.grid = grid;
        p.patch.x.phase = 0.7f;
        p.patch.nodeCount = 5;
        p.patch.bunch = 4;
        p.patch.solo = 1;
        p.patch.loose = 0.5f;
        for (int n = 0; n < 5; ++n)
            p.patch.nodes[(size_t) n].step = n * 2;
        p.play (32.0);
        int chords = 0;
        std::set<long long> gaps;
        const auto ons = p.ons();
        for (size_t i = 0; i < ons.size(); ++i)
            if (ons[i].node == 1)
            {
                std::set<int> nodes;
                for (const auto& h : ons)
                    if (h.node > 1 && h.sample >= ons[i].sample && h.sample < ons[i].sample + 7200) // 150 ms
                    {
                        nodes.insert (h.node);
                        gaps.insert (h.sample - ons[i].sample);
                    }
                chords += nodes.size() == 3 ? 1 : 0;
                if (grid > 0.0)
                    CHECK (ons[i].sample % 6000 <= 1 || ons[i].sample % 6000 >= 5999);
            }
        CHECK (chords >= 14 && gaps.size() > 4 && *gaps.rbegin() > 1000); // together, not at once, and not always alike
        p.stop();
        CHECK (p.paired());
    }
    auto lifted = pendulum();
    lifted.patch.nodeCount = 4;
    lifted.patch.bunch = 3;
    lifted.patch.solo = 1;
    lifted.patch.harmony.lift = 1;
    lifted.play (8.0);
    for (const auto& h : lifted.ons())
        CHECK (h.pitch == (h.node == 0 ? 72 : 60)); // only the melody goes up
}

//== Wires by hand

Patch oldWires() // as projects from before rails have them
{
    auto p = startingPatch();
    for (int w = 0; w < 2; ++w)
        p.wires[(size_t) w] = { w == 0 ? -0.55f : 0.55f, -0.95f, w == 0 ? -0.55f : 0.55f, 0.95f };
    return p;
}

TEST (grabs, "an end is picked before a body, and nothing further than the reach")
{
    const auto p = oldWires();
    CHECK (grabAt (p, -0.55f, -0.94f, 300, 200, 9).part == WirePart::Soft);
    CHECK (grabAt (p, 0.55f, 0.94f, 300, 200, 9).part == WirePart::Loud && grabAt (p, 0.55f, 0.94f, 300, 200, 9).wire == 1);
    CHECK (grabAt (p, 0.57f, 0.1f, 300, 200, 9).part == WirePart::Body);
    CHECK (grabAt (p, 0.0f, 0.0f, 300, 200, 9).wire == -1);
}

TEST (wireEdits, "wires stay in the field, keep their shape when moved, and never get too short")
{
    Rng rng (3);
    auto p = oldWires();
    for (int i = 0; i < 20000; ++i)
    {
        auto& w = p.wires[(size_t) rng.range (0, 1)];
        const auto before = w.length();
        const auto body = rng.range (0, 1) == 0;
        if (body)
            moveBody (w, rng.bipolar() * 3.0f, rng.bipolar() * 3.0f);
        else
            moveEnd (w, rng.range (0, 1) ? WirePart::Soft : WirePart::Loud, rng.bipolar() * 1.5f, rng.bipolar() * 1.5f);
        CHECK (! body || std::abs (w.length() - before) < 1.0e-3f);
        CHECK (w.length() >= shortestWire * 0.98f);
        for (const auto v : { w.softX, w.softY, w.loudX, w.loudY })
            CHECK (std::abs (v) <= 1.0f + 1.0e-5f);
    }
}

TEST (railGrabs, "a picked rail has two handles, and the narrower of two rails is picked")
{
    auto p = startingPatch(); // 0.24 wide at -0.55, 0.08 at 0.55
    CHECK (grabAt (p, -0.45f, 0.5f, 300, 200, 9).wire == 0 && grabAt (p, -0.45f, 0.5f, 300, 200, 9).part == WirePart::Body);
    CHECK (grabAt (p, -0.43f, -handlesAt, 300, 200, 9, 0).part == WirePart::HighEdge && grabAt (p, -0.67f, -handlesAt, 300, 200, 9, 0).part == WirePart::LowEdge);
    CHECK (grabAt (p, -0.43f, -handlesAt, 300, 200, 9, 1).part == WirePart::Body && grabAt (p, 0.0f, 0.0f, 300, 200, 9).wire == -1);
    setWidth (p.wires[0], 0.8f);
    placeRail (p.wires[1], true, -0.5f);
    CHECK (grabAt (p, -0.5f, 0.5f, 300, 200, 9).wire == 1 && grabAt (p, -0.3f, 0.5f, 300, 200, 9).wire == 0);
    setWidth (p.wires[1], 0.0f);
    CHECK (grabAt (p, -0.5f + 10.0f / 300.0f, -handlesAt, 300, 200, 9, 1).part == WirePart::HighEdge);
}

TEST (railEdits, "rails stay rails and inside the field, however they're moved, widened and turned")
{
    Rng rng (8);
    auto p = startingPatch();
    auto& w = p.wires[0];
    for (int i = 0; i < 20000; ++i)
    {
        switch (rng.range (0, 2))
        {
            case 0: moveBody (w, rng.bipolar() * 3.0f, rng.bipolar() * 3.0f); break;
            case 1: setWidth (w, rng.bipolar() * 1.5f); break;
            default: turnWire (w); break;
        }
        CHECK (w.isRail() && w.isUpright() != w.isLevel() && w.width >= 0.0f && w.width <= widestRail && std::abs (w.middle()) + w.half() <= 1.0f + 1.0e-5f);
    }
    auto old = oldWires().wires[1]; // the rail that's most like it
    turnWire (old);
    CHECK (old.isUpright() && old.middle() == 0.55f && old.width == 0.0f);
    turnWire (old);
    CHECK (old.isLevel() && old.middle() == 0.55f);
    CHECK (std::abs (widestGap (startingPatch()) - 0.04f) < 0.01f && widestGap ({}) == 0.0f);
}

TEST (wireCount, "rails can be added up to eight, and removed from the middle")
{
    auto p = startingPatch();
    for (int i = 2; i < maxWires; ++i)
        CHECK (addWire (p, (float) i * 0.1f) == i);
    CHECK (addWire (p, 0.0f) == -1 && p.wireCount == maxWires);
    const auto third = p.wires[2];
    removeWire (p, 1);
    CHECK (p.wireCount == maxWires - 1 && p.wires[1] == third);
    removeWire (p, 99);
    CHECK (p.wireCount == maxWires - 1);
}

TEST (allocates, "playing never allocates")
{
    Player p;
    p.patch.nodeCount = maxNodes;
    p.patch.wires[0].part = Part::Chord;
    p.patch.spin = 4;
    const NoteIn note { 3, 64 };
    allocations = 0;
    countAllocations = true;
    for (int i = 0; i < 500; ++i)
    {
        p.engine.process ({ i * 512 * p.beatsPerSample(), 120.0, i % 90 != 0 }, p.settings, p.patch, &note, i % 50 == 0 ? 1 : 0, 512);
        if (i % 100 == 0)
            p.engine.newPatch();
    }
    countAllocations = false;
    CHECK (allocations == 0);
}

TEST (speed, "the busiest patch takes under 1% of a core")
{
    Rng rng (5);
    Player p;
    p.patch = randomPatch (rng);
    p.patch.nodeCount = maxNodes;
    p.patch.wireCount = maxWires;
    p.patch.x.freq = p.patch.y.freq = 1.0f;
    p.patch.x.wave = p.patch.y.wave = Wave::Random;
    p.patch.x.fm = p.patch.y.fm = p.patch.x.am = p.patch.y.am = 1.0f;
    p.patch.spin = 5;
    for (auto& w : p.patch.wires)
    {
        w.chance = 1.0f;
        w.width = 0.3f;
        placeRail (w, rng.range (0, 1) == 0, rng.bipolar());
    }
    p.settings.speed = 4.0;
    p.bpm = 180.0;
    const auto started = std::chrono::steady_clock::now();
    constexpr double seconds = 60.0;
    for (int i = 0; i < (int) (seconds * sr / 512.0); ++i)
    {
        p.engine.process ({ p.ppq, p.bpm, true }, p.settings, p.patch, nullptr, 0, 512);
        p.ppq += 512 * p.beatsPerSample();
    }
    const auto took = std::chrono::duration<double> (std::chrono::steady_clock::now() - started).count();
    std::printf ("      %.2f%% of a core\n", 100.0 * took / seconds);
    CHECK (took / seconds < 0.01);
}

} // namespace

int main() { return runTests(); }
