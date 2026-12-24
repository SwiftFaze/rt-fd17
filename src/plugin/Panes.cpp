#include "Panes.h"

namespace fd17
{

PatchDial::PatchDial (Processor& p, const juce::String& label, double low, double high, double step, double usual,
                      std::function<double (const Patch&)> getter, std::function<void (Patch&, double)> set,
                      std::function<juce::String (const Patch&)> text)
    : Dial (label), get (std::move (getter))
{
    setRange (low, high, step);
    setDoubleClickReturnValue (true, usual);
    bipolar = low < 0.0;
    onValueChange = [this, &p, set] { p.edit ([&] (Patch& patch) { set (patch, getValue()); }); };
    valueText = [&p, text] { return text (p.shownPatch()); };
}

void PatchDial::refresh (const Patch& p)
{
    if (! isMouseButtonDown())
        setValue (get (p), juce::dontSendNotification);
}

HostDial::HostDial (Processor& p, const char* parameter, const juce::String& label)
    : Dial (label), attachment (*p.parameters().getParameter (parameter), *this)
{
    auto* param = p.parameters().getParameter (parameter);
    setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    valueText = [this, param] { return param->getText (param->convertTo0to1 ((float) getValue()), 32); };
    bipolar = param->getNormalisableRange().start < 0.0f && param->getNormalisableRange().end > 0.0f;
}

void HostDial::show (float v)
{
    if (! isMouseButtonDown())
        setValue (v, juce::dontSendNotification);
}

//==============================================================================

LfoPane::LfoPane (Processor& p, const juce::String& axis, AxisLfo Patch::*w)
    : which (w), wave ({ "Sine", "Tri", "Rand" }, axis + " wave"), sync ("Sync", "Lock the speed to the beat"),
      freq (p, "Freq", 0.0, 1.0, 0.0, 0.5, [w] (const Patch& x) { return (x.*w).freq; },
            [w] (Patch& x, double v) { (x.*w).freq = (float) v; }, [w] (const Patch& x) { return freqText (x.*w); }),
      phase (p, "Phase", 0.0, 1.0, 0.0, 0.5, [w] (const Patch& x) { return (x.*w).phase; },
             [w] (Patch& x, double v) { (x.*w).phase = (float) v; }, [w] (const Patch& x) { return phaseText ((x.*w).phase); }),
      variation (p, "Vary", 0.0, 1.0, 0.0, 0.0, [w] (const Patch& x) { return (x.*w).variation; },
                 [w] (Patch& x, double v) { (x.*w).variation = (float) v; }, [w] (const Patch& x) { return variationText ((x.*w).variation); }),
      amp (p, "Amp", 0.0, 1.0, 0.0, 0.9, [w] (const Patch& x) { return (x.*w).amp; },
           [w] (Patch& x, double v) { (x.*w).amp = (float) v; }, [w] (const Patch& x) { return percentText ((x.*w).amp); }),
      fm (p, "Surge", 0.0, 1.0, 0.0, 0.0, [w] (const Patch& x) { return (x.*w).fm; },
          [w] (Patch& x, double v) { (x.*w).fm = (float) v; }, [w] (const Patch& x) { return percentText ((x.*w).fm); }),
      am (p, "Swell", 0.0, 1.0, 0.0, 0.0, [w] (const Patch& x) { return (x.*w).am; },
          [w] (Patch& x, double v) { (x.*w).am = (float) v; }, [w] (const Patch& x) { return percentText ((x.*w).am); })
{
    freq.setTooltip ("Speed across this axis");
    phase.setTooltip ("Spread between neighbours");
    variation.setTooltip ("How much faster each node is");
    amp.setTooltip ("How far the nodes swing");
    fm.setTooltip ("Each node speeds up and slows down");
    am.setTooltip ("Each node swings wider and narrower");
    wave.setTooltip ("Shape of the swing");
    wave.onPick = [&p, w] (int i) { p.edit ([&] (Patch& x) { (x.*w).wave = (Wave) i; }); };
    sync.onClick = [&p, w] { p.edit ([&] (Patch& x) { (x.*w).sync = ! (x.*w).sync; }); };
    for (auto* c : std::initializer_list<juce::Component*> { &wave, &sync, &freq, &phase, &variation, &amp, &fm, &am })
        addAndMakeVisible (c);
}

void LfoPane::refresh (const Patch& p)
{
    wave.setSelected ((int) (p.*which).wave);
    sync.setToggleState ((p.*which).sync, juce::dontSendNotification);
    for (auto* d : { &freq, &phase, &variation, &amp, &fm, &am })
        d->refresh (p);
}

void LfoPane::resized()
{
    auto area = getLocalBounds();
    auto left = area.removeFromLeft (118).withSizeKeepingCentre (118, 50);
    wave.setBounds (left.removeFromTop (22));
    sync.setBounds (left.removeFromBottom (22));
    area.removeFromLeft (6);
    const auto each = area.getWidth() / 6;
    for (auto* d : { &freq, &phase, &variation, &amp, &fm, &am })
        d->setBounds (area.removeFromLeft (each));
}

//==============================================================================

PitchBars::PitchBars (Processor& p) : processor (p)
{
    setTitle ("Node pitches");
    setTooltip ("Drag for pitch, square to mute");
}

juce::Rectangle<int> PitchBars::column (int node) const
{
    const auto left = node * getWidth() / maxNodes, right = (node + 1) * getWidth() / maxNodes;
    return { left, nameHeight, right - left, getHeight() - muteHeight - nameHeight };
}

void PitchBars::refresh (const Patch& p, int transposedTo)
{
    if (p == shown && transposed == transposedTo)
        return;
    shown = p;
    transposed = transposedTo;
    repaint();
}

void PitchBars::setLitNode (int n)
{
    if (lit == n)
        return;
    lit = n;
    repaint();
}

void PitchBars::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    const auto highest = highestStep (shown.scale);
    const auto middle = column (0).getCentreY();
    g.setColour (p.lineStrong); // between the bunches
    for (int n = 1; n < maxNodes; ++n)
        if (shown.bunch > 1 && shown.groupOf (n) != shown.groupOf (n - 1) && ! (shown.isSolo (n) && shown.isSolo (n - 1)))
            g.fillRect (column (n).getX(), nameHeight, 1, getHeight() - nameHeight);
    g.setColour (p.line);
    for (int octave = -octavesEitherWay; octave <= octavesEitherWay; ++octave)
        g.fillRect (0, juce::roundToInt ((float) middle - (float) octave * (float) column (0).getHeight() * 0.5f / octavesEitherWay), getWidth(), 1);
    for (int n = 0; n < maxNodes; ++n)
    {
        const auto& node = shown.nodes[(size_t) n];
        const auto used = n < shown.nodeCount;
        const auto c = column (n);
        const auto step = juce::jlimit (-highest, highest, node.step);
        const auto at = (float) middle - (float) step / (float) highest * (float) c.getHeight() * 0.5f;
        const auto colour = p.node[(size_t) n].withMultipliedAlpha (! used ? 0.18f : node.muted ? 0.35f : 1.0f);
        const auto bar = c.toFloat().withSizeKeepingCentre ((float) c.getWidth() - 10.0f, 0.0f);
        g.setColour (colour.withMultipliedAlpha (0.4f));
        g.fillRect (bar.withTop (juce::jmin (at, (float) middle)).withBottom (juce::jmax (at, (float) middle)));
        g.setColour (colour);
        g.fillRect (bar.withTop (at - 2.0f).withBottom (at + 2.0f));

        const auto square = juce::Rectangle<int> (c.getX(), getHeight() - muteHeight, c.getWidth(), muteHeight).withSizeKeepingCentre (10, 10);
        if (used && ! node.muted)
            g.fillRect (square);
        else
            g.drawRect (square);

        if (n == hovered || n == lit)
        {
            g.setColour (p.text);
            g.setFont (font (Face::Mono, 11.0f));
            const auto note = foldToMidi ((transposed >= 0 ? transposed : shown.root) + stepToSemitones (shown.scale, step));
            g.drawText (noteName (note), juce::Rectangle<int> (44, nameHeight).withCentre ({ c.getCentreX(), nameHeight / 2 }).constrainedWithin (getLocalBounds()),
                        juce::Justification::centred, false);
            g.drawRect (square.expanded (3));
        }
    }
}

void PitchBars::setFrom (const juce::MouseEvent& e)
{
    const auto n = nodeAt (e.x);
    const auto c = column (n);
    const auto highest = highestStep (shown.scale);
    const auto step = juce::jlimit (-highest, highest, juce::roundToInt ((float) (c.getCentreY() - e.y) / ((float) c.getHeight() * 0.5f) * (float) highest));
    hovered = n;
    processor.edit ([&] (Patch& p) { p.nodes[(size_t) n].step = step; });
}

void PitchBars::mouseDown (const juce::MouseEvent& e)
{
    drawing = e.y < getHeight() - muteHeight;
    if (drawing)
        setFrom (e);
    else
        processor.edit ([n = nodeAt (e.x)] (Patch& p) { p.nodes[(size_t) n].muted = ! p.nodes[(size_t) n].muted; });
}

void PitchBars::mouseDrag (const juce::MouseEvent& e)
{
    if (drawing)
        setFrom (e);
}

void PitchBars::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.y < getHeight() - muteHeight)
        processor.edit ([n = nodeAt (e.x)] (Patch& p) { p.nodes[(size_t) n].step = 0; });
}

void PitchBars::mouseMove (const juce::MouseEvent& e)
{
    hovered = nodeAt (e.x);
    repaint();
}

void PitchBars::mouseExit (const juce::MouseEvent&)
{
    hovered = -1;
    repaint();
}

//==============================================================================

DirectionPicker::DirectionPicker()
{
    setTitle ("Direction");
    setTooltip ("Which way plays it");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void DirectionPicker::show (const Wire* w)
{
    if (any == (w != nullptr) && (w == nullptr || wire == *w))
        return;
    any = w != nullptr;
    if (any)
        wire = *w;
    repaint();
}

void DirectionPicker::mouseDown (const juce::MouseEvent& e)
{
    if (any && onPick)
        onPick ((Direction) juce::jlimit (0, 2, e.x * 3 / juce::jmax (1, getWidth())));
}

void DirectionPicker::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    const auto length = juce::jmax (0.001f, wire.length());
    // Travel to the left of soft-to-loud is Forward. Screen y is upside down.
    const juce::Point<float> forward { -(wire.loudY - wire.softY) / length, -(wire.loudX - wire.softX) / length }, along { forward.y, -forward.x };
    for (int i = 0; i < 3; ++i)
    {
        const auto left = i * getWidth() / 3, right = (i + 1) * getWidth() / 3;
        const auto cell = juce::Rectangle<int> (left, 0, right - left, getHeight());
        const auto on = any && (int) wire.direction == i;
        if (on)
        {
            g.setColour (p.text);
            g.fillRect (cell);
        }
        g.setColour ((on ? p.ground : p.text).withMultipliedAlpha (any ? 1.0f : 0.4f));
        // The rail, with an arrowhead on each side it listens to.
        const auto centre = cell.toFloat().getCentre();
        g.drawLine ({ centre - along * 8.0f, centre + along * 8.0f }, 2.0f);
        for (const auto way : { forward, -forward })
            if (i == 0 || (i == 1) == (way == forward))
            {
                const auto tip = centre - way * 4.0f, back = centre - way * 11.0f;
                juce::Path head;
                head.addTriangle (tip, back + along * 5.0f, back - along * 5.0f);
                g.fillPath (head);
            }
        g.setColour (p.lineStrong);
        if (i > 0)
            g.fillRect (left, 0, 1, getHeight());
    }
    g.setColour (p.lineStrong);
    g.drawRect (getLocalBounds());
}

//==============================================================================

ChordSteps::ChordSteps (Processor& p) : processor (p)
{
    setTitle ("Chords");
    setTooltip ("Drag to change a chord");
}

void ChordSteps::refresh (const Patch& p, int root, bool playing)
{
    const auto& now = processor.display();
    const auto litNow = playing ? now.chord.load() : -1, degreeNow = playing ? now.degree.load() : -1, nodeNow = now.chordNode.load();
    if (p.harmony == shown.harmony && p.scale == shown.scale && root == rootShown && litNow == lit && degreeNow == degree && nodeNow == node)
        return;
    setTooltip (p.harmony.fromNodes ? "The chord a node has chosen" : "Drag to change a chord");
    shown = p;
    rootShown = root;
    lit = litNow;
    degree = degreeNow;
    node = nodeNow;
    repaint();
}

void ChordSteps::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    const auto& h = shown.harmony;
    if (h.fromNodes)
    {
        const auto area = getLocalBounds();
        g.setColour (p.line);
        g.drawRect (area);
        if (degree < 0)
        {
            g.setColour (p.dim);
            g.setFont (labelFont());
            g.drawText ("A CHORD OR BASS RAIL", area.withTrimmedBottom (18), juce::Justification::centred, false);
            g.drawText ("STARTS THESE", area.withTrimmedTop (18), juce::Justification::centred, false);
            return;
        }
        g.setColour (p.node[(size_t) node]);
        g.fillRect (area.withWidth (area.getHeight()).withSizeKeepingCentre (18, 18));
        g.setColour (p.text);
        g.setFont (font (Face::Display, 30.0f));
        g.drawText (chordName (shown, degree, rootShown), area.withTrimmedLeft (area.getHeight()), juce::Justification::centredLeft, false);
        return;
    }
    const auto highest = scales[(size_t) shown.scale].count - 1;
    for (int i = 0; i < maxChords; ++i)
    {
        const auto left = i * getWidth() / maxChords, right = (i + 1) * getWidth() / maxChords - 4;
        const auto cell = juce::Rectangle<int> (left, 0, right - left, getHeight() - nameHeight);
        const auto used = i < h.count, playing = used && i == lit;
        g.setColour (p.line);
        g.fillRect (cell);
        if (! used)
            continue;
        const auto level = juce::roundToInt (4.0f + (float) degreeOf (shown.scale, h, i) / (float) highest * (float) (cell.getHeight() - 4));
        g.setColour (playing ? p.red : p.dim);
        g.fillRect (cell.withTop (cell.getBottom() - level));
        g.setColour (playing ? p.text : p.dim);
        g.setFont (labelFont());
        g.drawText (chordName (shown, degreeOf (shown.scale, h, i), rootShown), left, getHeight() - nameHeight, right - left, nameHeight, juce::Justification::centred, false);
    }
}

void ChordSteps::setFrom (const juce::MouseEvent& e)
{
    const auto i = juce::jlimit (0, maxChords - 1, e.x * maxChords / juce::jmax (1, getWidth()));
    const auto height = getHeight() - nameHeight;
    processor.edit ([&] (Patch& p)
    {
        const auto highest = scales[(size_t) p.scale].count - 1;
        if (i < p.harmony.count && ! p.harmony.fromNodes)
            p.harmony.degrees[(size_t) i] = juce::jlimit (0, highest, juce::roundToInt ((float) (height - e.y) / (float) height * (float) highest));
    });
}

//==============================================================================

namespace
{
juce::String strikesText (int i) { return juce::String (strikesPerChord[(size_t) i]) + " x"; }
}

ChordPane::ChordPane (Processor& p)
    : steps (p),
      count (p, "Chords", 1, maxChords, 1, 4, [] (const Patch& x) { return x.harmony.count; },
             [] (Patch& x, double v) { x.harmony.count = juce::roundToInt (v); }, [] (const Patch& x) { return juce::String (x.harmony.count); }),
      lasts (p, "Lasts", 0, (double) chordBeats.size() - 1, 1, 1, [] (const Patch& x) { return x.harmony.lasts; },
             [] (Patch& x, double v) { x.harmony.lasts = juce::roundToInt (v); }, [] (const Patch& x) { return chordLengthText (x.harmony.lasts); }),
      voices (p, "Notes", fewestVoices, mostVoices, 1, 3, [] (const Patch& x) { return x.harmony.voices; },
              [] (Patch& x, double v) { x.harmony.voices = juce::roundToInt (v); }, [] (const Patch& x) { return juce::String (x.harmony.voices); }),
      chordStrikes (p, "Strikes", 0, (double) strikesPerChord.size() - 1, 1, 0, [] (const Patch& x) { return x.harmony.chordStrikes; },
                    [] (Patch& x, double v) { x.harmony.chordStrikes = juce::roundToInt (v); }, [] (const Patch& x) { return strikesText (x.harmony.chordStrikes); }),
      chordHold (p, "Hold", shortestHold, 1.0, 0.0, 0.95, [] (const Patch& x) { return x.harmony.chordHold; },
                 [] (Patch& x, double v) { x.harmony.chordHold = (float) v; }, [] (const Patch& x) { return percentText (x.harmony.chordHold); }),
      bassStrikes (p, "Strikes", 0, (double) strikesPerChord.size() - 1, 1, 0, [] (const Patch& x) { return x.harmony.bassStrikes; },
                   [] (Patch& x, double v) { x.harmony.bassStrikes = juce::roundToInt (v); }, [] (const Patch& x) { return strikesText (x.harmony.bassStrikes); }),
      bassHold (p, "Hold", shortestHold, 1.0, 0.0, 0.95, [] (const Patch& x) { return x.harmony.bassHold; },
                [] (Patch& x, double v) { x.harmony.bassHold = (float) v; }, [] (const Patch& x) { return percentText (x.harmony.bassHold); }),
      lift (p, "Lift", 0, highestLift, 1, 0, [] (const Patch& x) { return x.harmony.lift; },
            [] (Patch& x, double v) { x.harmony.lift = juce::roundToInt (v); }, [] (const Patch& x) { return x.harmony.lift == 0 ? juce::String ("0") : "+" + juce::String (x.harmony.lift) + " oct"; }),
      follow (p, "Follow", 0.0, 1.0, 0.0, 0.0, [] (const Patch& x) { return x.harmony.follow; },
              [] (Patch& x, double v) { x.harmony.follow = (float) v; }, [] (const Patch& x) { return percentText (x.harmony.follow); }),
      source ({ "Nodes", "Steps" }, "Chords come from"), spread ({ "Close", "Open" }, "Spread")
{
    setInterceptsMouseClicks (false, true); // the section's dice and lock sit in its corner
    count.setTooltip ("Chords before it comes round");
    lasts.setTooltip ("How long each chord lasts");
    voices.setTooltip ("Notes in a chord");
    chordStrikes.setTooltip ("Most times each chord is played");
    chordHold.setTooltip ("How long it's held");
    bassStrikes.setTooltip ("Most times each bass is played");
    bassHold.setTooltip ("How long it's held");
    lift.setTooltip ("Moves the melody up in octaves");
    follow.setTooltip ("Melody notes that join the chord");
    spread.setTooltip ("Close together or spread out");
    spread.onPick = [&p] (int i) { p.edit ([&] (Patch& x) { x.harmony.open = i == 1; }); };
    source.setTooltip ("Nodes choose the chords, or steps do");
    source.onPick = [&p] (int i) { p.edit ([&] (Patch& x) { x.harmony.fromNodes = i == 0; }); };
    for (auto* c : std::initializer_list<juce::Component*> { &source, &steps, &count, &lasts, &voices, &spread, &chordStrikes, &chordHold, &bassStrikes, &bassHold, &lift, &follow })
        addAndMakeVisible (c);
}

void ChordPane::refresh (const Patch& p, int root, bool playing)
{
    steps.refresh (p, root, playing);
    for (auto* d : { &count, &lasts, &voices, &chordStrikes, &chordHold, &bassStrikes, &bassHold, &lift, &follow })
        d->refresh (p);
    spread.setSelected (p.harmony.open ? 1 : 0);
    source.setSelected (p.harmony.fromNodes ? 0 : 1);
    count.setAlpha (p.harmony.fromNodes ? 0.4f : 1.0f);
    const auto chord = p.has (Part::Chord), bass = p.has (Part::Bass);
    for (auto* c : std::initializer_list<juce::Component*> { &voices, &spread, &chordStrikes, &chordHold })
        c->setAlpha (chord ? 1.0f : 0.4f);
    for (auto* c : { &bassStrikes, &bassHold })
        c->setAlpha (bass ? 1.0f : 0.4f);
    if (chord != hasChord || bass != hasBass)
    {
        hasChord = chord;
        hasBass = bass;
        repaint();
    }
}

void ChordPane::paint (juce::Graphics& g)
{
    g.setColour (paletteOf (*this).dim);
    g.setFont (labelFont());
    const auto heading = [&] (const juce::Component& over, const juce::String& text, int wide)
    {
        g.drawText (text, over.getX() + 6, 0, wide, 20, juce::Justification::centredLeft, false);
    };
    heading (voices, hasChord ? "CHORD" : "CHORD: NO RAIL PLAYS IT", 240);
    heading (bassStrikes, hasBass ? "BASS" : "BASS: NO RAIL", 120);
    heading (lift, "MELODY", 80);
}

void ChordPane::resized()
{
    auto area = getLocalBounds();
    source.setBounds (area.removeFromLeft (110).withTrimmedLeft (6).withSizeKeepingCentre (104, 22));
    area.removeFromLeft (10);
    steps.setBounds (area.removeFromLeft (204));
    area.removeFromLeft (10);
    area = area.withTrimmedTop (16).withHeight (66);
    constexpr int dial = 65;
    count.setBounds (area.removeFromLeft (dial));
    lasts.setBounds (area.removeFromLeft (dial));
    area.removeFromLeft (14);
    voices.setBounds (area.removeFromLeft (dial));
    spread.setBounds (area.removeFromLeft (112).withSizeKeepingCentre (104, 22));
    chordStrikes.setBounds (area.removeFromLeft (dial));
    chordHold.setBounds (area.removeFromLeft (dial));
    area.removeFromLeft (14);
    bassStrikes.setBounds (area.removeFromLeft (dial));
    bassHold.setBounds (area.removeFromLeft (dial));
    area.removeFromLeft (14);
    lift.setBounds (area.removeFromLeft (dial));
    follow.setBounds (area.removeFromLeft (dial));
}

//==============================================================================

ChordLine::ChordLine() : Button ("Chords")
{
    setTooltip ("Open the chords");
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void ChordLine::refresh (const Patch& p, int root)
{
    const auto& h = p.harmony;
    juce::StringArray says;
    if (h.fromNodes)
        says.add ("FROM THE NODES");
    else
    {
        juce::StringArray names;
        for (int i = 0; i < h.count; ++i)
            names.add (chordName (p, degreeOf (p.scale, h, i), root));
        says.add ("STEPS " + names.joinIntoString (" "));
    }
    const auto strikes = [&h] (Part part)
    {
        const auto beats = strikeBeats (h, part);
        return beats < 4.0 ? "EVERY " + juce::String (beats) + (beats == 1.0 ? " BEAT" : " BEATS") : beats == 4.0 ? juce::String ("EVERY BAR") : "EVERY " + juce::String (beats / 4.0) + " BARS";
    };
    says.add (p.has (Part::Chord) ? "CHORD OF " + juce::String (h.voices) + " " + strikes (Part::Chord) : juce::String ("NO CHORD RAIL"));
    says.add (p.has (Part::Bass) ? "BASS " + strikes (Part::Bass) : juce::String ("NO BASS RAIL"));
    if (h.lift > 0)
        says.add ("MELODY UP " + juce::String (h.lift) + " OCT");
    if (h.follow > 0.0f)
        says.add ("FOLLOWS " + percentText (h.follow));
    if (const auto now = says.joinIntoString ("     "); now != text)
    {
        text = now;
        repaint();
    }
}

void ChordLine::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto& p = paletteOf (*this);
    g.setFont (labelFont());
    g.setColour (over ? p.text : p.dim);
    g.drawText ("CHORDS", 10, 0, 70, getHeight(), juce::Justification::centredLeft, false);
    g.setColour (p.text);
    g.drawText (text, 96, 0, getWidth() - 96, getHeight(), juce::Justification::centredLeft, true);
}

//==============================================================================

RailCells::RailCells (Processor& p, Field& f) : processor (p), field (f)
{
    setTitle ("Rails");
    setTooltip ("Click to pick a rail, + adds one");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void RailCells::refresh (const Patch& p)
{
    shown = p;
    repaint(); // they flash with the field
}

void RailCells::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.setFont (font (Face::Mono, 11.0f));
    for (int i = 0; i < maxWires; ++i)
    {
        const auto c = cell (i);
        const auto used = i < shown.wireCount, picked = used && i == field.picked();
        const auto flash = used ? field.flashOf (i) : 0.0f;
        if (used)
        {
            g.setColour (p.sunk.interpolatedWith (p.node[(size_t) field.flashedBy (i)], flash * 0.9f));
            g.fillRect (c);
        }
        g.setColour (picked ? p.cyan : used ? p.lineStrong : p.line);
        g.drawRect (c, picked ? 2 : 1);
        g.setColour (! used ? p.dim : flash > 0.5f ? p.sunk : picked ? p.cyan : p.text);
        g.drawFittedText (used ? railName (shown.wires[(size_t) i], true) : juce::String ("+"), c.reduced (2, 0), juce::Justification::centred, 1, 0.7f);
    }
}

void RailCells::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < maxWires; ++i)
        if (cell (i).contains (e.getPosition()))
        {
            auto pick = i;
            if (i >= shown.wireCount)
                processor.edit ([&] (Patch& p) { pick = addWire (p, widestGap (p)); });
            field.pick (pick);
        }
}

//==============================================================================

PatchDial WirePane::makeDial (const juce::String& label, double low, double high, double step, double usual,
                              std::function<double (const Wire&)> get, std::function<void (Wire&, double)> set, std::function<juce::String (const Wire&)> text)
{
    const auto which = [this] (const Patch& p) { return field.picked() >= 0 && field.picked() < p.wireCount ? field.picked() : -1; };
    return PatchDial (processor, label, low, high, step, usual,
                      [which, get, usual] (const Patch& p) { const auto w = which (p); return w < 0 ? usual : get (p.wires[(size_t) w]); },
                      [which, set] (Patch& p, double v) { if (const auto w = which (p); w >= 0) set (p.wires[(size_t) w], v); },
                      [which, text] (const Patch& p) { const auto w = which (p); return w < 0 ? juce::String() : text (p.wires[(size_t) w]); });
}

WirePane::WirePane (Processor& p, Field& f)
    : processor (p), field (f), cells (p, f),
      pitch (makeDial ("Pitch", -24, 24, 1, 0, [] (const Wire& w) { return (double) w.pitch; },
                       [] (Wire& w, double v) { w.pitch = juce::roundToInt (v); }, [] (const Wire& w) { return semitoneText (w.pitch); })),
      width (makeDial ("Width", 0, widestRail, 0, 0.12, [] (const Wire& w) { return (double) w.half() * 2.0; },
                       [] (Wire& w, double v) { setWidth (w, (float) v); }, [] (const Wire& w) { return w.isRail() ? widthText (w.width) : juce::String ("Wire"); })),
      chance (makeDial ("Chance", 0, 1, 0, 1, [] (const Wire& w) { return (double) w.chance; },
                        [] (Wire& w, double v) { w.chance = (float) v; }, [] (const Wire& w) { return percentText (w.chance); })),
      stretch (makeDial ("Length", -2, 2, 0, 0, [] (const Wire& w) { return (double) w.stretch; },
                         [] (Wire& w, double v) { w.stretch = (float) v; }, [] (const Wire& w) { return stretchText (w.stretch); })),
      part ({ "Melody", "Chord", "Bass" }, "Part"), turn (Icon::Turn, "Turn it upright or level"), remove (Icon::Cross, "Remove this rail (Delete)")
{
    setInterceptsMouseClicks (false, true); // the section's dice and lock sit in its corner
    pitch.setTooltip ("Added to the node's pitch");
    width.setTooltip ("A note holds while its node's inside");
    chance.setTooltip ("How often a hit plays");
    stretch.setTooltip ("How long it rings, against NOTES");
    remove.onClick = [this] { field.removePicked(); };
    turn.onClick = [this]
    {
        processor.edit ([&] (Patch& x)
        {
            if (field.picked() >= 0 && field.picked() < x.wireCount)
                turnWire (x.wires[(size_t) field.picked()]);
        });
    };
    part.setTooltip ("What this rail plays");
    part.onPick = [this] (int i)
    {
        processor.edit ([&] (Patch& x)
        {
            if (field.picked() >= 0 && field.picked() < x.wireCount)
                x.wires[(size_t) field.picked()].part = (Part) i;
        });
    };
    direction.onPick = [this] (Direction d)
    {
        processor.edit ([&] (Patch& x)
        {
            if (field.picked() >= 0 && field.picked() < x.wireCount)
                x.wires[(size_t) field.picked()].direction = d;
        });
    };
    for (auto* c : std::initializer_list<juce::Component*> { &cells, &pitch, &width, &chance, &stretch, &direction, &part, &turn, &remove })
        addAndMakeVisible (c);
}

void WirePane::refresh (const Patch& p)
{
    const auto w = field.picked();
    const auto any = w >= 0 && w < p.wireCount;
    const auto text = any ? "RAIL " + juce::String (w + 1) + "/" + juce::String (p.wireCount)
                          : p.wireCount == 0 ? juce::String ("NO RAILS") : juce::String (p.wireCount) + (p.wireCount == 1 ? " RAIL" : " RAILS");
    if (text != title)
    {
        title = text;
        repaint();
    }
    for (auto* d : { &pitch, &width, &chance, &stretch })
    {
        const auto works = any && (d != &width || p.wires[(size_t) w].isRail()); // a wire from an older project has none
        d->setEnabled (works);
        d->setAlpha (works ? 1.0f : 0.4f);
        d->refresh (p);
    }
    cells.refresh (p);
    turn.setEnabled (any);
    turn.setTooltip (any && ! p.wires[(size_t) w].isRail() ? "Make this wire a rail" : "Turn it upright or level");
    remove.setEnabled (any);
    part.setEnabled (any);
    part.setAlpha (any ? 1.0f : 0.4f);
    part.setSelected (any ? (int) p.wires[(size_t) w].part : -1);
    direction.show (any ? &p.wires[(size_t) w] : nullptr);
}

void WirePane::paint (juce::Graphics& g)
{
    g.setColour (paletteOf (*this).dim);
    g.setFont (labelFont());
    g.drawText (title, 6, 0, 68, 20, juce::Justification::centredLeft, false);
}

void WirePane::resized()
{
    turn.setBounds (80, 0, 20, 20);
    remove.setBounds (102, 0, 20, 20);
    part.setBounds (128, 0, 188, 20);
    cells.setBounds (4, 34, getWidth() - 4, 34);
    auto dials = getLocalBounds().withTrimmedTop (92).withHeight (70);
    direction.setBounds (dials.removeFromRight (102).withHeight (54).withSizeKeepingCentre (102, 28));
    dials.removeFromRight (8);
    const auto each = dials.getWidth() / 4;
    for (auto* d : { &pitch, &width, &chance, &stretch })
        d->setBounds (dials.removeFromLeft (each));
}

} // namespace fd17
