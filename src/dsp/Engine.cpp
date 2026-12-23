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
    emit ({ (int) sample, false, pitch, 0, s.node, 0 });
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
        if (before.due < w.due || (before.due == w.due && before.velocity >= w.velocity))
            break;
        waiting[(size_t) i] = before;
    }
    waiting[(size_t) i] = w;
}

// One step of every node's way, and the notes it makes.
void Engine::tick (int64_t index, double start, double beatsPerSample, const Transport& transport, const Settings& settings, const Patch& patch)
{
    const auto from = (double) index / ticksPerBeat, to = (double) (index + 1) / ticksPerBeat;
    motion.update (patch, settings.speed, transport.bpm, from);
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
                    continue;
            }

            auto sounds = when;
            if (settings.grid > 0.0)
            {
                const auto line = (int64_t) std::ceil (when / settings.grid - 1.0e-9);
                if (line == lastStep[(size_t) n])
                    continue;
                lastStep[(size_t) n] = line;
                sounds += settings.strength * ((double) line * settings.grid - when);
            }
            if (numPlucked < maxHits)
                plucked[(size_t) numPlucked++] = { n, w, (float) hit.where };

            const auto speed = std::hypot (b.x - a.x, b.y - a.y) * ticksPerBeat;
            const auto byMotion = std::pow (std::clamp (usualSpeed / std::max (speed, 1.0e-6), 0.25, 4.0), (double) settings.motion);
            const auto beats = settings.length * std::exp2 ((double) wire.stretch) * byMotion;
            wait ({ std::max<int64_t> (0, sampleAt (sounds - start, beatsPerSample)), n,
                    std::clamp ((int) std::lround (low + (high - low) * hit.where), 1, 127), node.step, wire.pitch,
                    std::max ((int64_t) std::llround (0.005 * sampleRate), (int64_t) std::llround (beats / beatsPerSample)) });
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
        const auto step = std::clamp (w.step, -highestStep (patch.scale), highestStep (patch.scale));
        const auto above = snapToScale (patch.scale, stepToSemitones (patch.scale, step) + w.wirePitch);
        const auto pitch = foldToMidi (patch.root + above + settings.transpose + (latch >= 0 ? latch - patch.root : 0));
        auto& s = sounding[(size_t) pitch];
        if (s.on && s.startedAt == due)
            continue; // a louder one is already on it
        if (numOut + 2 + numSounding >= maxEvents)
            continue; // always leave room for the ends
        if (s.on)
            end (pitch, due);
        s = { true, due + w.length, due, w.node };
        ++numSounding;
        emit ({ (int) due, true, pitch, w.velocity, w.node, w.length });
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
        nextTick = (int64_t) std::floor (start * ticksPerBeat + 1.0e-6);
        lastStep.fill (std::numeric_limits<int64_t>::min());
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
