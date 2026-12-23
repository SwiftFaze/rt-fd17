#include "Processor.h"

#include "Editor.h"
#include "dsp/Rng.h"

namespace fd17
{

namespace
{
constexpr size_t historyLimit = 500;
}

Processor::Processor (juce::File libraryFolder)
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      library (libraryFolder),
      state (*this, nullptr, "RtFd17", createParameterLayout())
{
    random = state.getRawParameterValue (id::random);
    runs = state.getRawParameterValue (id::run);
    transpose = state.getRawParameterValue (id::transpose);
    speed = state.getRawParameterValue (id::speed);
    quantize = state.getRawParameterValue (id::quantize);
    strength = state.getRawParameterValue (id::strength);
    length = state.getRawParameterValue (id::length);
    motion = state.getRawParameterValue (id::motion);
    velocityMin = state.getRawParameterValue (id::velocityMin);
    velocityMax = state.getRawParameterValue (id::velocityMax);
    visited.push_back (edited);
    out.ensureSize (Engine::maxEvents * 16);
    startTimerHz (10);
}

//== The sound

Patch Processor::editedPatch() const
{
    const juce::SpinLock::ScopedLockType lock (editedLock);
    return edited;
}

Patch Processor::shownPatch() const
{
    if (overlayIsShown)
    {
        const juce::SpinLock::ScopedLockType lock (overlayLock);
        return overlayShown;
    }
    return editedPatch();
}

void Processor::projectChanged() { updateHostDisplay (ChangeDetails {}.withNonParameterStateChanged (true)); }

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
    overlayIsShown = false;
    if (newSound && landing() != Landing::Now && shown.active)
        waitingToLand = true; // the audio thread says when it has
    projectChanged();
}

void Processor::edit (const std::function<void (Patch&)>& change)
{
    const auto before = shownPatch();
    auto patch = before;
    change (patch);
    if (patch != before)
        apply (patch, false);
}

void Processor::remember (const Patch& patch)
{
    visited.resize (cursor + 1);
    visited.push_back (patch);
    if (visited.size() > historyLimit)
        visited.erase (visited.begin());
    cursor = visited.size() - 1;
}

void Processor::travel (int steps)
{
    const auto target = (int) cursor + steps;
    if (target < 0 || target >= (int) visited.size())
        return;
    visited[cursor] = shownPatch(); // with any tweaks made since
    cursor = (size_t) target;
    apply (visited[cursor], true);
}

void Processor::recall (const Patch& patch)
{
    visited[cursor] = shownPatch();
    remember (patch);
    apply (patch, true);
}

//== Random

Locks Processor::locks() const
{
    Locks l;
    for (int s = 0; s < numSections; ++s)
        l.on[(size_t) s] = (lockBits.load() >> s & 1) != 0;
    return l;
}

void Processor::setLocked (Section s, bool on)
{
    const auto bit = 1 << (int) s;
    lockBits = on ? lockBits.load() | bit : lockBits.load() & ~bit;
    projectChanged();
}

bool Processor::canRoll() const
{
    const auto l = locks();
    return ! (l[Section::Motion] && l[Section::Wires] && l[Section::Pitch]);
}

Density Processor::density() const { return { fewestNotes.load(), mostNotes.load() }; }

void Processor::setDensity (Density d)
{
    fewestNotes = juce::jlimit (1, highestDensity, juce::jmin (d.least, d.most));
    mostNotes = juce::jlimit (1, highestDensity, juce::jmax (d.least, d.most));
    projectChanged();
}

void Processor::setLanding (Landing l)
{
    landingWhen = (int) l;
    projectChanged();
}

void Processor::roll()
{
    if (canRoll())
        recall (makeRoll (dice.nextInt (numRolls), shownPatch(), locks(), density()));
}

void Processor::rollOwn (Section section)
{
    if (locks()[section])
        return;
    const auto number = dice.nextInt (numRolls);
    if (section == Section::Notes)
        rollNotes (number);
    else
        recall (rollSection (number, shownPatch(), section, density()));
}

// NOTES are host parameters, so the host's undo covers them, not Back.
void Processor::rollNotes (int number)
{
    Rng r (hashOf ((uint64_t) number, 2, 0x9179));
    const auto set = [this] (const char* parameter, float value)
    {
        auto* p = state.getParameter (parameter);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    };
    const int grids[] { 3, 3, 4, 5, 5, 5, 5, 6, 7, 7 }; // mostly eighths and sixteenths
    set (id::quantize, (float) grids[r.range (0, 9)]);
    set (id::strength, r.range (0, 2) == 0 ? 0.5f + 0.5f * r.uniform() : 1.0f);
    set (id::length, (float) r.range (1, 8));
    set (id::motion, r.range (0, 1) == 0 ? r.uniform() : 0.0f);
    const auto low = r.range (15, 75);
    set (id::velocityMin, (float) low);
    set (id::velocityMax, (float) r.range (juce::jmin (120, low + 25), 127));
}

void Processor::reset() { recall (startingPatch()); }

//== History

void Processor::collectHistory()
{
    const juce::ScopedLock lock (historyLock); // the queue takes one reader, and hosts may save from any thread
    const auto now = clockShown.load();        // before reading: everything up to here is in the queue
    const auto scope = logQueue.read (logQueue.getNumReady());
    scope.forEach ([this] (int i)
    {
        auto item = logged[(size_t) i];
        item.at += historyBase;
        history.add (item);
    });
    history.moveTo (now + historyBase, bpmShown.load());
}

juce::File Processor::writeClip (Span span) const
{
    const juce::ScopedLock lock (historyLock);
    const auto notes = history.notesIn (span);
    if (notes.empty())
        return {};
    constexpr double ticks = 960.0;
    juce::MidiMessageSequence track;
    for (const auto& n : notes)
    {
        const auto start = std::round (n.start * ticks), end = std::round ((n.start + n.length) * ticks);
        track.addEvent (juce::MidiMessage::noteOn (1, n.pitch, (juce::uint8) n.velocity), start);
        track.addEvent (juce::MidiMessage::noteOff (1, n.pitch), juce::jmax (start + 1.0, end));
    }
    track.updateMatchedPairs();
    track.sort();
    track.addEvent (juce::MidiMessage::endOfTrack(), std::round (span.length() * ticks)); // the clip is as long as the selection

    juce::MidiFile midi;
    midi.setTicksPerQuarterNote ((int) ticks);
    midi.addTrack (track);

    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("RT-FD17");
    folder.createDirectory();
    // Live copies the notes, so a day is more than enough. Newer ones may be another copy's.
    for (const auto& old : folder.findChildFiles (juce::File::findFiles, false, "RT-FD17*.mid"))
        if (old.getLastModificationTime() < juce::Time::getCurrentTime() - juce::RelativeTime::days (1))
            old.deleteFile();

    const auto number = history.numberAt (span.start);
    const auto bars = span.length() / 4.0;
    const auto file = folder.getNonexistentChildFile ("RT-FD17" + (number >= 0 ? " " + juce::String (number).paddedLeft ('0', 4) : juce::String())
                                                          + " " + juce::String (bars, std::abs (bars - std::round (bars)) < 0.01 ? 0 : 1) + (std::abs (bars - 1.0) < 0.01 ? " bar" : " bars"), ".mid");
    if (auto stream = file.createOutputStream())
        if (midi.writeTo (*stream, 0))
            return file;
    return {};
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

// Swaps the sound the engine plays.
void Processor::land (const Patch& patch, bool isOverlay)
{
    if (isOverlay)
        overlay = patch;
    else
        held = patch;
    overlayOn = isOverlay;
    arrives = false;
    engine.newPatch();
}

void Processor::takeIncoming()
{
    const juce::SpinLock::ScopedTryLockType lock (incomingLock);
    if (! lock.isLocked() || ! incoming.waiting)
        return;
    incoming.waiting = false;
    if (incoming.newSound)
    {
        arriving = incoming.patch;
        arrivingIsOverlay = false;
        arrives = true;
    }
    else if (arrives) // an edit of the sound that's about to land
    {
        arriving = incoming.patch;
        arrivingIsOverlay = false;
    }
    else
    {
        held = incoming.patch;
        overlayOn = false; // an automated roll, if one was playing, was kept and edited
    }
    overlayDirty = false;
}

// Rolls from automation. The number comes from the place in the song, to the nearest
// sixteenth, so a bounce gets the same sounds every time.
void Processor::rollFromSong (const Song& song)
{
    if (! canRoll())
        return;
    const auto slot = song.playing ? (uint64_t) std::llround (song.ppq * 4.0) : ++idleRolls;
    const auto number = (int) (hashOf (slot, song.playing ? 21 : 22, 0) % (uint64_t) numRolls);
    arriving = makeRoll (number, held, locks(), density());
    arrivingIsOverlay = true;
    arrives = overlayDirty = true;
}

void Processor::dropOverlay()
{
    if (arrives && arrivingIsOverlay)
        arrives = false;
    if (overlayOn)
        land (held, false);
    if (overlayIsShown.exchange (false) || overlayDirty)
        overlayDirty = false;
}

// How far into the block the waiting sound lands, or numSamples when it's later.
int Processor::samplesToLanding (const Song& song, double from, int numSamples) const
{
    const auto when = (Landing) landingWhen.load();
    if (when == Landing::Now || ! engine.isActive())
        return 0;
    const auto unit = when == Landing::Beat ? 1.0 : song.barBeats;
    const auto origin = when == Landing::Bar && song.playing ? song.barStart : 0.0;
    const auto line = origin + std::ceil ((from - origin) / unit - 1.0e-9) * unit;
    const auto samples = std::ceil ((line - from) * 60.0 * getSampleRate() / song.bpm - 1.0e-4);
    return samples >= numSamples ? numSamples : juce::jmax (0, (int) samples);
}

Settings Processor::readSettings() const
{
    Settings s;
    s.run = runs->load() > 0.5f;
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

Processor::Song Processor::readSong() const
{
    Song song;
    if (auto* host = getPlayHead())
        if (const auto position = host->getPosition())
        {
            song.bpm = juce::jlimit (20.0, 999.0, position->getBpm().orFallback (120.0));
            if (const auto signature = position->getTimeSignature())
                if (signature->numerator > 0 && signature->denominator > 0)
                    song.barBeats = 4.0 * signature->numerator / signature->denominator;
            if (const auto ppq = position->getPpqPosition())
            {
                song.ppq = *ppq;
                song.playing = position->getIsPlaying();
            }
            song.barStart = position->getPpqPositionOfLastBarStart().orFallback (0.0);
        }
    return song;
}

void Processor::send (juce::MidiBuffer& midi, int offset)
{
    for (int i = 0; i < engine.numEvents(); ++i)
    {
        const auto& e = engine.events()[i];
        midi.addEvent (e.on ? juce::MidiMessage::noteOn (1, e.pitch, (juce::uint8) e.velocity) : juce::MidiMessage::noteOff (1, e.pitch), offset + e.sample);
    }
}

void Processor::log (const HistoryItem& item)
{
    const auto scope = logQueue.write (1); // full: lost to the history, never to the output
    scope.forEach ([&] (int i) { logged[(size_t) i] = item; });
}

// Notes ended by stopping.
void Processor::logEnds()
{
    for (int i = 0; i < engine.numEvents(); ++i)
        log ({ HistoryItem::Kind::NoteOff, (uint8_t) engine.events()[i].pitch, 0, 0, 0, clock, 0.0f });
}

// The bar lines and notes of the part just played. Only called while notes can come.
void Processor::logBlock (const Song& song, double from, int numSamples)
{
    const auto beatsPerSample = song.bpm / (60.0 * getSampleRate());
    const auto to = from + numSamples * beatsPerSample;
    const auto origin = song.playing ? song.barStart : 0.0;
    auto line = origin + std::ceil ((from - origin) / song.barBeats - 1.0e-6) * song.barBeats;
    if (std::abs (from - expected) > 0.01 && line - from > 0.01)
        log ({ HistoryItem::Kind::Bar, 0, 0, 0, 0, clock, 0.0f }); // it starts, or jumps, partway through a bar
    for (; line < to - 1.0e-6 * song.barBeats; line += song.barBeats)
        log ({ HistoryItem::Kind::Bar, 0, 0, 0, 0, clock + juce::jmax (0.0, line - from), 0.0f });
    for (int i = 0; i < engine.numEvents(); ++i)
    {
        const auto& e = engine.events()[i];
        log ({ e.on ? HistoryItem::Kind::NoteOn : HistoryItem::Kind::NoteOff, (uint8_t) e.pitch, (uint8_t) e.velocity, (uint8_t) e.node, 0,
               clock + e.sample * beatsPerSample, (float) ((double) e.length * beatsPerSample) });
    }
    clock += numSamples * beatsPerSample;
    expected = to;
}

void Processor::publish()
{
    for (int n = 0; n < maxNodes; ++n)
    {
        const auto p = engine.nodeAt (playing(), n);
        shown.x[(size_t) n] = (float) p.x;
        shown.y[(size_t) n] = (float) p.y;
    }
    shown.active = engine.isActive();
    shown.transposedTo = engine.transposedTo();
    waitingToLand = arrives;
    clockShown = clock;
    if (overlayDirty)
    {
        const juce::SpinLock::ScopedTryLockType lock (overlayLock);
        if (lock.isLocked()) // or try again next block
        {
            overlayShown = arrives ? arriving : overlay;
            overlayIsShown = true;
            overlayDirty = false;
        }
    }
}

// Part of a block with one sound.
void Processor::run (const Song& song, const Settings& settings, int start, int numSamples, int numIn, juce::MidiBuffer& midi)
{
    if (numSamples <= 0)
        return;
    Transport transport = song;
    transport.ppq += start * song.bpm / (60.0 * getSampleRate());
    std::array<NoteIn, 256> part;
    int count = 0;
    for (int i = 0; i < numIn; ++i)
        if (const auto at = notesIn[(size_t) i].sample; at >= start && at < start + numSamples)
            part[(size_t) count++] = { at - start, notesIn[(size_t) i].note };
    const auto from = song.playing ? transport.ppq : engine.beat();
    engine.process (transport, settings, playing(), part.data(), count, numSamples);
    send (midi, start);
    if (engine.isActive())
        logBlock (song, from, numSamples);
    else
    {
        logEnds();
        expected = -1.0e9;
    }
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

    const auto song = readSong();
    const auto settings = readSettings();
    const auto numSamples = audio.getNumSamples();
    bpmShown = song.bpm;
    takeIncoming();
    if (song.playing && (! wasPlaying || song.ppq < lastPpq - 0.01))
        dropOverlay();
    wasPlaying = song.playing;
    lastPpq = song.ppq;

    const auto randomIsDown = random->load() > 0.5f;
    if (randomIsDown && ! randomWasDown)
        rollFromSong (song);
    randomWasDown = randomIsDown;

    out.clear();
    int done = 0;
    if (arrives)
        if (const auto at = samplesToLanding (song, song.playing ? song.ppq : engine.beat(), numSamples); at < numSamples)
        {
            run (song, settings, 0, at, numIn, out);
            land (arriving, arrivingIsOverlay);
            if (playing().number >= 0)
                log ({ HistoryItem::Kind::Roll, 0, 0, 0, playing().number, clock, 0.0f });
            done = at;
        }
    run (song, settings, done, numSamples - done, numIn, out);
    midi.swapWith (out); // what came in goes no further
    publish();
}

void Processor::processBlockBypassed (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    hostBypassed = true;
    audio.clear();
    midi.clear();
    takeIncoming();
    if (arrives)
        land (arriving, arrivingIsOverlay);
    engine.silence();
    send (midi, 0);
    logEnds();
    expected = -1.0e9;
    publish();
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }

//== Saving

void Processor::getStateInformation (juce::MemoryBlock& destination)
{
    juce::XmlElement xml ("RtFd17Project");
    xml.addChildElement (state.copyState().createXml().release());
    xml.addChildElement (toXml (editedPatch()).release());
    xml.setAttribute ("locks", lockBits.load());
    xml.setAttribute ("least", fewestNotes.load());
    xml.setAttribute ("most", mostNotes.load());
    xml.setAttribute ("landing", landingWhen.load());
    collectHistory();
    const auto played = withHistory ([] (const History& h) { return h.isEmpty() ? std::vector<uint8_t>() : h.save(); });
    if (! played.empty())
    {
        juce::MemoryOutputStream packed;
        {
            juce::GZIPCompressorOutputStream zip (packed, 1);
            zip.write (played.data(), played.size());
        }
        xml.createNewChildElement ("History")->addTextElement (juce::Base64::toBase64 (packed.getData(), packed.getDataSize()));
    }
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
    lockBits = xml->getIntAttribute ("locks") & ((1 << numSections) - 1);
    setDensity ({ xml->getIntAttribute ("least", Density {}.least), xml->getIntAttribute ("most", Density {}.most) });
    landingWhen = juce::jlimit (0, 2, xml->getIntAttribute ("landing"));
    {
        collectHistory(); // what came before belongs to the project being replaced
        juce::MemoryOutputStream packed;
        juce::MemoryBlock played;
        if (const auto* e = xml->getChildByName ("History"); e != nullptr && juce::Base64::convertFromBase64 (packed, e->getAllSubText()))
        {
            juce::MemoryInputStream in (packed.getData(), packed.getDataSize(), false);
            juce::GZIPDecompressorInputStream unzip (in);
            unzip.readIntoMemoryBlock (played, 4 * 1024 * 1024);
        }
        const juce::ScopedLock lock (historyLock);
        history.load (static_cast<const uint8_t*> (played.getData()), played.getSize());
        historyBase = history.now() - clockShown.load();
    }
    juce::MessageManager::callAsync ([weak = juce::WeakReference<Processor> (this)]
    {
        if (weak == nullptr)
            return;
        weak->visited = { weak->editedPatch() };
        weak->cursor = 0;
    });
}

} // namespace fd17

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new fd17::Processor(); }
