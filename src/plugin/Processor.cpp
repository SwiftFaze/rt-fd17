#include "Processor.h"

#include "Editor.h"

namespace fd17
{

Processor::Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "RtFd17", createParameterLayout())
{
    run = state.getRawParameterValue (id::run);
    transpose = state.getRawParameterValue (id::transpose);
    speed = state.getRawParameterValue (id::speed);
    quantize = state.getRawParameterValue (id::quantize);
    strength = state.getRawParameterValue (id::strength);
    length = state.getRawParameterValue (id::length);
    motion = state.getRawParameterValue (id::motion);
    velocityMin = state.getRawParameterValue (id::velocityMin);
    velocityMax = state.getRawParameterValue (id::velocityMax);
}

//== The sound

Patch Processor::shownPatch() const
{
    const juce::SpinLock::ScopedLockType lock (editedLock);
    return edited;
}

void Processor::apply (const Patch& patch, bool newSound)
{
    {
        const juce::SpinLock::ScopedLockType lock (editedLock);
        edited = patch;
    }
    {
        const juce::SpinLock::ScopedLockType lock (incomingLock);
        // A new sound still on its way stays one, even if an edit follows it at once.
        incoming = { patch, newSound || (incoming.waiting && incoming.newSound), true };
    }
    updateHostDisplay (ChangeDetails {}.withNonParameterStateChanged (true));
}

void Processor::edit (const std::function<void (Patch&)>& change)
{
    const auto before = shownPatch();
    auto patch = before;
    change (patch);
    if (patch != before)
        apply (patch, false);
}

int Processor::takeHits (Hit* into, int most)
{
    const auto scope = hitQueue.read (juce::jmin (most, hitQueue.getNumReady()));
    int n = 0;
    scope.forEach ([&] (int i) { into[n++] = hits[(size_t) i]; });
    return n;
}

//== Audio thread

void Processor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate); // a note cut off by being switched off still gets its end
    released = false;
}

bool Processor::isBusesLayoutSupported (const BusesLayout& buses) const
{
    return buses.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() && buses.inputBuses.isEmpty();
}

void Processor::takeIncoming()
{
    const juce::SpinLock::ScopedTryLockType lock (incomingLock);
    if (! lock.isLocked() || ! incoming.waiting)
        return;
    incoming.waiting = false;
    held = incoming.patch;
    if (incoming.newSound)
        engine.newPatch();
}

Settings Processor::readSettings() const
{
    Settings s;
    s.run = run->load() > 0.5f;
    s.transpose = juce::roundToInt (transpose->load());
    s.speed = std::exp2 ((double) speed->load());
    s.grid = gridBeats[(size_t) juce::jlimit (0, (int) gridBeats.size() - 1, juce::roundToInt (quantize->load()))];
    s.strength = strength->load();
    s.length = lengthBeats[(size_t) juce::jlimit (0, (int) lengthBeats.size() - 1, juce::roundToInt (length->load()))];
    s.motion = motion->load();
    s.velocityMin = juce::roundToInt (velocityMin->load());
    s.velocityMax = juce::roundToInt (velocityMax->load());
    return s;
}

Transport Processor::readTransport() const
{
    Transport transport;
    if (auto* host = getPlayHead())
        if (const auto position = host->getPosition())
        {
            transport.bpm = juce::jlimit (20.0, 999.0, position->getBpm().orFallback (120.0));
            if (const auto ppq = position->getPpqPosition())
            {
                transport.ppq = *ppq;
                transport.playing = position->getIsPlaying();
            }
        }
    return transport;
}

void Processor::send (juce::MidiBuffer& midi)
{
    midi.clear(); // what came in goes no further
    for (int i = 0; i < engine.numEvents(); ++i)
    {
        const auto& e = engine.events()[i];
        midi.addEvent (e.on ? juce::MidiMessage::noteOn (1, e.pitch, (juce::uint8) e.velocity) : juce::MidiMessage::noteOff (1, e.pitch), e.sample);
    }
}

void Processor::publish()
{
    for (int n = 0; n < maxNodes; ++n)
    {
        const auto p = engine.nodeAt (held, n);
        shown.x[(size_t) n] = (float) p.x;
        shown.y[(size_t) n] = (float) p.y;
    }
    shown.active = engine.isActive();
    shown.transposedTo = engine.transposedTo();
    const auto scope = hitQueue.write (juce::jmin (engine.numHits(), hitQueue.getFreeSpace()));
    int n = 0;
    scope.forEach ([&] (int i) { hits[(size_t) i] = engine.hits()[n++]; });
}

void Processor::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    hostBypassed = false;
    audio.clear();
    int numIn = 0;
    for (const auto event : midi)
        if (event.getMessage().isNoteOn() && numIn < (int) notesIn.size())
            notesIn[(size_t) numIn++] = { event.samplePosition, event.getMessage().getNoteNumber() };

    takeIncoming();
    engine.process (readTransport(), readSettings(), held, notesIn.data(), numIn, audio.getNumSamples());
    send (midi);
    publish();
}

void Processor::processBlockBypassed (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    hostBypassed = true;
    audio.clear();
    takeIncoming();
    engine.silence();
    send (midi);
    publish();
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }

//== Saving

void Processor::getStateInformation (juce::MemoryBlock& destination)
{
    juce::XmlElement xml ("RtFd17Project");
    xml.addChildElement (state.copyState().createXml().release());
    xml.addChildElement (toXml (shownPatch()).release());
    copyXmlToBinary (xml, destination);
}

void Processor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("RtFd17Project"))
        return;
    if (const auto* saved = xml->getChildByName (state.state.getType()))
        state.replaceState (juce::ValueTree::fromXml (*saved));
    if (const auto* patch = xml->getChildByName ("Patch"))
        apply (patchFromXml (*patch), true);
}

} // namespace fd17

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new fd17::Processor(); }
