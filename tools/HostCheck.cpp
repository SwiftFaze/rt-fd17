// Loads the built RT-FD17.vst3 the way a DAW does and checks the notes it sends:
//   fd17_hostcheck <RT-FD17.vst3> <output folder>
// Writes screenshots to the output folder.

#include "dsp/Rng.h"
#include "plugin/Editor.h"

#include <iostream>

namespace
{

constexpr double sampleRate = 48000.0, bpm = 140.0;
constexpr double samplesPerStep = 60.0 / bpm * sampleRate / 4.0;
using fd17::Processor;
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

    void play (int blocks, int sendNote = -1)
    {
        for (int b = 0; b < blocks; ++b)
        {
            juce::AudioBuffer<float> audio (2, blockSize);
            audio.clear();
            juce::MidiBuffer midi;
            if (sendNote >= 0 && b == 0)
                midi.addEvent (juce::MidiMessage::noteOn (1, sendNote, (juce::uint8) 90), 0);
            plugin.processBlock (audio, midi);
            for (const auto event : midi)
                heard.addEvent (event.getMessage().withTimeStamp ((double) (now + event.samplePosition)));
            loudest = juce::jmax (loudest, audio.getMagnitude (0, blockSize));
            now += blockSize;
            if (head.playing)
                head.samples += blockSize;
        }
    }
    int count (bool on) const
    {
        int n = 0;
        for (const auto* e : heard)
            n += (on ? e->message.isNoteOn() : e->message.isNoteOff()) ? 1 : 0;
        return n;
    }
    bool nothingSounding() const
    {
        std::array<int, 128> on {};
        for (const auto* e : heard)
            on[(size_t) e->message.getNoteNumber()] += e->message.isNoteOn() ? 1 : -1;
        return std::all_of (on.begin(), on.end(), [] (int n) { return n == 0; });
    }
    juce::String notes() const // when and what, to compare
    {
        juce::String s;
        for (const auto* e : heard)
            if (e->message.isNoteOn())
                s << (int) e->message.getTimeStamp() << ":" << e->message.getNoteNumber() << ":" << e->message.getVelocity() << " ";
        return s;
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
    const auto load = [&] { return format.createInstanceFromDescription (*found[0], sampleRate, 512, error); };
    const auto plugin = load();
    check (plugin != nullptr, "it loads " + error);
    if (plugin == nullptr)
        return;
    check (plugin->acceptsMidi() && plugin->producesMidi(), "it takes and makes MIDI");
    check (plugin->getLatencySamples() == 0, "it reports zero latency");
    juce::StringArray names;
    for (auto* p : plugin->getParameters())
        names.add (p->getName (100));
    check (names.joinIntoString (", ") == "Random, Run, Transpose, Speed, Quantize, Strength, Length, Motion, Velocity Min, Velocity Max, Free, Bypass",
           "its parameters are the eleven global controls and Bypass");

    for (const auto size : { 64, 512, 2048 })
    {
        const auto blocks = "blocks of " + juce::String (size) + ": ";
        Host host (*plugin, size);
        host.play (480000 / size);
        auto onTime = host.count (true) > 20;
        for (const auto* e : host.heard)
            if (e->message.isNoteOn())
            {
                const auto steps = e->message.getTimeStamp() / samplesPerStep;
                onTime = onTime && std::abs (steps - std::round (steps)) * samplesPerStep <= 1.0;
            }
        check (onTime, blocks + juce::String (host.count (true)) + " notes, each within a sample of a sixteenth");
        check (host.loudest == 0.0f, blocks + "it makes no sound");
        host.head.playing = false;
        host.play (2);
        check (host.nothingSounding(), blocks + "stopping leaves nothing sounding");
    }
    const auto playUntilSounding = [] (Host& host)
    {
        for (int i = 0; i < 2000 && host.nothingSounding(); ++i)
            host.play (1);
        return ! host.nothingSounding();
    };
    {
        Host host (*plugin, 512);
        const auto was = playUntilSounding (host);
        parameter (*plugin, "Bypass")->setValue (1.0f);
        const auto before = host.count (true);
        host.play (200);
        check (was && host.nothingSounding() && host.count (true) == before, "bypassing mid-note ends it, and nothing more comes");
        parameter (*plugin, "Bypass")->setValue (0.0f);
        host.head.playing = false;
        host.play (2);
    }
    {
        Host host (*plugin, 512);
        const auto was = playUntilSounding (host);
        plugin->releaseResources();
        plugin->prepareToPlay (sampleRate, 512);
        host.head.playing = false;
        host.play (2);
        check (was && host.nothingSounding(), "switched off mid-note and on again, the note gets its end");
    }
    {
        Host host (*plugin, 512);
        host.head.playing = false;
        host.play (40, 72);
        check (host.heard.getNumEvents() == 0, "stopped, it sends nothing, and doesn't pass on a note it was sent");
        parameter (*plugin, "Run")->setValue (1.0f);
        host.play (600);
        check (host.count (true) > 5, "stopped with Run on, notes keep coming");
        parameter (*plugin, "Run")->setValue (0.0f);
        host.play (2);
        check (host.nothingSounding(), "Run off leaves nothing sounding");
    }
    {
        Host plain (*plugin, 512), up (*plugin, 512);
        plugin->setPlayHead (&plain.head);
        plain.play (600);
        plain.head.playing = false;
        plain.play (1);
        plugin->setPlayHead (&up.head);
        up.play (600, 62);
        up.head.playing = false;
        up.play (1);
        auto same = plain.count (true) > 5 && plain.count (true) == up.count (true);
        std::vector<int> a, b;
        for (const auto* e : plain.heard) if (e->message.isNoteOn()) a.push_back (e->message.getNoteNumber() + 2);
        for (const auto* e : up.heard) if (e->message.isNoteOn()) b.push_back (e->message.getNoteNumber());
        check (same && a == b, "a D3 sent in moves everything up two semitones");
    }
    {
        parameter (*plugin, "Speed")->setValue (0.7f);
        parameter (*plugin, "Quantize")->setValue (0.0f);
        Host first (*plugin, 512);
        first.play (800);
        juce::MemoryBlock saved;
        plugin->getStateInformation (saved);
        const auto reopened = load();
        reopened->setStateInformation (saved.getData(), (int) saved.getSize());
        Host second (*reopened, 512);
        second.play (800);
        check (first.count (true) > 10 && first.notes() == second.notes(), "a reopened project plays the same notes");
    }
}

// Edits of every kind while it plays.
void checkEdits()
{
    Processor processor (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("fd17-none"));
    Host host (processor, 256);
    fd17::Rng rng (4);
    for (int i = 0; i < 3000; ++i)
    {
        processor.edit ([&] (fd17::Patch& p)
        {
            switch (rng.range (0, 11))
            {
                case 0: fd17::addWire (p, rng.bipolar()); break;
                case 1: fd17::removeWire (p, rng.range (0, 7)); break;
                case 2: p.nodeCount = rng.range (1, fd17::maxNodes); break;
                case 3: p.x.freq = rng.uniform(); break;
                case 4: p.scale = rng.range (0, 11); break;
                case 5: p.nodes[(size_t) rng.range (0, 11)].muted = rng.range (0, 1) == 1; break;
                case 6: p.spin = rng.range (-fd17::fastestSpin, fd17::fastestSpin); break;
                case 7: if (p.wireCount > 0) p.wires[(size_t) rng.range (0, p.wireCount - 1)].part = (fd17::Part) rng.range (0, 2); break;
                case 8: p.harmony = { rng.range (1, 8), { rng.range (0, 6), 3, 1, rng.range (0, 6), 2, 0, 5, 1 }, rng.range (0, 3), rng.range (2, 5), rng.range (0, 1) == 1,
                                      rng.range (0, 2), rng.range (0, 2), 0.05f + 0.9f * rng.uniform(), 0.9f, rng.range (0, 2), rng.uniform() }; break;
                case 9: if (p.wireCount > 0) fd17::setWidth (p.wires[(size_t) rng.range (0, p.wireCount - 1)], rng.uniform()); break;
                case 10: if (p.wireCount > 0) fd17::turnWire (p.wires[(size_t) rng.range (0, p.wireCount - 1)]); break;
                default: p.y.sync = ! p.y.sync; break;
            }
        });
        host.play (1);
    }
    host.head.playing = false;
    host.play (2);
    check (host.count (true) > 50 && host.nothingSounding(), "3,000 edits while playing leave nothing sounding");

    auto same = true;
    for (int n = 0; n < 200; ++n)
    {
        const auto patch = n == 0 ? processor.shownPatch() : fd17::makeRoll (n, fd17::startingPatch(), {}, {});
        same = same && fd17::patchFromXml (*fd17::toXml (patch)) == patch;
    }
    check (same, "200 patches come back from XML the same");
}

void runMessages (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

void screenshot (juce::AudioProcessorEditor& editor, const juce::File& file)
{
    runMessages (80);
    file.deleteFile();
    if (const auto stream = file.createOutputStream())
        juce::PNGImageFormat().writeImageToStream (editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.5f), *stream);
    check (file.existsAsFile(), "drew " + file.getFileName());
}

// Plays and draws frames together, so trails and flashes are there.
void animate (Host& host, fd17::Panel& panel, int frames)
{
    for (int i = 0; i < frames; ++i)
    {
        host.play (2);
        panel.field.advance (1024.0 / sampleRate);
    }
    panel.refresh();
}

// Rolls, history, locks, landing, favourites and what's saved.
void checkRolls (const juce::File& scratch)
{
    using namespace fd17;
    Processor processor (scratch);
    Host host (processor, 512);
    const auto first = processor.shownPatch();
    std::vector<Patch> rolled;
    for (int i = 0; i < 40; ++i)
    {
        processor.roll();
        rolled.push_back (processor.shownPatch());
        host.play (40);
    }
    const auto bars = host.now / (samplesPerStep * 16.0);
    check (host.count (true) > 2 * bars && host.count (true) < 12 * bars, "40 rolls played " + juce::String (host.count (true) / bars, 1) + " notes a bar, inside the density range");
    for (int i = 0; i < 39; ++i)
        processor.goBack();
    check (processor.shownPatch() == rolled.front() && processor.canGoBack(), "Back goes through them");
    processor.goBack();
    check (processor.shownPatch() == first && ! processor.canGoBack(), "to the start");
    processor.goForward();
    check (processor.shownPatch() == rolled.front(), "and Forward returns");
    processor.reset();
    check (processor.shownPatch() == startingPatch(), "Reset starts over");
    processor.goBack();
    check (processor.shownPatch() == rolled.front(), "and Back undoes it");

    processor.setLocked (Section::Wires, true);
    const auto wires = processor.shownPatch().wires;
    processor.roll();
    check (processor.shownPatch().wires == wires && processor.shownPatch() != rolled.front(), "locked wires stay through a roll");
    processor.setLocked (Section::Motion, true);
    processor.setLocked (Section::Pitch, true);
    processor.setLocked (Section::Notes, true);
    processor.setLocked (Section::Chords, true);
    const auto before = processor.shownPatch();
    const auto notesBefore = processor.shownNotes();
    processor.roll();
    check (! processor.canRoll() && processor.shownPatch() == before && processor.shownNotes() == notesBefore, "with everything locked, Random does nothing");
    processor.setLocked (Section::Notes, false);
    processor.roll();
    check (! (processor.shownNotes() == notesBefore), "with only NOTES open, Random rolls those");
    processor.goBack();
    check (processor.shownNotes() == notesBefore && processor.shownPatch() == before, "and Back brings the old ones back");
    for (const auto s : { Section::Wires, Section::Motion, Section::Pitch, Section::Chords })
        processor.setLocked (s, false);

    {
        Processor p (scratch);
        const auto start = p.shownPatch();
        auto moved = false;
        for (int i = 0; i < 10; ++i)
        {
            p.roll();
            p.rollOwn (Section::Pitch);
            moved = moved || p.shownPatch().scale != start.scale || p.shownPatch().root != start.root;
        }
        check (! moved && p.shownPatch().nodes != start.nodes, "the pitches roll while scale and root stay locked, as they start");
        p.setLocked (Section::Scale, false);
        for (int i = 0; i < 10; ++i)
        {
            p.roll();
            moved = moved || p.shownPatch().scale != start.scale;
        }
        check (moved && p.shownPatch().root == start.root, "unlocked, Random rolls the scale, and the root still stays");
        p.setLocked (Section::Pitch, true);
        const auto nodes = p.shownPatch().nodes;
        p.rollOwn (Section::Pitch);
        check (p.shownPatch().nodes == nodes && p.canRollOwn (Section::Pitch), "with the pitches locked, PITCH's dice rolls the scale alone");
        p.setLocked (Section::Scale, true);
        check (! p.canRollOwn (Section::Pitch), "and with all three locked, nothing");

        // A project from before these locks.
        juce::MemoryBlock saved;
        p.setLocked (Section::Scale, false);
        p.setLocked (Section::Root, false);
        p.getStateInformation (saved);
        Processor same (scratch);
        same.setStateInformation (saved.getData(), (int) saved.getSize());
        check (! same.locks()[Section::Scale] && ! same.locks()[Section::Root] && same.locks()[Section::Pitch], "the locks are saved");
        auto xml = juce::AudioProcessor::getXmlFromBinary (saved.getData(), (int) saved.getSize());
        xml->removeAttribute ("scaleLocked");
        xml->removeAttribute ("rootLocked");
        for (auto* e : xml->getChildByName ("RtFd17")->getChildIterator())
            if (e->getStringAttribute ("id") == id::speed)
                e->setAttribute ("value", 1.5);
        juce::AudioProcessor::copyXmlToBinary (*xml, saved);
        Processor old (scratch);
        old.setStateInformation (saved.getData(), (int) saved.getSize());
        check (old.locks()[Section::Scale] && old.locks()[Section::Root] && old.parameters().getRawParameterValue (id::speed)->load() == 0.0f,
               "an older project opens with scale and root locked, and a speed over x1 brought down to it");
    }
    auto* speed = processor.parameters().getParameter (id::speed);
    check (speed->getText (1.0f, 32) == "x1.00" && speed->getText (0.0f, 32).startsWith ("x0.06"), "Speed goes from " + speed->getText (0.0f, 32) + " to " + speed->getText (1.0f, 32));

    const auto length = processor.parameters().getRawParameterValue (id::length);
    const auto was = length->load();
    auto changed = false;
    for (int i = 0; i < 10; ++i)
    {
        processor.rollOwn (Section::Notes);
        changed = changed || length->load() != was;
    }
    check (changed && processor.shownPatch() == before, "the NOTES dice changes only the note controls");

    processor.library.toggleFavourite (processor.shownSound());
    check (Library (scratch).isFavourite (processor.shownSound()), "a favourite is kept for every copy");
    processor.library.toggleFavourite (processor.shownSound());
    check (! processor.library.isFavourite (processor.shownSound()), "and can be taken out again");

    // A favourite brings back all of it, and Back undoes all of it.
    {
        Processor p (scratch);
        Host h (p, 512);
        const auto set = [&] (const char* name, float v) { auto* q = p.parameters().getParameter (name); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
        const auto at = [&] (const char* name) { return p.parameters().getRawParameterValue (name)->load(); };
        const auto all = [&] (float speed, float transpose, float free, float run) { return std::abs (at (id::speed) - speed) < 0.001f && at (id::transpose) == transpose && at (id::free) == free && at (id::run) == run; };
        p.roll();
        set (id::speed, -2.0f);
        set (id::transpose, 5.0f);
        set (id::free, 1.0f);
        set (id::run, 1.0f);
        const auto kept = soundFromXml (*toXml (p.shownSound()));
        p.roll();
        check (all (-2.0f, 5.0f, 1.0f, 1.0f), "a roll leaves Speed, Transpose, Free and Run alone");
        set (id::speed, 0.0f);
        set (id::transpose, -3.0f);
        set (id::free, 0.0f);
        set (id::run, 0.0f);
        const auto other = p.shownSound();
        p.recall (kept);
        h.play (2);
        check (p.shownSound() == kept && all (-2.0f, 5.0f, 1.0f, 1.0f), "a favourite brings back Speed, Transpose, Free and Run");
        p.goBack();
        check (p.shownSound() == other && all (0.0f, -3.0f, 0.0f, 0.0f), "and Back undoes all of it");
        p.goBack();
        check (all (-2.0f, -3.0f, 0.0f, 0.0f), "an earlier sound has its own Speed, and Transpose, Free and Run as last set by hand");
        auto old = toXml (kept);
        for (const auto* name : { id::speed, id::transpose, id::free, id::run })
            old->getChildByName ("Notes")->removeAttribute (name);
        const auto older = soundFromXml (*old);
        p.recall (older);
        check (! older.hasPlay && p.shownPatch() == kept.patch && all (-2.0f, -3.0f, 0.0f, 0.0f), "a favourite from before that leaves them as they are");
        p.reset();
        check (all (0.0f, -3.0f, 0.0f, 0.0f), "Reset puts Speed back, and leaves the rest");
        auto settings = p.rollSettings();
        check (! settings[Item::Speed], "Random leaves Speed alone at first");
    }

    // Landing on the bar: the old sound plays until then.
    {
        Processor p (scratch), other (scratch);
        p.setLanding (Landing::Bar);
        Host a (p, 512), b (other, 512);
        a.play (20);
        b.play (20);
        p.roll();
        const auto barAt = samplesPerStep * 16.0;
        while (a.now + 512 < (juce::int64) barAt)
        {
            a.play (1);
            b.play (1);
        }
        check (p.isLanding() && a.notes() == b.notes(), "a roll set to land on the bar leaves the old sound playing until it");
        a.play (2);
        check (! p.isLanding(), "and lands on it");
        a.head.playing = false;
        a.play (2);
        check (a.nothingSounding(), "with nothing left sounding");
    }
    // Automation: the same rolls on every render.
    {
        juce::String renders[2];
        auto rolledNotes = false;
        for (auto& notes : renders)
        {
            Processor p (scratch);
            auto* random = p.parameters().getParameter (id::random);
            Host h (p, 512);
            for (int bar = 0; bar < 6; ++bar)
            {
                random->setValueNotifyingHost (1.0f);
                h.play (40);
                random->setValueNotifyingHost (0.0f);
                h.play (120);
            }
            notes = h.notes();
            rolledNotes = ! (p.shownNotes() == NoteControls {});
            const auto parameterUntouched = p.parameters().getRawParameterValue (id::velocityMin)->load() == 30.0f && p.parameters().getRawParameterValue (id::length)->load() == NoteControls {}[NoteControl::Length];
            check (parameterUntouched, "it leaves the host's parameters alone");
            if (&notes == &renders[1])
            {
                const auto kept = p.shownSound();
                p.edit ([] (Patch& x) { x.nodes[0].muted = true; });
                h.play (2);
                check (p.shownNotes() == kept.notes, "and an edit keeps its NOTES with it");
                p.goBack();
                continue;
            }
            check (p.shownPatch().number >= 0, "an automated roll shows in the window");
            h.head.playing = false;
            h.play (1);
            h.head.playing = true;
            h.head.samples = 0;
            h.play (1);
            check (p.shownPatch() == startingPatch(), "and is gone when playback starts again");
        }
        check (renders[0].isNotEmpty() && renders[0] == renders[1], "automated Random plays the same notes on every render");
        check (rolledNotes, "and rolls NOTES too");
    }
    // Saving.
    processor.setLocked (Section::Wires, true);
    processor.setDensity ({ 7, 21 });
    processor.setLanding (Landing::Beat);
    juce::MemoryBlock saved;
    processor.getStateInformation (saved);
    Processor reopened (scratch);
    reopened.setStateInformation (saved.getData(), (int) saved.getSize());
    check (reopened.shownPatch() == processor.shownPatch() && reopened.locks().on == processor.locks().on
               && reopened.density().least == 7 && reopened.density().most == 21 && reopened.landing() == Landing::Beat,
           "the sound, locks, density and landing are saved");

    // A project from before nodes had paths of their own.
    {
        auto xml = juce::parseXML (toXml (processor.shownPatch())->toString().replace ("ownPaths=\"1\"", ""));
        const auto old = patchFromXml (*xml);
        check (! old.x.ownPaths && ! old.y.ownPaths, "nodes in an older sound still share a path");
        const auto settings = [] (const char* text) { return rollSettingsFromXml (juce::parseXML (text).get()); };
        const auto usual = settings ("<Random bunches=\"always\" wires=\"2 5\" spin=\"never\"/>"), chosen = settings ("<Random bunches=\"sometimes\" wires=\"3 6\"/>"),
                   kept = settings ("<Random version=\"2\" bunches=\"always\" wires=\"2 5\"/>");
        check (usual.bunches == Often::Never && usual.wires == RollSettings {}.wires && usual.spin == Often::Never && chosen.bunches == Often::Sometimes && chosen.wires.high == 6
                   && kept.bunches == Often::Always && kept.wires.high == 5, "old defaults of Random become the new ones, and choices stay");
    }
}

// What was played is what comes out as a clip.
void checkHistory (const juce::File& scratch)
{
    using namespace fd17;
    Processor processor (scratch);
    Host host (processor, 512);
    processor.roll();
    const auto barSamples = samplesPerStep * 16.0;
    while (host.now < (juce::int64) (barSamples * 9.0))
    {
        host.play (20);
        processor.collectHistory();
    }
    const auto span = processor.withHistory ([] (const History& h) { return h.snapped ({ 4.5, 31.0 }); });
    check (std::abs (span.start - 4.0) < 1.0e-6 && std::abs (span.end - 32.0) < 1.0e-6, "a selection snaps to the song's bars");

    const auto file = processor.writeClip (span);
    juce::MidiFile midi;
    {
        juce::FileInputStream stream (file);
        check (stream.openedOk() && midi.readFrom (stream) && midi.getNumTracks() == 1 && midi.getTimeFormat() == 960, "it is saved as " + file.getFileName());
    }
    if (midi.getNumTracks() == 1)
    {
        std::vector<std::array<double, 4>> played, clip; // start, pitch, velocity, end
        auto heard = host.heard;
        heard.updateMatchedPairs();
        const auto tick = [&] (double sample) { return sample / (samplesPerStep * 4.0) * 960.0 - span.start * 960.0; };
        const auto last = span.length() * 960.0;
        for (const auto* e : heard)
            if (const auto at = tick (e->message.getTimeStamp()); e->message.isNoteOn() && at > -0.05 && std::round (at) < last)
                played.push_back ({ at, (double) e->message.getNoteNumber(), (double) e->message.getVelocity(), e->noteOffObject == nullptr ? last : juce::jmin (last, tick (e->noteOffObject->message.getTimeStamp())) }); // or it still sounds
        // One struck again within the same tick is left out of the clip.
        played.erase (std::remove_if (played.begin(), played.end(), [all = played] (const auto& a)
        {
            return std::any_of (all.begin(), all.end(), [&] (const auto& b) { return b[1] == a[1] && b[0] > a[0] && std::llround (b[0]) == std::llround (a[0]); });
        }), played.end());
        juce::MidiMessageSequence track (*midi.getTrack (0));
        track.updateMatchedPairs();
        for (const auto* e : track)
            if (e->message.isNoteOn() && e->noteOffObject != nullptr)
                clip.push_back ({ e->message.getTimeStamp(), (double) e->message.getNoteNumber(), (double) e->message.getVelocity(), e->noteOffObject->message.getTimeStamp() });
        const auto order = [] (const auto& a, const auto& b) { return std::llround (a[0]) != std::llround (b[0]) ? a[0] < b[0] : a[1] < b[1]; };
        std::sort (played.begin(), played.end(), order);
        std::sort (clip.begin(), clip.end(), order);
        auto same = played.size() == clip.size() && ! played.empty();
        for (size_t i = 0; same && i < clip.size(); ++i)
            same = std::abs (played[i][0] - clip[i][0]) <= 1.0 && played[i][1] == clip[i][1] && played[i][2] == clip[i][2] && std::abs (played[i][3] - clip[i][3]) <= 1.5;
        check (same, "the clip has the " + juce::String ((int) clip.size()) + " notes that were played, to a tick (" + juce::String ((int) played.size()) + ")");
        check (std::abs (midi.getLastTimestamp() - 7.0 * 4.0 * 960.0) < 0.5, "and is exactly seven bars long: " + juce::String (midi.getLastTimestamp()) + " ticks, selection " + juce::String (last, 9));
    }
    file.deleteFile();
    check (processor.writeClip ({ 1.0, 1.0 }) == juce::File(), "an empty selection makes no file");

    // Stopping takes no room, and a loop is written out pass by pass.
    host.head.playing = false;
    host.play (4);
    processor.collectHistory();
    const auto stopped = processor.withHistory ([] (const History& h) { return h.now(); });
    host.play (400);
    processor.collectHistory();
    check (processor.withHistory ([] (const History& h) { return h.now(); }) == stopped, "time spent stopped takes no room");
    const auto count = processor.withHistory ([] (const History& h) { return h.notes().size(); });
    host.head.playing = true;
    for (int pass = 0; pass < 3; ++pass)
    {
        host.head.samples = 0;
        host.play ((int) (barSamples * 8.0 / 512.0) + 1); // long enough for a sparse sound to play
        processor.collectHistory();
    }
    check (processor.withHistory ([] (const History& h) { return h.notes().size(); }) > count
               && processor.withHistory ([] (const History& h) { return h.now(); }) > stopped + 95.9, "three passes of a loop are three passes");

    juce::MemoryBlock saved;
    processor.getStateInformation (saved);
    Processor reopened (scratch);
    reopened.setStateInformation (saved.getData(), (int) saved.getSize());
    const auto notes = processor.withHistory ([] (const History& h) { return h.notes().size(); });
    check (notes == reopened.withHistory ([] (const History& h) { return h.notes().size(); }), "the history is saved with the project (" + juce::String ((int) saved.getSize() / 1024) + " KB in all)");
    Host again (reopened, 512);
    again.play ((int) (barSamples * 9.0 / 512.0));
    reopened.collectHistory();
    check (reopened.withHistory ([&] (const History& h) { return h.notes().size() > notes && h.notes()[notes].start >= h.notes()[notes - 1].start; }), "and carries on after it");
}

// The mouse in the field: locking on, picking, dragging, turning, and hiding the rest.
void checkField (Host& host, Processor& processor, fd17::Panel& panel, juce::AudioProcessorEditor& editor, const juce::File& folder)
{
    using Kind = fd17::Field::Kind;
    auto& field = panel.field;
    const auto drag = [&] (juce::Point<float> from, juce::Point<float> to)
    {
        const auto now = juce::Time::getCurrentTime();
        const auto event = [&] (juce::Point<float> at, bool moved)
        {
            return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, juce::MouseInputSource::defaultPressure, 0.0f, 0.0f, 0.0f, 0.0f,
                                     &field, &field, now, from, now, 1, moved);
        };
        field.mouseDown (event (from, false));
        if (to != from)
            for (const auto along : { 0.5f, 1.0f })
                field.mouseDrag (event (from + (to - from) * along, true));
        field.mouseUp (event (to, to != from));
    };
    const auto click = [&] (juce::Point<float> at) { drag (at, at); };
    const auto findEmpty = [&]
    {
        for (float y = 20.0f; y < (float) field.getHeight() - 100.0f; y += 7.0f)
            for (float x = 20.0f; x < 600.0f; x += 7.0f)
                if (field.whatIsAt ({ x, y }).kind == Kind::Nothing)
                    return juce::Point<float> (x, y);
        return juce::Point<float>();
    };

    field.letGo();
    field.setOpacity (0.0f); // so no rail's tag is over a node
    animate (host, panel, 40);
    screenshot (editor, folder.getChildFile ("ui-no-rails.png"));
    int locked = 0;
    for (int n = 0; n < processor.shownPatch().nodeCount; ++n)
    {
        field.letGo();
        click (field.nodeOnScreen (n));
        const auto at = field.target();
        locked += at >= 0 && field.nodeOnScreen (at).getDistanceFrom (field.nodeOnScreen (n)) < 16.0f ? 1 : 0; // or one right on top of it
    }
    check (locked == processor.shownPatch().nodeCount, "a click on each node locks on to it (" + juce::String (locked) + ")");
    auto none = true;
    for (float x = 0.0f; x < 900.0f; x += 9.0f)
        for (float y = 0.0f; y < 500.0f; y += 9.0f)
            none = none && field.whatIsAt ({ x, y }).kind != Kind::Rail;
    check (none, "rails that can't be seen can't be picked");
    field.setOpacity (1.0f);
    check (processor.library.railOpacity() == 1.0f, "the opacity is kept");

    {
        const auto count = processor.shownPatch().nodeCount;
        const auto press = [&] (const char* tip)
        {
            panel.refresh();
            for (auto* box : panel.getChildren())
                for (auto* c : box->getChildren())
                    if (auto* b = dynamic_cast<fd17::IconButton*> (c); b != nullptr && box->isVisible() && b->getTooltip() == tip)
                        b->onClick();
        };
        field.lockOn (count - 1);
        press ("Next node");
        const auto next = field.target();
        press ("Previous node");
        const auto back = field.target();
        press ("Previous node");
        check (next == 0 && back == count - 1 && field.target() == juce::jmax (0, count - 2), "the arrows in a node's box go to the next one and back, and round");
    }
    field.lockOn (7);
    animate (host, panel, 8);
    screenshot (editor, folder.getChildFile ("ui-seeking.png"));
    animate (host, panel, 80);
    screenshot (editor, folder.getChildFile ("ui-locked.png"));
    panel.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
    check (field.target() < 0, "Escape lets go");
    field.lockOn (3);
    click (findEmpty());
    check (field.target() < 0 && field.picked() < 0, "and so does a click on nothing");

    // Each rail, by its handles and by its middle, from the front and from the side.
    processor.setLocked (fd17::Section::Wires, false);
    processor.edit ([] (fd17::Patch& p)
    {
        p.wireCount = 2;
        p.wires[0] = p.wires[1] = {};
        p.wires[0].width = 0.2f;
        p.wires[1].width = 0.16f;
        fd17::placeRail (p.wires[0], true, -0.3f);
        fd17::placeRail (p.wires[1], false, 0.2f);
    });
    for (const auto front : { false, true })
    {
        field.setFront (front);
        for (int w = 0; w < 2; ++w)
        {
            field.pick (w);
            animate (host, panel, 60);
            const auto wire = [&] { return processor.shownPatch().wires[(size_t) w]; };
            const auto before = wire();
            const auto low = field.handleOnScreen (w, -1), high = field.handleOnScreen (w, 1);
            drag (high, high + (high - low) * 0.5f);
            const auto wider = wire();
            check (std::abs (wider.width - before.width * 2.0f) < 0.06f && std::abs (wider.middle() - before.middle()) < 0.01f, "a handle widens a rail to where it's dragged");
            animate (host, panel, 1);
            const auto wideLow = field.handleOnScreen (w, -1), wideHigh = field.handleOnScreen (w, 1), middle = (wideLow + wideHigh) * 0.5f;
            for (int i = 0; i < 200 && field.whatIsAt (middle).kind == Kind::Node; ++i) // one on its way past
                animate (host, panel, 1);
            drag (middle, middle + (wideHigh - wideLow) * 0.5f);
            check (std::abs (wire().middle() - wider.middle() - wider.half()) < 0.06f && std::abs (wire().width - wider.width) < 1.0e-5f, "and its middle moves it there");
        }
    }
    field.setFront (true);
    field.pick (1);
    animate (host, panel, 60);
    screenshot (editor, folder.getChildFile ("ui-front.png"));
    field.setFront (false);
    field.pick (0);
    animate (host, panel, 60);
    screenshot (editor, folder.getChildFile ("ui-rail.png"));
    field.addRail();
    check (processor.shownPatch().wireCount == 3 && field.picked() == 2, "+ RAIL adds one and picks it");
    field.removePicked();
    check (processor.shownPatch().wireCount == 2 && field.picked() < 0, "and Delete takes it away");
    {
        const auto was = processor.library.lightTheme();
        const auto before = processor.shownPatch();
        auto* stripes = dynamic_cast<juce::Button*> (panel.getComponentAt (46, fd17::Panel::height - 30));
        check (stripes != nullptr && stripes->getName() == "Theme", "the stripes are a button of their own");
        if (stripes != nullptr)
        {
            stripes->onClick();
            check (processor.library.lightTheme() != was && processor.shownPatch() == before, "and switch the theme, not the sound");
            stripes->onClick();
            check (processor.library.lightTheme() == was, "and back");
        }
    }
    {
        const auto before = processor.shownPatch();
        for (auto* c : field.getChildren())
            if (auto* dice = dynamic_cast<fd17::IconButton*> (c); dice != nullptr && dice->getTooltip() == "Randomise rails")
                dice->onClick();
        animate (host, panel, 2);
        auto now = processor.shownPatch();
        check (! (now == before), "the dice in the field rolls the rails");
        now.wires = before.wires;
        now.wireCount = before.wireCount;
        now.number = before.number;
        check (now == before, "and nothing else");
        field.letGo();
    }

    panel.keyPressed (juce::KeyPress ('h', juce::ModifierKeys(), 'h'));
    field.lockOn (1);
    animate (host, panel, 90);
    check (field.isAlone() && field.getBounds() == panel.getLocalBounds() && panel.getComponentAt (40, 400) == &field, "H leaves only the field, over the whole window");
    screenshot (editor, folder.getChildFile ("ui-hidden.png"));
    panel.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
    check (! field.isAlone() && field.getWidth() < 1000 && panel.getComponentAt (40, 400) != &field, "and Escape brings the rest back");
    field.letGo();
    animate (host, panel, 60);
    screenshot (editor, folder.getChildFile ("ui-plain.png"));
}

void checkWindow (const juce::File& folder, const juce::File& scratch)
{
    Processor processor (scratch);
    const std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    auto& panel = dynamic_cast<fd17::Editor&> (*editor).panel;
    Host host (processor, 512);
    animate (host, panel, 120);
    screenshot (*editor, folder.getChildFile ("ui-start.png"));
    processor.roll();
    animate (host, panel, 90);
    screenshot (*editor, folder.getChildFile ("ui-roll.png"));
    panel.showRollAt (260.0);
    screenshot (*editor, folder.getChildFile ("ui-rolling.png"));
    panel.showRollAt (9999.0);

    processor.edit ([] (fd17::Patch& p)
    {
        p.x.wave = p.y.wave = fd17::Wave::Random;
        p.x.fm = p.y.fm = 0.6f;
        p.x.am = p.y.am = 0.4f;
    });
    processor.setLocked (fd17::Section::Scale, false);
    processor.parameters().getParameter (fd17::id::free)->setValueNotifyingHost (1.0f);
    animate (host, panel, 90);
    screenshot (*editor, folder.getChildFile ("ui-random-motion.png"));

    // The busiest it gets, with a wire picked and things locked.
    fd17::Rng rng (12);
    processor.edit ([&] (fd17::Patch& p)
    {
        p.nodeCount = fd17::maxNodes;
        p.nodes[4].muted = true;
        p.x.variation = 0.5f;
        while (fd17::addWire (p, rng.bipolar() * 0.8f) >= 0)
        {
            auto& w = p.wires[(size_t) p.wireCount - 1];
            fd17::setWidth (w, rng.uniform() * 0.4f);
            if (rng.range (0, 1) == 1)
                fd17::turnWire (w);
            w.pitch = rng.range (-12, 12);
            w.chance = rng.uniform();
        }
    });
    processor.setLocked (fd17::Section::Wires, true);
    processor.parameters().getParameter (fd17::id::run)->setValueNotifyingHost (1.0f);
    panel.field.pick (3);
    animate (host, panel, 90);
    screenshot (*editor, folder.getChildFile ("ui-busy.png"));
    panel.strip().select ({ 9.0, 14.0 });
    panel.refresh();
    screenshot (*editor, folder.getChildFile ("ui-selected.png"));
    panel.setLight (true);
    screenshot (*editor, folder.getChildFile ("ui-busy-light.png"));

    // What a frame of the field costs, spaced out as in a window: Direct2D stalls otherwise.
    {
        juce::Image image (juce::Image::ARGB, panel.field.getWidth(), panel.field.getHeight(), false);
        std::vector<double> took;
        for (int i = 0; i < 60; ++i)
        {
            const auto started = juce::Time::getMillisecondCounterHiRes();
            {
                juce::Graphics g (image);
                panel.field.paint (g);
            }
            took.push_back (juce::Time::getMillisecondCounterHiRes() - started);
            juce::Thread::sleep (12);
        }
        std::nth_element (took.begin(), took.begin() + 30, took.end());
        check (took[30] < 8.0, "the busiest field takes " + juce::String (took[30], 2) + " ms to draw");
    }
    panel.setLight (false);
    checkField (host, processor, panel, *editor, folder);
    {
        // A project from before rails.
        Processor old (scratch);
        old.edit ([] (fd17::Patch& p)
        {
            p.wires[0] = { -0.7f, -0.6f, -0.2f, 0.8f, 5, 0.6f };
            p.wires[1] = { 0.5f, 0.7f, 0.6f, -0.8f, 0, 1.0f, 0.0f, fd17::Direction::Forward, fd17::Part::Bass };
        });
        const std::unique_ptr<juce::AudioProcessorEditor> window (old.createEditor());
        auto& oldPanel = dynamic_cast<fd17::Editor&> (*window).panel;
        Host oldHost (old, 512);
        oldPanel.field.pick (0);
        animate (oldHost, oldPanel, 90);
        screenshot (*window, folder.getChildFile ("ui-old-wires.png"));
    }
    editor->setSize (fd17::Panel::width * 2 / 3, fd17::Panel::height * 2 / 3);
    screenshot (*editor, folder.getChildFile ("ui-small.png"));
    editor->setSize (fd17::Panel::width, fd17::Panel::height);
    {
        juce::AudioBuffer<float> audio (2, 512);
        juce::MidiBuffer midi;
        processor.processBlockBypassed (audio, midi);
        panel.refresh();
        screenshot (*editor, folder.getChildFile ("ui-bypassed.png"));
    }

    // The settings page: a change is kept by the project, and new copies start with it.
    {
        panel.setLight (false);
        panel.showSettings (true);
        screenshot (*editor, folder.getChildFile ("ui-settings.png"));
        fd17::SettingsPage* page = nullptr;
        for (auto* c : panel.getChildren())
            page = page != nullptr ? page : dynamic_cast<fd17::SettingsPage*> (c);
        juce::StringArray silent, outside;
        for (auto* c : page->getChildren())
        {
            const auto* tip = dynamic_cast<juce::TooltipClient*> (c);
            if (tip == nullptr || const_cast<juce::TooltipClient*> (tip)->getTooltip().isEmpty())
                silent.add (c->getTitle());
            if (auto* hit = page->getComponentAt (c->getBounds().getCentre()); ! page->getLocalBounds().contains (c->getBounds()) || (hit != c && ! c->isParentOf (hit)))
                outside.add (c->getName() + c->getTitle());
            if (auto* choice = dynamic_cast<fd17::Segments*> (c); choice != nullptr && choice->getTitle() == "Bass")
                choice->onPick (0);
            else if (choice != nullptr && choice->getTitle() == "Chords")
                choice->onPick (2);
        }
        check (silent.isEmpty() && outside.isEmpty(), "every setting has a tooltip and can be reached " + silent.joinIntoString (", ") + outside.joinIntoString (", "));
        check (processor.rollSettings().bass == fd17::Often::Never, "a setting is taken at once");
        processor.setLocked (fd17::Section::Wires, false);
        processor.roll();
        check (! processor.shownPatch().has (fd17::Part::Bass) && processor.shownPatch().has (fd17::Part::Chord), "and Random keeps to it");
        {
            const auto length = [&] { return processor.shownNotes()[fd17::NoteControl::Strength]; };
            for (auto* c : page->getChildren()) // the only one called Pull is NOTES'
                if (auto* b = dynamic_cast<fd17::OutlineButton*> (c); b != nullptr && (b->getName() == "Pull" || b->getName() == "Scale"))
                {
                    b->setToggleState (b->getName() == "Scale", juce::dontSendNotification);
                    b->onClick();
                }
            const auto was = length();
            auto kept = true;
            for (int i = 0; i < 12; ++i)
            {
                processor.roll();
                kept = kept && length() == was;
            }
            check (kept && ! processor.locks()[fd17::Section::Scale], "a switched off control stays put through Random, and Scale goes by its lock");
        }
        check (Processor (scratch).rollSettings() == processor.rollSettings(), "a new copy starts with the same settings");
        juce::MemoryBlock saved;
        processor.getStateInformation (saved);
        processor.setRollSettings ({});
        Processor reopened (scratch);
        reopened.setStateInformation (saved.getData(), (int) saved.getSize());
        check (reopened.rollSettings().bass == fd17::Often::Never, "and a project keeps its own");
        panel.showSettings (false);
        panel.refresh();
    }

    // Every control says what it is, in a few words, and none overlaps another.
    juce::StringArray missing, longOnes, covered;
    const std::function<void (juce::Component&)> look = [&] (juce::Component& parent)
    {
        for (auto* c : parent.getChildren())
        {
            const auto name = c->getName() + c->getTitle();
            const auto isGroup = c->getNumChildComponents() > 0 && c != &panel.field;
            if (auto* tip = dynamic_cast<juce::TooltipClient*> (c); tip != nullptr && c != &panel.field)
            {
                const auto text = tip->getTooltip();
                if (text.isEmpty())
                    missing.add (name);
                else if (juce::StringArray::fromTokens (text, " ", "").size() > 7)
                    longOnes.add (text);
            }
            if (c->isVisible() && ! isGroup && dynamic_cast<fd17::SwitchedOff*> (c) == nullptr && c->getWidth() > 0)
                if (const auto middle = panel.getLocalPoint (c, c->getLocalBounds().getCentre()); panel.getComponentAt (middle) != c)
                    if (bool ignoresMouse = false, childrenDo = false; c->getInterceptsMouseClicks (ignoresMouse, childrenDo), ignoresMouse)
                        covered.add (name);
            if (isGroup && c->isVisible())
                look (*c);
        }
    };
    panel.field.letGo();
    panel.refresh();
    look (panel);
    panel.field.pick (0);
    panel.refresh();
    look (panel);
    panel.field.lockOn (0);
    panel.refresh();
    look (panel);
    check (missing.isEmpty(), "every control has a tooltip " + missing.joinIntoString (", "));
    check (longOnes.isEmpty(), "and none is long " + longOnes.joinIntoString (", "));
    check (covered.isEmpty(), "a click on each control reaches it " + covered.joinIntoString (", "));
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
    checkEdits();
    const auto scratch = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("fd17-hostcheck", {}, false);
    checkRolls (scratch);
    checkHistory (scratch);
    checkWindow (output, scratch);
    scratch.deleteRecursively();
    std::cout << (failures == 0 ? juce::String ("all checks passed") : juce::String (failures) + " checks failed") << std::endl;
    return failures;
}
