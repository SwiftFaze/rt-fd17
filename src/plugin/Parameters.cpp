#include "Parameters.h"

namespace fd17
{

namespace
{
const juce::StringArray gridNames { "Off", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
const juce::StringArray lengthNames { "1/64", "1/32", "1/32D", "1/16", "1/16D", "1/8", "1/8D", "1/4", "1/4D", "1/2", "1/1" };

juce::String speedText (float octaves)
{
    const auto times = std::exp2 (octaves);
    return "x" + juce::String (times, times < 0.1f ? 3 : 2);
}
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout p;
    const auto pid = [] (const char* name) { return ParameterID { name, 1 }; };
    const auto percent = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return percentText (v); });

    p.add (std::make_unique<AudioParameterBool> (pid (id::random), "Random", false));
    p.add (std::make_unique<AudioParameterBool> (pid (id::run), "Run", false));
    p.add (std::make_unique<AudioParameterInt> (pid (id::transpose), "Transpose", -24, 24, 0,
                                                AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return semitoneText (v); })));
    p.add (std::make_unique<AudioParameterFloat> (pid (id::speed), "Speed", NormalisableRange<float> (-4.0f, 0.0f), 0.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return speedText (v); })));
    p.add (std::make_unique<AudioParameterChoice> (pid (id::quantize), "Quantize", gridNames, 5));
    p.add (std::make_unique<AudioParameterFloat> (pid (id::strength), "Strength", NormalisableRange<float> (0.0f, 1.0f), 1.0f, percent));
    p.add (std::make_unique<AudioParameterChoice> (pid (id::length), "Length", lengthNames, 9));
    p.add (std::make_unique<AudioParameterFloat> (pid (id::motion), "Motion", NormalisableRange<float> (0.0f, 1.0f), 0.0f, percent));
    p.add (std::make_unique<AudioParameterInt> (pid (id::velocityMin), "Velocity Min", 1, 127, 30));
    p.add (std::make_unique<AudioParameterInt> (pid (id::velocityMax), "Velocity Max", 1, 127, 120));
    p.add (std::make_unique<AudioParameterBool> (pid (id::free), "Free", false));
    return p;
}

juce::String catalogueNumber (int number) { return number < 0 ? juce::String ("FD ----") : "FD " + juce::String (number).paddedLeft ('0', 4); }
juce::String noteName (int note) { return juce::MidiMessage::getMidiNoteName (note, true, true, 3); }

juce::String freqText (const AxisLfo& lfo)
{
    if (! lfo.sync)
    {
        const auto hz = freeHz (lfo.freq);
        return juce::String (hz, hz < 1.0 ? 2 : 1) + " Hz";
    }
    const auto beats = cycleBeats[(size_t) cycleIndex (lfo.freq)];
    if (beats >= 4.0)
        return juce::String (beats / 4.0) + (beats > 4.0 ? " bars" : " bar");
    return beats == 1.0 ? juce::String ("1 beat") : juce::String (beats) + " beats";
}

juce::String phaseText (float v) { return juce::String (juce::roundToInt (phaseCycles (v) * 360.0)) + juce::String::charToString (0xb0); }
juce::String variationText (float v) { return juce::String (variationRatio (v) * 100.0, 1) + "%"; }
juce::String percentText (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }
juce::String semitoneText (int v) { return (v > 0 ? "+" : "") + juce::String (v) + " st"; }
juce::String stretchText (float v)
{
    const auto times = std::exp2 (v);
    return "x" + juce::String (times, times < 1.0f ? 2 : 1);
}

juce::String widthText (float v) { return v <= 0.0f ? juce::String ("Line") : juce::String (juce::roundToInt (v * 50.0f)) + "%"; }

juce::String railName (const Wire& w, bool brief)
{
    const auto adds = (w.pitch > 0 ? "+" : "") + juce::String (w.pitch);
    if (w.part == Part::Melody)
        return adds;
    const juce::String part (w.part == Part::Chord ? "CHORD" : "BASS");
    return brief || w.pitch == 0 ? part : part + " " + adds;
}

juce::String spinText (int spin)
{
    if (spin == 0)
        return "Off";
    const auto beats = cycleBeats[(size_t) std::abs (spin) - 1];
    return (spin < 0 ? "-" : "") + (beats >= 4.0 ? juce::String (beats / 4.0) + (beats > 4.0 ? " bars" : " bar") : juce::String (beats) + " beats");
}

juce::String chordLengthText (int lasts)
{
    const juce::StringArray names { "1/2 bar", "1 bar", "2 bars", "4 bars" };
    return names[lasts];
}

juce::String chordName (const Patch& p, int degree, int root)
{
    return juce::MidiMessage::getMidiNoteName (foldToMidi (root + chordTone (p.scale, degree, 0)), true, false, 3);
}

//== Saving

namespace
{
const juce::StringArray waveIds { "sine", "triangle", "random" }, directionIds { "both", "forward", "backward" }, partIds { "melody", "chord", "bass" }, oftenIds { "never", "sometimes", "always" };

void saveLfo (juce::XmlElement& parent, const char* tag, const AxisLfo& lfo)
{
    auto* e = parent.createNewChildElement (tag);
    e->setAttribute ("wave", waveIds[(int) lfo.wave]);
    e->setAttribute ("sync", lfo.sync);
    e->setAttribute ("freq", lfo.freq);
    e->setAttribute ("phase", lfo.phase);
    e->setAttribute ("variation", lfo.variation);
    e->setAttribute ("amp", lfo.amp);
    e->setAttribute ("fm", lfo.fm);
    e->setAttribute ("am", lfo.am);
    e->setAttribute ("seed", lfo.seed);
    e->setAttribute ("ownPaths", lfo.ownPaths);
}

float number (const juce::XmlElement& e, const char* name, float low, float high, float usual)
{
    const auto v = (float) e.getDoubleAttribute (name, usual);
    return std::isfinite (v) ? juce::jlimit (low, high, v) : usual;
}

void loadLfo (const juce::XmlElement& parent, const char* tag, AxisLfo& lfo)
{
    const auto* e = parent.getChildByName (tag);
    if (e == nullptr)
        return;
    lfo.wave = (Wave) juce::jmax (0, waveIds.indexOf (e->getStringAttribute ("wave")));
    lfo.sync = e->getBoolAttribute ("sync", true);
    lfo.freq = number (*e, "freq", 0.0f, 1.0f, lfo.freq);
    lfo.phase = number (*e, "phase", 0.0f, 1.0f, lfo.phase);
    lfo.variation = number (*e, "variation", 0.0f, 1.0f, lfo.variation);
    lfo.amp = number (*e, "amp", 0.0f, 1.0f, lfo.amp);
    lfo.fm = number (*e, "fm", 0.0f, 1.0f, 0.0f);
    lfo.am = number (*e, "am", 0.0f, 1.0f, 0.0f);
    lfo.seed = juce::jlimit (0, 9999, e->getIntAttribute ("seed"));
    lfo.ownPaths = e->getBoolAttribute ("ownPaths", false); // from before there were any
}
}

std::unique_ptr<juce::XmlElement> toXml (const Patch& patch)
{
    auto xml = std::make_unique<juce::XmlElement> ("Patch");
    xml->setAttribute ("format", patchFormat);
    xml->setAttribute ("number", patch.number);
    xml->setAttribute ("nodes", patch.nodeCount);
    xml->setAttribute ("scale", scales[(size_t) patch.scale].id);
    xml->setAttribute ("root", patch.root);
    saveLfo (*xml, "X", patch.x);
    saveLfo (*xml, "Y", patch.y);
    xml->setAttribute ("spin", patch.spin);
    xml->setAttribute ("bunch", patch.bunch);
    xml->setAttribute ("solo", patch.solo);
    xml->setAttribute ("loose", patch.loose);
    {
        const auto& h = patch.harmony;
        auto* e = xml->createNewChildElement ("Chords");
        juce::StringArray degrees;
        for (const auto d : h.degrees)
            degrees.add (juce::String (d));
        e->setAttribute ("count", h.count);
        e->setAttribute ("degrees", degrees.joinIntoString (" "));
        e->setAttribute ("lasts", h.lasts);
        e->setAttribute ("voices", h.voices);
        e->setAttribute ("open", h.open);
        e->setAttribute ("chordStrikes", h.chordStrikes);
        e->setAttribute ("bassStrikes", h.bassStrikes);
        e->setAttribute ("chordHold", h.chordHold);
        e->setAttribute ("bassHold", h.bassHold);
        e->setAttribute ("lift", h.lift);
        e->setAttribute ("follow", h.follow);
        e->setAttribute ("fromNodes", h.fromNodes);
    }
    for (const auto& n : patch.nodes)
    {
        auto* e = xml->createNewChildElement ("Node");
        e->setAttribute ("step", n.step);
        e->setAttribute ("muted", n.muted);
    }
    for (int i = 0; i < patch.wireCount; ++i)
    {
        const auto& w = patch.wires[(size_t) i];
        auto* e = xml->createNewChildElement ("Wire");
        e->setAttribute ("softX", w.softX);
        e->setAttribute ("softY", w.softY);
        e->setAttribute ("loudX", w.loudX);
        e->setAttribute ("loudY", w.loudY);
        e->setAttribute ("pitch", w.pitch);
        e->setAttribute ("chance", w.chance);
        e->setAttribute ("stretch", w.stretch);
        e->setAttribute ("direction", directionIds[(int) w.direction]);
        e->setAttribute ("part", partIds[(int) w.part]);
        e->setAttribute ("width", w.width);
    }
    return xml;
}

Patch patchFromXml (const juce::XmlElement& xml)
{
    auto patch = startingPatch();
    patch.wireCount = 0;
    patch.number = juce::jlimit (-1, 9999, xml.getIntAttribute ("number", -1));
    patch.nodeCount = juce::jlimit (1, maxNodes, xml.getIntAttribute ("nodes", 8));
    patch.root = juce::jlimit (24, 96, xml.getIntAttribute ("root", 60));
    for (size_t s = 0; s < scales.size(); ++s)
        if (xml.getStringAttribute ("scale") == scales[s].id)
            patch.scale = (int) s;
    loadLfo (xml, "X", patch.x);
    loadLfo (xml, "Y", patch.y);
    patch.spin = juce::jlimit (-fastestSpin, fastestSpin, xml.getIntAttribute ("spin"));
    patch.bunch = juce::jlimit (1, biggestBunch, xml.getIntAttribute ("bunch", 1));
    patch.solo = juce::jlimit (0, mostSolo, xml.getIntAttribute ("solo", patch.solo));
    patch.loose = number (xml, "loose", 0.0f, 1.0f, patch.loose);
    if (const auto* e = xml.getChildByName ("Chords"))
    {
        auto& h = patch.harmony;
        h.count = juce::jlimit (1, maxChords, e->getIntAttribute ("count", h.count));
        const auto degrees = juce::StringArray::fromTokens (e->getStringAttribute ("degrees"), " ", "");
        for (int i = 0; i < juce::jmin (maxChords, degrees.size()); ++i)
            h.degrees[(size_t) i] = juce::jlimit (0, 11, degrees[i].getIntValue());
        h.lasts = juce::jlimit (0, (int) chordBeats.size() - 1, e->getIntAttribute ("lasts", h.lasts));
        h.voices = juce::jlimit (fewestVoices, mostVoices, e->getIntAttribute ("voices", h.voices));
        h.open = e->getBoolAttribute ("open", h.open);
        h.chordStrikes = juce::jlimit (0, (int) strikesPerChord.size() - 1, e->getIntAttribute ("chordStrikes", h.chordStrikes));
        h.bassStrikes = juce::jlimit (0, (int) strikesPerChord.size() - 1, e->getIntAttribute ("bassStrikes", h.bassStrikes));
        h.chordHold = number (*e, "chordHold", shortestHold, 1.0f, h.chordHold);
        h.bassHold = number (*e, "bassHold", shortestHold, 1.0f, h.bassHold);
        h.lift = juce::jlimit (0, highestLift, e->getIntAttribute ("lift", h.lift));
        h.follow = number (*e, "follow", 0.0f, 1.0f, h.follow);
        h.fromNodes = e->getBoolAttribute ("fromNodes", false); // before this, they all came from the progression
    }
    size_t n = 0;
    for (const auto* e : xml.getChildWithTagNameIterator ("Node"))
        if (n < maxNodes)
            patch.nodes[n++] = { juce::jlimit (-24, 24, e->getIntAttribute ("step")), e->getBoolAttribute ("muted") };
    for (const auto* e : xml.getChildWithTagNameIterator ("Wire"))
    {
        if (patch.wireCount >= maxWires)
            break;
        Wire w;
        w.softX = number (*e, "softX", -1.0f, 1.0f, 0.0f);
        w.softY = number (*e, "softY", -1.0f, 1.0f, -0.5f);
        w.loudX = number (*e, "loudX", -1.0f, 1.0f, 0.0f);
        w.loudY = number (*e, "loudY", -1.0f, 1.0f, 0.5f);
        w.pitch = juce::jlimit (-24, 24, e->getIntAttribute ("pitch"));
        w.chance = number (*e, "chance", 0.0f, 1.0f, 1.0f);
        w.stretch = number (*e, "stretch", -2.0f, 2.0f, 0.0f);
        w.direction = (Direction) juce::jmax (0, directionIds.indexOf (e->getStringAttribute ("direction")));
        w.part = (Part) juce::jmax (0, partIds.indexOf (e->getStringAttribute ("part")));
        w.width = number (*e, "width", 0.0f, widestRail, 0.0f); // before rails, there was none
        if (w.isRail())
            placeRail (w, w.isUpright(), w.middle());
        if (w.length() >= shortestWire * 0.99f)
            patch.wires[(size_t) patch.wireCount++] = w;
    }
    return patch;
}

std::unique_ptr<juce::XmlElement> toXml (const Sound& sound)
{
    auto xml = toXml (sound.patch);
    if (sound.hasNotes)
    {
        auto* e = xml->createNewChildElement ("Notes");
        for (size_t i = 0; i < noteIds.size(); ++i)
            if (sound.hasPlay || i <= (size_t) NoteControl::VelocityMax)
                e->setAttribute (noteIds[i], sound.notes.value[i]);
        if (sound.hasPlay)
        {
            e->setAttribute (id::free, sound.free);
            e->setAttribute (id::run, sound.run);
        }
    }
    return xml;
}

Sound soundFromXml (const juce::XmlElement& xml)
{
    Sound sound { patchFromXml (xml), {}, false, false, false, false };
    if (const auto* e = xml.getChildByName ("Notes"))
    {
        sound.hasNotes = true;
        for (size_t i = 0; i < noteIds.size(); ++i)
            sound.notes.value[i] = number (*e, noteIds[i], -24.0f, 127.0f, sound.notes.value[i]); // the parameter does the rest
        sound.hasPlay = e->hasAttribute (id::speed);
        sound.free = e->getBoolAttribute (id::free);
        sound.run = e->getBoolAttribute (id::run);
    }
    return sound;
}

std::unique_ptr<juce::XmlElement> toXml (const RollSettings& s)
{
    auto xml = std::make_unique<juce::XmlElement> ("Random");
    xml->setAttribute ("version", 2);
    const auto range = [&] (const char* name, const RollSettings::Range& r) { xml->setAttribute (name, juce::String (r.low) + " " + juce::String (r.high)); };
    const auto bits = [&] (const char* name, const auto& all)
    {
        juce::String text;
        for (const auto on : all)
            text << (on ? "1" : "0");
        xml->setAttribute (name, text);
    };
    range ("nodes", s.nodes);
    range ("wires", s.wires);
    range ("octaves", s.octaves);
    range ("voices", s.voices);
    bits ("waves", s.waves);
    bits ("lasts", s.lasts);
    bits ("changes", s.changes);
    xml->setAttribute ("source", s.source);
    xml->setAttribute ("bunches", oftenIds[(int) s.bunches]);
    xml->setAttribute ("bend", s.bend);
    xml->setAttribute ("railWidth", s.railWidth);
    xml->setAttribute ("spin", oftenIds[(int) s.spin]);
    xml->setAttribute ("chords", oftenIds[(int) s.chords]);
    xml->setAttribute ("bass", oftenIds[(int) s.bass]);
    return xml;
}

RollSettings rollSettingsFromXml (const juce::XmlElement* xml)
{
    RollSettings s;
    if (xml == nullptr)
        return s;
    const auto range = [&] (const char* name, RollSettings::Range& r)
    {
        const auto both = juce::StringArray::fromTokens (xml->getStringAttribute (name), " ", "");
        if (both.size() == 2)
            r = { both[0].getIntValue(), both[1].getIntValue() };
    };
    const auto bits = [&] (const char* name, auto& all)
    {
        const auto text = xml->getStringAttribute (name);
        for (size_t i = 0; i < all.size() && (int) i < text.length(); ++i) // a new one keeps what it comes with
            all[i] = text[(int) i] == '1';
    };
    const auto often = [&] (const char* name, Often& o)
    {
        if (const auto i = oftenIds.indexOf (xml->getStringAttribute (name)); i >= 0)
            o = (Often) i;
    };
    range ("nodes", s.nodes);
    range ("wires", s.wires);
    range ("octaves", s.octaves);
    range ("voices", s.voices);
    bits ("waves", s.waves);
    bits ("lasts", s.lasts);
    bits ("changes", s.changes);
    s.source = xml->getIntAttribute ("source", s.source);
    often ("bunches", s.bunches);
    s.bend = xml->getIntAttribute ("bend", s.bend);
    s.railWidth = xml->getIntAttribute ("railWidth", s.railWidth);
    often ("spin", s.spin);
    often ("chords", s.chords);
    often ("bass", s.bass);
    if (xml->getIntAttribute ("version", 1) < 2) // what was never changed by hand follows the new defaults
    {
        const RollSettings usual;
        if (s.bunches == Often::Always)
            s.bunches = usual.bunches;
        if (s.wires == RollSettings::Range { 2, 5 })
            s.wires = usual.wires;
    }
    return tidied (s);
}

} // namespace fd17
