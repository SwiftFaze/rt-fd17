#include "Processor.h"

#include "Editor.h"

namespace fd17
{

static juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout parameters;
    parameters.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "run", 1 }, "Run", false));
    parameters.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "alternate", 1 }, "Alternate channels", false));
    return parameters;
}

Processor::Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "RtFd17", layout())
{
    run = state.getRawParameterValue ("run");
    alternate = state.getRawParameterValue ("alternate");
    out.ensureSize (4096);
}

bool Processor::isBusesLayoutSupported (const BusesLayout& buses) const
{
    return buses.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() && buses.inputBuses.isEmpty();
}

static auto writeTo (juce::MidiBuffer& out)
{
    return [&out] (const NoteEvent& e)
    {
        out.addEvent (e.on ? juce::MidiMessage::noteOn (e.channel, e.note, (juce::uint8) 100)
                           : juce::MidiMessage::noteOff (e.channel, e.note), e.sample);
    };
}

void Processor::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    audio.clear();
    for (const auto event : midi)
        if (event.getMessage().isNoteOn())
            lastNote = event.getMessage().getNoteNumber();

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

    out.clear();
    pattern.process (transport, run->load() > 0.5f, alternate->load() > 0.5f, getSampleRate(), audio.getNumSamples(), writeTo (out));
    midi.swapWith (out); // what came in goes no further

    beat = pattern.beat();
    songPlaying = transport.playing;
}

void Processor::processBlockBypassed (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    audio.clear();
    midi.clear();
    pattern.silence (writeTo (midi));
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }

void Processor::getStateInformation (juce::MemoryBlock& destination)
{
    if (const auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, destination);
}

void Processor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::File writeTestClip()
{
    constexpr int ticksPerBeat = 960, step = ticksPerBeat / 4;
    juce::MidiMessageSequence notes;
    for (int i = 0; i < 16; ++i)
    {
        notes.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), i * step);
        notes.addEvent (juce::MidiMessage::noteOff (1, 60), i * step + step / 2);
    }
    notes.addEvent (juce::MidiMessage::endOfTrack(), 16 * step);

    juce::MidiFile midi;
    midi.setTicksPerQuarterNote (ticksPerBeat);
    midi.addTrack (notes);

    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("RT-FD17 test.mid");
    file.deleteFile();
    if (auto stream = file.createOutputStream())
        if (midi.writeTo (*stream, 0))
            return file;
    return {};
}

} // namespace fd17

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new fd17::Processor(); }
