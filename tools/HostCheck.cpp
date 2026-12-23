// Loads the built RT-FD17.vst3 the way a DAW does and checks the notes it sends:
//   fd17_hostcheck <RT-FD17.vst3> <output folder>
// Writes a screenshot to the output folder.

#include "plugin/Editor.h"

#include <iostream>

namespace
{

constexpr double sampleRate = 48000.0, bpm = 140.0;
constexpr double samplesPerStep = 60.0 / bpm * sampleRate / 4.0;
int failures = 0;

void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "ok    " : "FAIL  ") << what << std::endl;
    failures += ok ? 0 : 1;
}

struct PlayHead : juce::AudioPlayHead
{
    juce::int64 samples = 0;
    bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setTimeInSamples (samples);
        info.setPpqPosition ((double) samples * bpm / (60.0 * sampleRate));
        info.setTimeSignature (TimeSignature { 4, 4 });
        info.setIsPlaying (playing);
        return info;
    }
};

struct Host
{
    juce::AudioProcessor& plugin;
    int blockSize;
    PlayHead head;
    juce::int64 now = 0;
    juce::MidiMessageSequence heard;
    float loudest = 0.0f;

    Host (juce::AudioProcessor& p, int size) : plugin (p), blockSize (size)
    {
        plugin.releaseResources();
        plugin.setPlayHead (&head);
        plugin.setRateAndBufferSizeDetails (sampleRate, size);
        plugin.prepareToPlay (sampleRate, size);
    }
    ~Host() { plugin.setPlayHead (nullptr); }

    void play (int blocks, bool sendNote = false)
    {
        for (int b = 0; b < blocks; ++b)
        {
            juce::AudioBuffer<float> audio (2, blockSize);
            audio.clear();
            juce::MidiBuffer midi;
            if (sendNote && b == 0)
                midi.addEvent (juce::MidiMessage::noteOn (1, 72, (juce::uint8) 90), 0);
            plugin.processBlock (audio, midi);
            for (const auto event : midi)
                heard.addEvent (event.getMessage().withTimeStamp ((double) (now + event.samplePosition)));
            loudest = juce::jmax (loudest, audio.getMagnitude (0, blockSize));
            now += blockSize;
            if (head.playing)
                head.samples += blockSize;
        }
    }
    int count (bool on, int note = 60) const
    {
        int n = 0;
        for (const auto* e : heard)
            n += (on ? e->message.isNoteOn() : e->message.isNoteOff()) && e->message.getNoteNumber() == note ? 1 : 0;
        return n;
    }
};

juce::AudioProcessorParameter* parameter (juce::AudioProcessor& plugin, const juce::String& name)
{
    for (auto* p : plugin.getParameters())
        if (p->getName (100) == name)
            return p;
    return nullptr;
}

void checkHosted (const juce::File& file)
{
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile (found, file.getFullPathName());
    check (found.size() == 1, "a host scan finds one plugin");
    if (found.isEmpty())
        return;
    check (found[0]->name == "RT-FD17" && found[0]->manufacturerName == "RAWT" && found[0]->isInstrument, "it is listed as RAWT RT-FD17, an instrument");

    juce::String error;
    const auto plugin = format.createInstanceFromDescription (*found[0], sampleRate, 512, error);
    check (plugin != nullptr, "it loads " + error);
    if (plugin == nullptr)
        return;
    check (plugin->acceptsMidi() && plugin->producesMidi(), "it takes and makes MIDI");
    check (plugin->getLatencySamples() == 0, "it reports zero latency");
    std::cout << "      parameters:";
    for (auto* p : plugin->getParameters())
        std::cout << " [" << p->getName (100) << "]";
    std::cout << std::endl;

    for (const auto size : { 64, 512, 2048 })
    {
        Host host (*plugin, size);
        host.play (192000 / size);
        auto onTime = host.count (true) > 30;
        int step = 0;
        for (const auto* e : host.heard)
            if (e->message.isNoteOn())
                onTime = onTime && std::abs (e->message.getTimeStamp() - samplesPerStep * step++) <= 1.0;
        check (onTime, "blocks of " + juce::String (size) + ": every note within a sample of its sixteenth");
        check (host.loudest == 0.0f, "blocks of " + juce::String (size) + ": it makes no sound");
        host.head.playing = false;
        host.play (4);
        check (host.count (true) == host.count (false), "blocks of " + juce::String (size) + ": stopping leaves nothing sounding");
    }
    {
        Host host (*plugin, 512);
        host.play (1);
        parameter (*plugin, "Bypass")->setValue (1.0f);
        host.play (40);
        check (host.count (true) == 1 && host.count (false) == 1, "bypassing mid-note ends it, and nothing more comes");
        parameter (*plugin, "Bypass")->setValue (0.0f);
    }
    {
        Host host (*plugin, 512);
        host.play (1);
        plugin->releaseResources();
        plugin->prepareToPlay (sampleRate, 512);
        host.head.playing = false;
        host.play (2);
        check (host.count (true) == host.count (false), "switched off mid-note and on again, the note gets its end");
    }
    {
        Host host (*plugin, 512);
        host.head.playing = false;
        host.play (40, true);
        check (host.heard.getNumEvents() == 0, "stopped, it sends nothing, and doesn't pass on a note it was sent");
        parameter (*plugin, "Run")->setValue (1.0f);
        host.play (100);
        check (host.count (true) >= 9, "stopped with Run on, notes keep coming");
        juce::MemoryBlock saved;
        plugin->getStateInformation (saved);
        const auto reopened = format.createInstanceFromDescription (*found[0], sampleRate, 512, error);
        reopened->setStateInformation (saved.getData(), (int) saved.getSize());
        check (parameter (*reopened, "Run")->getValue() > 0.5f, "Run is saved with the project");
    }
}

void checkClip()
{
    juce::MidiFile midi;
    juce::FileInputStream stream (fd17::writeTestClip());
    check (stream.openedOk() && midi.readFrom (stream), "the clip to drag is a MIDI file");
    check (midi.getNumTracks() == 1 && midi.getTimeFormat() == 960, "with one track, at 960 ticks a beat");
    if (midi.getNumTracks() != 1)
        return;
    int notes = 0;
    for (const auto* e : *midi.getTrack (0))
        notes += e->message.isNoteOn() ? 1 : 0;
    check (notes == 16 && midi.getLastTimestamp() == 3840.0, "sixteen notes, exactly one bar");
}

void screenshot (const juce::File& folder)
{
    fd17::Processor processor;
    const std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
    const auto file = folder.getChildFile ("ui-routing-test.png");
    file.deleteFile();
    if (const auto stream = file.createOutputStream())
        juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.5f), *stream);
    check (file.existsAsFile(), "the window draws");
}

} // namespace

int main (int argc, char* argv[])
{
    if (argc < 3)
    {
        std::cout << "fd17_hostcheck <RT-FD17.vst3> <output folder>" << std::endl;
        return 1;
    }
    const juce::ScopedJuceInitialiser_GUI gui;
    const auto here = juce::File::getCurrentWorkingDirectory();
    const auto output = here.getChildFile (juce::String (argv[2]));
    output.createDirectory();
    checkHosted (here.getChildFile (juce::String (argv[1])));
    checkClip();
    screenshot (output);
    std::cout << (failures == 0 ? juce::String ("all checks passed") : juce::String (failures) + " checks failed") << std::endl;
    return failures;
}
