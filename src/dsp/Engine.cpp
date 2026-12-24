#include "Engine.h"

#include "Rng.h"

#include <limits>

namespace fd17
{

namespace
{
constexpr int64_t never = std::numeric_limits<int64_t>::max();

int64_t sampleAt (double beats, double beatsPerSample) // the first sample at or after it
{
    return (int64_t) std::ceil (beats / beatsPerSample - 1.0e-4);
}
}

void Engine::emit (const NoteEvent& e)
{
    if (numOut < maxEvents)
        out[(size_t) numOut++] = e;
}

void Engine::end (int pitch, int64_t sample)
{
    auto& s = sounding[(size_t) pitch];
    emit ({ (int) sample, false, pitch, 0, s.node, 0, s.part });
    s = {};
    --numSounding;
}

void Engine::silence()
{
    numOut = numPlucked = 0;
    for (int pitch = 0; pitch < 128 && numSounding > 0; ++pitch)
        if (sounding[(size_t) pitch].on)
            end (pitch, 0);
    numWaiting = 0;
    active = false;
}

void Engine::wait (const Waiting& w)
{
    if (numWaiting == maxWaiting)
        return;
    auto i = numWaiting++;
    for (; i > 0; --i)
    {
        const auto& before = waiting[(size_t) i - 1];
        if (before.due < w.due
            || (before.due == w.due && (before.part != Part::Melody || w.part == Part::Melody) && (before.part != w.part || before.velocity >= w.velocity)))
            break;
        waiting[(size_t) i] = before;
    }
    waiting[(size_t) i] = w;
}

void Engine::show (const Hit& h)
{
    if (numPlucked < maxHits)
        plucked[(size_t) numPlucked++] = h;
}

// Known as soon as the node is in, since its way is, so every note starts with its end set
// and none can be left hanging. Looks ahead in steps too short for it to go out and back.
double Engine::leaves (const Patch& patch, int node, const Wire& wire, double entered) const
{
    const auto half = (double) wire.half(), middle = (double) wire.middle();
    if (half <= 0.0)
        return entered;
    const auto upright = wire.isUpright();
    const auto isInside = [&] (double beat)
    {
        const auto at = motion.at (patch, node, beat);
        return std::abs ((upright ? at.x : at.y) - middle) <= half;
    };
    const auto step = std::clamp (1.0 / (32.0 * std::max (1.0e-6, motion.quickest (node))), 1.0 / ticksPerBeat, 0.25);
    for (auto in = entered; in < entered + longestInside; in += step)
        if (! isInside (in + step))
        {
            auto gone = in + step;
            for (int i = 0; i < 10; ++i)
            {
                const auto between = 0.5 * (in + gone);
                (isInside (between) ? in : gone) = between;
            }
            return gone;
        }
    return entered + longestInside;
}

// The node closest to a wire of this part, which stands in for one that has hit it.
int Engine::nearestNode (const Patch& patch, Part part, double beat) const
{
    int best = 0;
    auto closest = 1.0e9;
    for (int n = 0; n < patch.nodeCount; ++n)
        if (! patch.nodes[(size_t) n].muted)
            for (int w = 0; w < patch.wireCount; ++w)
                if (const auto& wire = patch.wires[(size_t) w]; wire.part == part)
                {
                    const auto at = motion.at (patch, n, beat);
                    const auto dx = (double) wire.loudX - wire.softX, dy = (double) wire.loudY - wire.softY;
                    const auto along = std::clamp (((at.x - wire.softX) * dx + (at.y - wire.softY) * dy) / std::max (1.0e-9, dx * dx + dy * dy), 0.0, 1.0);
                    const auto away = std::hypot (at.x - wire.softX - along * dx, at.y - wire.softY - along * dy);
                    if (away < closest)
                    {
                        closest = away;
                        best = n;
                    }
                }
    return best;
}

// Plays the chord and the bass, when it's their time.
void Engine::strike (int64_t index, double start, double beatsPerSample, const Settings& settings, const Patch& patch)
{
    const auto& h = patch.harmony;
    const auto isOpening = std::exchange (opening, false);
    const auto anyNode = std::any_of (patch.nodes.begin(), patch.nodes.begin() + patch.nodeCount, [] (const Node& n) { return ! n.muted; });
    const auto beat = (double) index / ticksPerBeat;
    for (const auto part : { Part::Chord, Part::Bass }) // the bass goes with the chord
    {
        auto& pluck = plucks[(size_t) part];
        const auto apart = (int64_t) (strikeBeats (h, part) * ticksPerBeat);
        const auto since = ((index % apart) + apart) % apart;
        if (isOpening && anyNode && patch.has (part))
        {
            // The usual hit: past the middle of the wire.
            const auto low = std::min (settings.velocityMin, settings.velocityMax), high = std::max (settings.velocityMin, settings.velocityMax);
            pluck = { true, nearestNode (patch, part, beat), std::clamp ((int) std::lround (low + (high - low) * 0.6), 1, 127), 0, 0.0f };
            if (since > 0 && apart - since < ticksPerBeat / 4)
                continue; // so near the next one that it waits for that
        }
        else if (since > 0)
            continue;
        if (! std::exchange (pluck.on, false) && (beat >= pluck.until || ! patch.has (part)))
            continue;
        const auto beats = (double) (apart - since) / ticksPerBeat * strikeHold (h, part, pluck.stretch);
        Waiting w;
        w.due = std::max<int64_t> (0, sampleAt (beat - start, beatsPerSample));
        w.node = pluck.node;
        w.velocity = pluck.velocity;
        w.wirePitch = pluck.wirePitch;
        w.length = std::max ((int64_t) std::llround (0.005 * sampleRate), (int64_t) std::llround (beats / beatsPerSample));
        w.part = part;
        w.beat = beat;
        const auto nodeStep = patch.nodes[(size_t) pluck.node].step;
        if (part == Part::Chord || ! patch.has (Part::Chord))
            struckChord = degreeOfStep (patch.scale, nodeStep);
        w.chord = struckChord;
        for (int voice = 0, n = part == Part::Bass ? 1 : h.voices; voice < n; ++voice)
        {
            w.step = part == Part::Bass ? nodeStep : voice;
            wait (w);
        }
    }
}

int Engine::chordOf (const Waiting& w, const Patch& patch) const
{
    if (! patch.harmony.fromNodes)
        return degreeOf (patch.scale, patch.harmony, chordIndexAt (patch.harmony, w.beat));
    const auto chord = w.part == Part::Melody ? chordNow : w.chord;
    return chord == noChord ? noChord : degreeOfStep (patch.scale, chord);
}

int Engine::pitchOf (const Waiting& w, const Settings& settings, const Patch& patch) const
{
    const auto& h = patch.harmony;
    const auto chord = chordOf (w, patch);
    const auto step = std::clamp (w.step, -highestStep (patch.scale), highestStep (patch.scale));
    int above = 0;
    if (w.part == Part::Melody)
    {
        above = stepToSemitones (patch.scale, step) + w.wirePitch;
        above = (w.follows && chord != noChord ? snapToChord (patch.scale, h, chord, above) : snapToScale (patch.scale, above)) + (patch.isSolo (w.node) ? 12 * h.lift : 0);
    }
    else
    {
        if (w.part == Part::Chord)
        {
            Voicing voices;
            if (chord == noChord || w.step >= voiceChord (patch.scale, h, chord, voices))
                return -1;
            above = voices[(size_t) w.step];
        }
        else if (! h.fromNodes || chord == noChord)
            above = aroundRoot (chordTone (patch.scale, std::max (0, chord), 0)) - 24;
        else // its node's own note, or the nearest one that fits the chord
            above = aroundRoot (patch.has (Part::Chord) ? snapToChord (patch.scale, h, chord, stepToSemitones (patch.scale, step)) : stepToSemitones (patch.scale, step)) - 24;
        if (w.wirePitch != 0)
            above = snapToScale (patch.scale, above + w.wirePitch);
    }
    return foldToMidi (patch.root + above + settings.transpose + (latch >= 0 ? latch - patch.root : 0));
}

// One step of every node's way, and the notes it makes.
void Engine::tick (int64_t index, double start, double beatsPerSample, const Transport& transport, const Settings& settings, const Patch& patch)
{
    const auto from = (double) index / ticksPerBeat, to = (double) (index + 1) / ticksPerBeat;
    motion.update (patch, settings.speed, transport.bpm, from);
    strike (index, start, beatsPerSample, settings, patch);
    const auto low = std::min (settings.velocityMin, settings.velocityMax), high = std::max (settings.velocityMin, settings.velocityMax);

    for (int n = 0; n < patch.nodeCount; ++n)
    {
        const auto& node = patch.nodes[(size_t) n];
        if (node.muted)
            continue;
        const auto a = motion.at (patch, n, from), b = motion.at (patch, n, to);

        // Two wires in one tick: the one it reaches first goes first.
        std::array<std::pair<double, int>, maxWires> order;
        std::array<Crossing, maxWires> found;
        int count = 0;
        for (int w = 0; w < patch.wireCount; ++w)
        {
            found[(size_t) w] = crossing (a, b, patch.wires[(size_t) w]);
            if (found[(size_t) w].hit)
                order[(size_t) count++] = { found[(size_t) w].when, w };
        }
        std::sort (order.begin(), order.begin() + count);

        for (int k = 0; k < count; ++k)
        {
            const auto w = order[(size_t) k].second;
            const auto& wire = patch.wires[(size_t) w];
            const auto& hit = found[(size_t) w];
            const auto when = from + hit.when * (to - from);
            if (when < start - beatsPerSample)
                continue; // before playback began
            if (wire.chance < 1.0f)
            {
                Rng rng (hashOf ((uint64_t) (patch.number + 1), (uint64_t) (w * 16 + n), (uint64_t) (index + chanceShift)));
                if (rng.uniform() >= wire.chance)
                {
                    show ({ n, w, (float) hit.where, hit.forward, true });
                    continue;
                }
            }

            const auto left = leaves (patch, n, wire, when);
            const auto velocity = std::clamp ((int) std::lround (low + (high - low) * hit.where), 1, 127);
            if (wire.part != Part::Melody)
            {
                plucks[(size_t) wire.part] = { true, n, velocity, wire.pitch, wire.stretch, left };
                Waiting likely;
                likely.node = n;
                likely.step = node.step;
                likely.wirePitch = wire.pitch;
                likely.part = Part::Bass;
                likely.beat = when;
                likely.chord = patch.has (Part::Chord) ? struckChord : degreeOfStep (patch.scale, node.step);
                show ({ n, w, (float) hit.where, hit.forward, false, (float) (left - when), (float) (strikeBeats (patch.harmony, wire.part) * strikeHold (patch.harmony, wire.part, wire.stretch)),
                        velocity, wire.part == Part::Bass ? pitchOf (likely, settings, patch) : -1 });
                continue;
            }

            auto sounds = when;
            if (settings.grid > 0.0)
            {
                auto line = (int64_t) std::ceil (when / settings.grid - 1.0e-9);
                auto delay = settings.strength * ((double) line * settings.grid - when);
                if (! patch.isSolo (n))
                {
                    constexpr double longestChord = 0.75; // beats
                    auto& lead = leads[(size_t) patch.groupOf (n)][(size_t) w];
                    if (lead.node != n && when >= lead.when && when - lead.when < longestChord)
                    {
                        line = lead.line;
                        delay = lead.delay;
                    }
                    else
                        lead = { when, delay, line, n };
                }
                if (line == lastStep[(size_t) n])
                    continue;
                lastStep[(size_t) n] = line;
                sounds += delay;
            }
            const auto speed = std::hypot (b.x - a.x, b.y - a.y) * ticksPerBeat;
            const auto byMotion = std::pow (std::clamp (usualSpeed / std::max (speed, 1.0e-6), 0.25, 4.0), (double) settings.motion);
            const auto rings = settings.length * std::exp2 ((double) wire.stretch) * byMotion;
            const auto beats = std::min (longestNote, std::max (0.0, left - sounds) + rings); // Quantize may start it after the node has gone
            const auto follow = patch.isSolo (n) ? patch.harmony.follow : 0.0f; // a bunch is a chord already
            const auto follows = follow > 0.0f && Rng (hashOf ((uint64_t) (patch.number + 1), (uint64_t) (w * 16 + n), (uint64_t) (index + chanceShift) ^ 0xf0110)).uniform() < follow;
            const Waiting note { std::max<int64_t> (0, sampleAt (sounds - start, beatsPerSample)), n, velocity, node.step, wire.pitch,
                                 std::max ((int64_t) std::llround (0.005 * sampleRate), (int64_t) std::llround (beats / beatsPerSample)),
                                 Part::Melody, follows, sounds };
            show ({ n, w, (float) hit.where, hit.forward, false, (float) (left - when), (float) rings, velocity, pitchOf (note, settings, patch) });
            wait (note);
        }
    }
}

// Sends what falls in this block: ends first, then notes in, then our own.
void Engine::play (const Settings& settings, const Patch& patch, const NoteIn* notesIn, int numNotesIn, int numSamples)
{
    int next = 0, received = 0;
    for (;;)
    {
        int ending = -1;
        auto endsAt = never;
        if (numSounding > 0)
            for (int pitch = 0; pitch < 128; ++pitch)
                if (sounding[(size_t) pitch].on && sounding[(size_t) pitch].endsIn < endsAt)
                {
                    endsAt = sounding[(size_t) pitch].endsIn;
                    ending = pitch;
                }
        const auto due = next < numWaiting ? waiting[(size_t) next].due : never;
        const auto now = std::min (endsAt, due);
        if (now >= numSamples)
            break;
        if (ending >= 0 && endsAt <= due)
        {
            end (ending, endsAt);
            continue;
        }

        for (; received < numNotesIn && notesIn[received].sample <= due; ++received)
            latch = notesIn[received].note;

        const auto& w = waiting[(size_t) next++];
        if (w.part == Part::Chord || (w.part == Part::Bass && ! patch.has (Part::Chord)))
            chordNow = w.chord;
        auto pitch = pitchOf (w, settings, patch);
        if (pitch < 0)
            continue;
        // A melody note on a key the chord is holding goes up an octave, and leaves the chord whole.
        if (w.part == Part::Melody)
            while (pitch + 12 <= 127 && sounding[(size_t) pitch].on && sounding[(size_t) pitch].part != Part::Melody)
                pitch += 12;
        auto& s = sounding[(size_t) pitch];
        if (s.on && s.startedAt == due)
            continue; // a louder one is already on it
        if (numOut + 2 + numSounding >= maxEvents)
            continue; // always leave room for the ends
        if (s.on)
            end (pitch, due);
        if (w.part != Part::Melody) // one chord at a time, and one bass
            for (int other = 0; other < 128; ++other)
                if (const auto& o = sounding[(size_t) other]; o.on && o.part == w.part && o.startedAt != due)
                    end (other, due);
        s = { true, due + w.length, due, w.node, w.part };
        ++numSounding;
        emit ({ (int) due, true, pitch, w.velocity, w.node, w.length, w.part });
    }
    for (; received < numNotesIn; ++received)
        latch = notesIn[received].note;

    std::copy (waiting.begin() + next, waiting.begin() + numWaiting, waiting.begin());
    numWaiting -= next;
    for (int i = 0; i < numWaiting; ++i)
        waiting[(size_t) i].due -= numSamples;
    if (numSounding > 0)
        for (auto& s : sounding)
            if (s.on)
            {
                s.endsIn -= numSamples;
                s.startedAt = -1;
            }
}

// The song is somewhere else now. The nodes line up with it, or carry on regardless.
void Engine::moveTo (double beat, bool carryOn, const Transport& transport, const Settings& settings, const Patch& patch)
{
    if (carryOn)
    {
        motion.carry (position, beat);
        chanceShift += std::llround ((position - beat) * ticksPerBeat);
    }
    else
    {
        motion.restart (patch, settings.speed, transport.bpm);
        chanceShift = 0;
    }
}

void Engine::process (const Transport& transport, const Settings& settings, const Patch& patch, const NoteIn* notesIn, int numNotesIn, int numSamples)
{
    const auto beatsPerSample = transport.bpm / (60.0 * sampleRate);
    const auto started = transport.playing && ! wasPlaying, stopped = ! transport.playing && wasPlaying;
    wasPlaying = transport.playing;
    if (started || stopped)
        latch = -1;
    if (std::exchange (wasFree, settings.free) && ! settings.free)
        realign = true;
    const auto carryOn = settings.free && ! realign;

    if (! transport.playing && ! settings.run)
    {
        silence();
        if (position != transport.ppq)
        {
            moveTo (transport.ppq, carryOn, transport, settings, patch); // the nodes show where they'll be
            position = transport.ppq;
        }
        if (std::exchange (realign, false))
            moveTo (position, false, transport, settings, patch);
        motion.update (patch, settings.speed, transport.bpm, position);
        for (int i = 0; i < numNotesIn; ++i)
            latch = notesIn[i].note;
        return;
    }

    numOut = numPlucked = 0;
    const auto start = transport.playing ? transport.ppq : position;
    const auto jumped = std::abs (start - position) > 0.01;
    if (started || jumped || realign || ! active)
    {
        if (started || jumped || realign)
            moveTo (start, carryOn, transport, settings, patch);
        for (int i = 0; i < numWaiting; ++i)
            waiting[(size_t) i].beat += start - position; // the chord where it lands
        for (auto& s : sounding)
            if (s.on && s.part != Part::Melody)
                s.endsIn = 0;
        plucks = {};
        opening = true;
        struckChord = chordNow = noChord;
        nextTick = (int64_t) std::floor (start * ticksPerBeat + 1.0e-6);
        lastStep.fill (std::numeric_limits<int64_t>::min());
        leads = {};
        realign = false;
    }
    active = true;

    // A tick is worked out when the block reaches its start, so its notes are never late.
    const auto stop = start + numSamples * beatsPerSample;
    while (sampleAt ((double) nextTick / ticksPerBeat - start, beatsPerSample) < numSamples)
        tick (nextTick++, start, beatsPerSample, transport, settings, patch);
    motion.update (patch, settings.speed, transport.bpm, stop);

    play (settings, patch, notesIn, numNotesIn, numSamples);
    position = stop;
}

} // namespace fd17
