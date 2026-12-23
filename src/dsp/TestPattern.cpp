#include "TestPattern.h"

#include <algorithm>
#include <cmath>

namespace fd17
{

void TestPattern::endNote (int sample, const Emit& emit)
{
    emit ({ sample, false, 60, soundingChannel });
    sounding = false;
}

void TestPattern::silence (const Emit& emit)
{
    if (sounding)
        endNote (0, emit);
    wasActive = false;
}

void TestPattern::process (const Transport& transport, bool run, bool alternate, double sampleRate, int numSamples, const Emit& emit)
{
    if (! transport.playing && ! run)
    {
        silence (emit);
        wasPlaying = false;
        position = transport.ppq;
        return;
    }

    const auto beatsPerSample = transport.bpm / (60.0 * sampleRate);

    // The song says where we are while it plays. Stopped, we carry on from where it was.
    const auto start = transport.playing ? transport.ppq : position;
    const auto moved = std::abs (start - position) > 0.01;
    if (! wasActive || moved || (transport.playing && ! wasPlaying))
        // A step less than a sample ago still counts: a loop rarely restarts on a whole sample.
        nextStep = (int64_t) std::ceil ((start - beatsPerSample * 0.999) / stepBeats);
    wasActive = true;
    wasPlaying = transport.playing;

    for (;;)
    {
        const auto stepAt = std::max<int64_t> (0, (int64_t) std::ceil (((double) nextStep * stepBeats - start) / beatsPerSample - 1.0e-4));
        if (sounding && endsIn <= stepAt)
        {
            if (endsIn >= numSamples)
                break;
            endNote ((int) endsIn, emit);
            continue;
        }
        if (stepAt >= numSamples)
            break;
        if (sounding)
            endNote ((int) stepAt, emit);
        soundingChannel = alternate && (nextStep & 1) != 0 ? 2 : 1;
        emit ({ (int) stepAt, true, 60, soundingChannel });
        sounding = true;
        endsIn = stepAt + std::max<int64_t> (1, std::llround (noteBeats / beatsPerSample));
        ++nextStep;
    }

    if (sounding)
        endsIn -= numSamples;
    position = start + numSamples * beatsPerSample;
}

} // namespace fd17
