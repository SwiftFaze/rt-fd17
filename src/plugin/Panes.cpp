#include "Panes.h"

namespace fd17
{

namespace
{
InPatch axisValue (AxisLfo Patch::*w, float AxisLfo::*value, double usual, juce::String (*text) (float))
{
    return { 0.0, 1.0, 0.0, usual, [w, value] (const Patch& x) { return (double) ((x.*w).*value); },
             [w, value] (Patch& x, double v) { (x.*w).*value = (float) v; }, [w, value, text] (const Patch& x) { return text ((x.*w).*value); } };
}

template <typename Number>
InPatch chordValue (Number Harmony::*value, double low, double high, double step, double usual, std::function<juce::String (Number)> text)
{
    return { low, high, step, usual, [value] (const Patch& x) { return (double) (x.harmony.*value); },
             [value] (Patch& x, double v) { x.harmony.*value = (Number) (std::is_integral_v<Number> ? std::round (v) : v); }, [value, text] (const Patch& x) { return text (x.harmony.*value); } };
}

juce::String timesText (int i) { return juce::String::charToString (0xd7) + juce::String (strikesPerChord[(size_t) i]); }
}

LfoRow::LfoRow (Processor& p, const juce::String& axis, AxisLfo Patch::*w)
    : name (axis), which (w), wave ({ "Sine", "Tri", "Rand" }, axis + " wave"), sync ("Sync", "Lock the speed to the beat"),
      freq (p, InPatch { 0.0, 1.0, 0.0, 0.5, [w] (const Patch& x) { return (double) (x.*w).freq; }, [w] (Patch& x, double v) { (x.*w).freq = (float) v; }, [w] (const Patch& x) { return freqText (x.*w); } }, "Freq"),
      phase (p, axisValue (w, &AxisLfo::phase, 0.5, phaseText), "Phase"), variation (p, axisValue (w, &AxisLfo::variation, 0.0, variationText), "Vary"),
      amp (p, axisValue (w, &AxisLfo::amp, 0.9, percentText), "Amp"), fm (p, axisValue (w, &AxisLfo::fm, 0.0, percentText), "Surge"), am (p, axisValue (w, &AxisLfo::am, 0.0, percentText), "Swell")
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

void LfoRow::refresh (const Patch& p)
{
    wave.setSelected ((int) (p.*which).wave);
    sync.setToggleState ((p.*which).sync, juce::dontSendNotification);
    for (auto* c : { &freq, &phase, &variation, &amp, &fm, &am })
        c->refresh (p);
}

void LfoRow::paint (juce::Graphics& g)
{
    g.setColour (paletteOf (*this).dim);
    g.setFont (labelFont());
    g.drawText (name, 0, 0, 16, getHeight(), juce::Justification::centred, false);
}

void LfoRow::resized()
{
    wave.setBounds (22, 0, 144, height);
    sync.setBounds (172, 0, 56, height);
    auto x = cellsLeft;
    for (auto* c : { &freq, &phase, &variation, &amp, &fm, &am })
    {
        c->setBounds (x, 0, cellWide, height);
        x += cellStep;
    }
}

//==============================================================================

PitchList::PitchList (Processor& p, Field& f)
    : scale ("Scale", "Scale"), root ("C3", "Root note"), processor (p), field (f), scaleLock (Icon::Locked, "Unlock scale"), rootLock (Icon::Locked, "Unlock root"),
      section (p, Section::Pitch, "pitches"), transpose (p, id::transpose, "Transp", true)
{
    setTitle ("Node pitches");
    setTooltip ("Number mutes, note locks on, drag pitch");
    transpose.setTooltip ("Moves every note");
    scaleLock.onClick = [&p] { p.setLocked (Section::Scale, ! p.locks()[Section::Scale]); };
    rootLock.onClick = [&p] { p.setLocked (Section::Root, ! p.locks()[Section::Root]); };
    for (auto* c : std::initializer_list<juce::Component*> { &scale, &root, &scaleLock, &rootLock, &section.dice, &section.lock, &transpose })
        addAndMakeVisible (c);
}

void PitchList::resized()
{
    const auto right = getWidth() - 8;
    scale.setBounds (left, 10, 112, 22);
    scaleLock.setBounds (left + 115, 11, 20, 20);
    section.dice.setBounds (right - 42, 11, 20, 20);
    section.lock.setBounds (right - 20, 11, 20, 20);
    root.setBounds (left, 38, 36, 22);
    rootLock.setBounds (left + 39, 39, 20, 20);
    transpose.setBounds (barLeft, 38, right - barLeft, 22);
}

void PitchList::refresh (const Patch& p, int transposedTo)
{
    section.refresh();
    showLock (scaleLock, processor, Section::Scale, "scale");
    showLock (rootLock, processor, Section::Root, "root");
    scale.setButtonText (scales[(size_t) p.scale].name);
    root.setButtonText (noteName (p.root));
    int sounds = 0;
    for (int n = 0; n < p.nodeCount; ++n)
        sounds |= field.isSounding (n) ? 1 << n : 0;
    if (p == shown && transposed == transposedTo && target == field.target() && sounding == sounds)
        return;
    shown = p;
    transposed = transposedTo;
    target = field.target();
    sounding = sounds;
    repaint();
}

void PitchList::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    drawShelf (g, p, getLocalBounds(), "PITCH");
    const auto area = bar();
    const auto middle = area.getCentreX();
    for (int octave = -octavesEitherWay; octave <= octavesEitherWay; ++octave)
    {
        g.setColour (octave == 0 ? p.lineStrong : p.line);
        g.fillRect (std::round (middle + (float) octave * area.getWidth() * 0.5f / (float) octavesEitherWay), area.getY(), 1.0f, area.getHeight());
    }
    const auto highest = highestStep (shown.scale);
    for (int n = 0; n < maxNodes; ++n)
    {
        const auto& node = shown.nodes[(size_t) n];
        const auto top = (float) rowsTop + (float) n * rowHigh, y = top + rowHigh * 0.5f;
        const auto isSounding = (sounding >> n & 1) != 0;
        if (n > 0 && shown.bunch > 1 && shown.groupOf (n) != shown.groupOf (n - 1) && ! (shown.isSolo (n) && shown.isSolo (n - 1)))
        {
            g.setColour (p.lineStrong);
            g.fillRect ((float) left, top, (float) (getWidth() - left - 8), 1.0f);
        }
        const auto alpha = n >= shown.nodeCount ? 0.2f : node.muted ? 0.4f : 1.0f;
        const auto colour = p.node[(size_t) n].withMultipliedAlpha (alpha), ink = p.text.withMultipliedAlpha (alpha);
        const juce::Rectangle<float> number ((float) left, y - 9.0f, 24.0f, 18.0f);
        g.setColour (colour);
        node.muted ? g.drawRect (number, 1.0f) : g.fillRect (number);
        drawSmall (g, juce::String (n + 1), number, node.muted ? ink : p.on, juce::Justification::centred, 10.0f);
        const auto step = juce::jlimit (-highest, highest, node.step);
        drawSmall (g, noteName (foldToMidi ((transposed >= 0 ? transposed : shown.root) + stepToSemitones (shown.scale, step))),
                   { (float) left + 30.0f, y - 8.0f, 36.0f, 16.0f }, ink, juce::Justification::centredLeft);
        const auto at = middle + (float) step / (float) highest * area.getWidth() * 0.5f, tall = isSounding ? 8.0f : 5.0f;
        g.setColour (colour);
        for (auto x = juce::jmin (at, middle); x < juce::jmax (at, middle); x += 4.0f)
            g.fillRect (x, y - tall, 1.0f, 2.0f * tall);
        g.setColour (isSounding ? ink : colour);
        g.fillRect (at - 1.5f, y - 10.0f, 3.0f, 20.0f);
        if (n == target)
            drawCorners (g, juce::Rectangle<float> ((float) left - 3.0f, top + 3.0f, (float) (getWidth() - left - 2), rowHigh - 5.0f).toNearestInt(), p.red, 6.0f);
    }
}

void PitchList::setFrom (const juce::MouseEvent& e)
{
    const auto area = bar();
    const auto highest = highestStep (shown.scale);
    const auto step = juce::jlimit (-highest, highest, juce::roundToInt ((e.position.x - area.getCentreX()) / (area.getWidth() * 0.5f) * (float) highest));
    processor.edit ([&] (Patch& p) { p.nodes[(size_t) drawing].step = step; });
}

void PitchList::mouseDown (const juce::MouseEvent& e)
{
    drawing = -1;
    if (e.y < rowsTop || e.x < left)
        return;
    const auto n = nodeAt (e.y);
    if (e.x < left + 26)
        processor.edit ([n] (Patch& p) { p.nodes[(size_t) n].muted = ! p.nodes[(size_t) n].muted; });
    else if (e.x >= barLeft - 4)
    {
        drawing = n;
        setFrom (e);
    }
    else if (n < shown.nodeCount)
        field.lockOn (n);
}

void PitchList::mouseDrag (const juce::MouseEvent& e)
{
    if (drawing >= 0)
        setFrom (e);
}

void PitchList::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.y >= rowsTop && e.x >= barLeft - 4)
        processor.edit ([n = nodeAt (e.y)] (Patch& p) { p.nodes[(size_t) n].step = 0; });
}

void PitchList::mouseMove (const juce::MouseEvent& e)
{
    const auto onRows = e.y >= rowsTop && e.x >= left;
    field.setLitNode (onRows ? nodeAt (e.y) : -1);
    setMouseCursor (! onRows ? juce::MouseCursor::NormalCursor : e.x >= barLeft - 4 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::PointingHandCursor);
}

void PitchList::mouseExit (const juce::MouseEvent&) { field.setLitNode (-1); }

//==============================================================================

DirectionPicker::DirectionPicker()
{
    setTitle ("Direction");
    setTooltip ("Which way plays it");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void DirectionPicker::show (const Wire& w)
{
    if (wire == w)
        return;
    wire = w;
    repaint();
}

void DirectionPicker::mouseDown (const juce::MouseEvent& e)
{
    if (onPick)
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
        const auto on = (int) wire.direction == i;
        if (on)
        {
            g.setColour (p.text);
            g.fillRect (cell);
        }
        g.setColour (on ? p.on : p.text);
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

DockedBox::DockedBox (Field& f) : field (f), close (Icon::Cross, "Close (Esc)")
{
    setOpaque (true);
    close.onClick = [this] { field.letGo(); };
    addAndMakeVisible (close);
}

void DockedBox::resized() { close.setBounds (getWidth() - 26, 4, 20, 20); }

void DockedBox::paintFrame (juce::Graphics& g, const juce::String& title, const juce::Colour* own) const
{
    const auto& p = paletteOf (*this);
    g.fillAll (p.sunk);
    g.setColour (p.lineStrong);
    g.drawRect (getLocalBounds());
    g.drawRect (closeUp());
    drawCorners (g, getLocalBounds(), p.text);
    if (own != nullptr)
    {
        g.setColour (*own);
        g.fillRect (10, 9, 10, 10);
    }
    drawSmall (g, title, { own != nullptr ? 26.0f : 10.0f, 4.0f, 150.0f, 20.0f }, p.text, juce::Justification::centredLeft);
}

NodeBox::NodeBox (Processor& p, Field& f)
    : DockedBox (f), processor (p), before (Icon::Back, "Previous node"), after (Icon::Forward, "Next node"), pitch ("Pitch", true), mute ("Mute", "Moves, but plays nothing"), section (p, Section::Notes, "notes"),
      grid (p, id::quantize, "Grid"), pull (p, id::strength, "Pull"), length (p, id::length, "Length"), bySpeed (p, id::motion, "By speed"),
      velocity ("Velocity", 1, 127),
      velocityMin (*p.parameters().getParameter (id::velocityMin), [] (float) {}), velocityMax (*p.parameters().getParameter (id::velocityMax), [] (float) {})
{
    before.onClick = [this] { step (-1); };
    after.onClick = [this] { step (1); };
    pitch.setTooltip ("In steps of the scale");
    pitch.bipolar = true;
    pitch.setRange (-highestStep (0), highestStep (0), 1);
    pitch.setDoubleClickReturnValue (true, 0.0);
    pitch.valueText = [this]
    {
        const auto n = juce::jmax (0, field.target());
        return noteName (foldToMidi ((transposed >= 0 ? transposed : shown.root) + stepToSemitones (shown.scale, shown.nodes[(size_t) n].step)));
    };
    pitch.onValueChange = [this]
    {
        if (const auto n = field.target(); n >= 0)
            processor.edit ([&] (Patch& x) { x.nodes[(size_t) n].step = juce::roundToInt (pitch.getValue()); });
        shown = processor.shownPatch();
    };
    mute.onClick = [this]
    {
        if (const auto n = field.target(); n >= 0)
            processor.edit ([n] (Patch& x) { x.nodes[(size_t) n].muted = ! x.nodes[(size_t) n].muted; });
    };
    grid.setTooltip ("Grid notes wait for");
    pull.setTooltip ("How close to the grid");
    length.setTooltip ("Note length");
    bySpeed.setTooltip ("Slow hits last longer");
    velocity.setTooltip ("Quietest and loudest a rail plays");
    velocity.onStart = [this]
    {
        velocityMin.beginGesture();
        velocityMax.beginGesture();
    };
    velocity.onChange = [this]
    {
        velocityMin.setValueAsPartOfGesture ((float) velocity.low());
        velocityMax.setValueAsPartOfGesture ((float) velocity.high());
    };
    velocity.onEnd = [this]
    {
        velocityMin.endGesture();
        velocityMax.endGesture();
    };
    for (auto* c : std::initializer_list<juce::Component*> { &before, &after, &pitch, &mute, &section.dice, &section.lock, &grid, &pull, &length, &bySpeed, &velocity })
        addAndMakeVisible (c);
}

void NodeBox::step (int by)
{
    const auto count = processor.shownPatch().nodeCount;
    if (const auto n = field.target(); n >= 0)
        field.lockOn ((n + by + count) % count);
}

void NodeBox::refresh (const Patch& p, const NoteControls& notes, int transposedTo)
{
    shown = p;
    transposed = transposedTo;
    section.refresh();
    if (const auto n = field.target(); n >= 0 && ! pitch.isMouseButtonDown())
    {
        if (const auto highest = highestStep (p.scale); (int) pitch.getMaximum() != highest)
            pitch.setRange (-highest, highest, 1);
        pitch.setValue (p.nodes[(size_t) n].step, juce::dontSendNotification);
        mute.setToggleState (p.nodes[(size_t) n].muted, juce::dontSendNotification);
    }
    grid.show (notes[NoteControl::Quantize]);
    pull.show (notes[NoteControl::Strength]);
    length.show (notes[NoteControl::Length]);
    bySpeed.show (notes[NoteControl::Motion]);
    const auto low = notes[NoteControl::VelocityMin], high = notes[NoteControl::VelocityMax];
    velocity.set (juce::jmin (low, high), juce::jmax (low, high));
}

void NodeBox::paint (juce::Graphics& g)
{
    const auto n = field.target();
    if (n < 0)
        return;
    const auto& p = paletteOf (*this);
    paintFrame (g, "NODE " + juce::String (n + 1) + "  " + pitch.valueText(), &p.node[(size_t) n]);
    field.paintTarget (g, closeUp().reduced (1).toFloat());
    drawSmall (g, "ALL NOTES", { 10.0f, 176.0f, 70.0f, 16.0f }, p.dim, juce::Justification::centredLeft, 10.0f);
    g.setColour (p.lineStrong);
    g.fillRect (76, 184, getWidth() - 132, 1);
    drawSmall (g, "VELOCITY", { 10.0f, 278.0f, 80.0f, 16.0f }, p.dim, juce::Justification::centredLeft);
    drawSmall (g, juce::String (juce::roundToInt (velocity.low())) + "-" + juce::String (juce::roundToInt (velocity.high())), { 180.0f, 278.0f, 60.0f, 16.0f }, p.text, juce::Justification::centredRight);
}

void NodeBox::resized()
{
    DockedBox::resized();
    before.setBounds (getWidth() - 72, 4, 20, 20);
    after.setBounds (getWidth() - 50, 4, 20, 20);
    pitch.setBounds (8, 144, 162, 22);
    mute.setBounds (178, 144, 62, 22);
    section.dice.setBounds (getWidth() - 50, 174, 20, 20);
    section.lock.setBounds (getWidth() - 28, 174, 20, 20);
    const auto dial = [] (Dial& d, int middle) { d.setBounds (middle - Dial::wide / 2, 196, Dial::wide, Dial::high); };
    dial (grid, 30);
    dial (pull, 82);
    dial (length, 137);
    bySpeed.setBounds (169, 196, 72, Dial::high);
    velocity.setBounds (86, 274, 94, 24);
}

//==============================================================================

InPatch RailBox::onRail (double low, double high, double step, double usual,
                         std::function<double (const Wire&)> get, std::function<void (Wire&, double)> set, std::function<juce::String (const Wire&)> text)
{
    const auto which = [this] (const Patch& p) { return field.picked() >= 0 && field.picked() < p.wireCount ? field.picked() : -1; };
    return { low, high, step, usual,
             [which, get, usual] (const Patch& p) { const auto w = which (p); return w < 0 ? usual : get (p.wires[(size_t) w]); },
             [which, set] (Patch& p, double v) { if (const auto w = which (p); w >= 0) set (p.wires[(size_t) w], v); },
             [which, text] (const Patch& p) { const auto w = which (p); return w < 0 ? juce::String() : text (p.wires[(size_t) w]); } };
}

void RailBox::change (const std::function<void (Wire&)>& how)
{
    processor.edit ([&] (Patch& p)
    {
        if (field.picked() >= 0 && field.picked() < p.wireCount)
            how (p.wires[(size_t) field.picked()]);
    });
}

RailBox::RailBox (Processor& p, Field& f)
    : DockedBox (f), processor (p), section (p, Section::Wires, "rails"), turn (Icon::Turn, "Turn it upright or level"), part ({ "Melody", "Chord", "Bass" }, "Part"),
      pitch (p, onRail (-24, 24, 1, 0, [] (const Wire& w) { return (double) w.pitch; }, [] (Wire& w, double v) { w.pitch = juce::roundToInt (v); },
                        [] (const Wire& w) { return (w.pitch > 0 ? "+" : "") + juce::String (w.pitch); }), "Pitch"),
      width (p, onRail (0, widestRail, 0, 0.12, [] (const Wire& w) { return (double) w.half() * 2.0; }, [] (Wire& w, double v) { setWidth (w, (float) v); },
                        [] (const Wire& w) { return w.isRail() ? widthText (w.width) : juce::String ("Wire"); }), "Width"),
      chance (p, onRail (0, 1, 0, 1, [] (const Wire& w) { return (double) w.chance; }, [] (Wire& w, double v) { w.chance = (float) v; }, [] (const Wire& w) { return percentText (w.chance); }), "Chance"),
      stretch (p, onRail (-2, 2, 0, 0, [] (const Wire& w) { return (double) w.stretch; }, [] (Wire& w, double v) { w.stretch = (float) v; }, [] (const Wire& w) { return stretchText (w.stretch); }), "Ring"),
      remove ("Del", "Remove this rail (Delete)")
{
    pitch.setTooltip ("Added to the node's pitch");
    width.setTooltip ("A note holds while its node's inside");
    chance.setTooltip ("How often a hit plays");
    stretch.setTooltip ("How long it rings after");
    part.setTooltip ("What this rail plays");
    remove.onClick = [this] { field.removePicked(); };
    turn.onClick = [this] { change ([] (Wire& w) { turnWire (w); }); };
    part.onPick = [this] (int i) { change ([i] (Wire& w) { w.part = (Part) i; }); };
    direction.onPick = [this] (Direction d) { change ([d] (Wire& w) { w.direction = d; }); };
    for (auto* c : std::initializer_list<juce::Component*> { &section.dice, &section.lock, &turn, &part, &pitch, &width, &chance, &stretch, &direction, &remove })
        addAndMakeVisible (c);
}

void RailBox::refresh (const Patch& p)
{
    const auto i = field.picked();
    if (i < 0 || i >= p.wireCount)
        return;
    const auto& w = p.wires[(size_t) i];
    title = (w.isRail() ? "RAIL " : "WIRE ") + juce::String (i + 1) + "/" + juce::String (p.wireCount);
    section.refresh();
    width.setUsable (w.isRail()); // a wire from an older project has none
    for (auto* d : { &pitch, &width, &chance, &stretch })
        d->refresh (p);
    turn.setTooltip (w.isRail() ? "Turn it upright or level" : "Make this wire a rail");
    part.setSelected ((int) w.part);
    direction.show (w);
}

void RailBox::paint (juce::Graphics& g)
{
    paintFrame (g, title, nullptr);
    field.paintWall (g, closeUp().reduced (1).toFloat());
    drawSmall (g, "PLAYS FROM", { 10.0f, 268.0f, 80.0f, 16.0f }, paletteOf (*this).dim, juce::Justification::centredLeft, 10.0f);
}

void RailBox::resized()
{
    DockedBox::resized();
    section.lock.setBounds (getWidth() - 50, 4, 20, 20);
    section.dice.setBounds (getWidth() - 72, 4, 20, 20);
    turn.setBounds (getWidth() - 96, 4, 20, 20);
    part.setBounds (8, 144, getWidth() - 16, 22);
    int middle = 34;
    for (auto* d : { &pitch, &width, &chance, &stretch })
    {
        d->setBounds (middle - Dial::wide / 2, 173, Dial::wide, Dial::high);
        middle += 60;
    }
    direction.setBounds (92, 262, 102, 28);
    remove.setBounds (206, 262, 34, 28);
}

//==============================================================================

ChordBoxes::ChordBoxes (Processor& p) : processor (p) { setTitle ("Chords"); }

void ChordBoxes::refresh (const Patch& p, int root)
{
    const auto& now = processor.display();
    setTooltip (p.harmony.fromNodes ? "The chords the nodes chose" : "Drag up or down to change one");
    if (p.number != shown.number || p.harmony.fromNodes != shown.harmony.fromNodes)
        chosen.fill (-1);
    const auto isPlaying = now.active.load();
    const auto at = now.beat.load();
    const auto which = (int64_t) std::floor (at / chordBeats[(size_t) p.harmony.lasts] + 1.0e-9);
    if (isPlaying && p.harmony.fromNodes)
    {
        if (which != chosenAt)
            std::rotate (chosen.begin(), chosen.begin() + 1, chosen.end());
        chosen.back() = now.degree.load(); // it can come a moment after the chord's time does
    }
    chosenAt = which;
    if (! isPlaying && ! playing && p == shown && root == rootShown)
        return;
    shown = p;
    rootShown = root;
    beat = at;
    playing = isPlaying;
    repaint();
}

void ChordBoxes::paintChord (juce::Graphics& g, juce::Rectangle<float> r, int degree, const juce::String& under, bool isNow) const
{
    const auto& p = paletteOf (*this);
    g.setColour (isNow ? p.text : p.lineStrong);
    g.drawRect (r, 1.0f);
    const auto isWide = r.getWidth() > 90.0f;
    const auto strength = isNow ? 1.0f : 0.55f;
    if (isWide)
        drawSmall (g, under, r.withTrimmedLeft (10.0f).withTop (r.getY() + 52.0f).withHeight (16.0f), isNow ? p.red : p.dim, juce::Justification::centredLeft, 10.0f);
    if (degree < 0)
        return;
    g.setColour (p.text.withMultipliedAlpha (strength));
    g.setFont (font (Face::Display, isWide ? 26.0f : 16.0f));
    g.drawText (chordName (shown, degree, rootShown), r.withTrimmedLeft (isWide ? 10.0f : 8.0f).withTop (r.getY() + (isWide ? 12.0f : 8.0f)).withHeight (32.0f), juce::Justification::centredLeft, false);

    // Its notes, over the octaves from the root.
    Voicing voices;
    const auto count = voiceChord (shown.scale, shown.harmony, degree, voices);
    const auto left = isWide ? r.getX() + juce::jmin (62.0f, r.getWidth() * 0.5f) : r.getX() + 8.0f, wide = r.getRight() - 10.0f - left;
    const auto heightOf = [&] (int above) { return r.getY() + 70.0f - (float) juce::jlimit (-8, 28, above + 8) / 36.0f * (isWide ? 60.0f : 32.0f); };
    g.setColour (p.line);
    if (isWide)
        for (const auto octave : { 0, 12, 24 })
            g.fillRect (left, std::round (heightOf (octave)), wide, 1.0f);
    g.setColour ((isNow && playing && shown.has (Part::Chord) ? p.red : p.text).withMultipliedAlpha (strength));
    for (int v = 0; v < count; ++v)
        g.fillRect (left, heightOf (voices[(size_t) v]) - 1.5f, wide, 3.0f);
}

void ChordBoxes::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    const auto& h = shown.harmony;
    if (h.fromNodes && ! shown.has (Part::Chord) && ! shown.has (Part::Bass))
    {
        g.setColour (p.line);
        g.drawRect (getLocalBounds());
        g.setColour (p.dim);
        g.setFont (labelFont());
        g.drawText ("A CHORD OR BASS RAIL STARTS THESE", getLocalBounds(), juce::Justification::centred, false);
        return;
    }
    const auto lasts = chordBeats[(size_t) h.lasts];
    const auto n = count();
    const auto each = (float) getWidth() / (float) n;
    const auto now = h.fromNodes ? n - 1 : chordIndexAt (h, beat);
    for (int i = 0; i < n; ++i)
    {
        const auto isNow = i == now && (playing || h.fromNodes);
        const juce::Rectangle<float> r (each * (float) i, 0.0f, each - (i < n - 1 ? 6.0f : 0.0f), (float) getHeight());
        paintChord (g, r, h.fromNodes ? chosen[(size_t) i] : degreeOf (shown.scale, h, i), ! h.fromNodes ? juce::String (i + 1) : isNow ? juce::String ("NOW") : "-" + juce::String (n - 1 - i), isNow);
        if (isNow && playing)
        {
            g.setColour (p.red);
            g.fillRect (r.getX(), r.getBottom() - 2.0f, r.getWidth() * (float) (beat / lasts - std::floor (beat / lasts)), 2.0f);
        }
    }
}

void ChordBoxes::mouseDown (const juce::MouseEvent& e)
{
    held = shown.harmony.fromNodes ? -1 : juce::jlimit (0, count() - 1, e.x * count() / juce::jmax (1, getWidth()));
    if (held >= 0)
        heldDegree = degreeOf (shown.scale, shown.harmony, held);
}

void ChordBoxes::mouseDrag (const juce::MouseEvent& e)
{
    if (held < 0)
        return;
    processor.edit ([&] (Patch& p)
    {
        if (held < p.harmony.count)
            p.harmony.degrees[(size_t) held] = juce::jlimit (0, scales[(size_t) p.scale].count - 1, heldDegree + juce::roundToInt ((float) -e.getDistanceFromDragStartY() / 14.0f));
    });
}

//==============================================================================

ChordPane::ChordPane (Processor& p)
    : source ({ "Nodes", "Steps" }, "Chords come from"),
      lasts (p, chordValue<int> (&Harmony::lasts, 0, (double) chordBeats.size() - 1, 1, 1, chordLengthText), "Lasts", true),
      count (p, chordValue<int> (&Harmony::count, 1, maxChords, 1, 4, [] (int v) { return juce::String (v); }), "Steps", true), boxes (p),
      chordStrikes (p, chordValue<int> (&Harmony::chordStrikes, 0, (double) strikesPerChord.size() - 1, 1, 0, timesText), "Hits", true),
      chordHold (p, chordValue<float> (&Harmony::chordHold, shortestHold, 1.0, 0.0, 0.95, percentText), "Hold", true),
      voices (p, chordValue<int> (&Harmony::voices, fewestVoices, mostVoices, 1, 3, [] (int v) { return juce::String (v); }), "Notes", true),
      bassStrikes (p, chordValue<int> (&Harmony::bassStrikes, 0, (double) strikesPerChord.size() - 1, 1, 0, timesText), "Hits", true),
      bassHold (p, chordValue<float> (&Harmony::bassHold, shortestHold, 1.0, 0.0, 0.95, percentText), "Hold", true),
      lift (p, chordValue<int> (&Harmony::lift, 0, highestLift, 1, 0, [] (int v) { return (v > 0 ? "+" : "") + juce::String (v); }), "Lift", true),
      follow (p, chordValue<float> (&Harmony::follow, 0.0, 1.0, 0.0, 0.0, percentText), "Fit", true),
      open ("Open", "Spread the chord out")
{
    source.setTooltip ("Nodes choose the chords, or steps do");
    lasts.setTooltip ("How long each chord lasts");
    count.setTooltip ("Chords before it comes round");
    voices.setTooltip ("Notes in a chord");
    chordStrikes.setTooltip ("Most times each chord is played");
    chordHold.setTooltip ("How long it's held");
    bassStrikes.setTooltip ("Most times each bass is played");
    bassHold.setTooltip ("How long it's held");
    lift.setTooltip ("Moves the melody up in octaves");
    follow.setTooltip ("Melody notes that join the chord");
    source.onPick = [&p] (int i) { p.edit ([&] (Patch& x) { x.harmony.fromNodes = i == 0; }); };
    open.onClick = [&p] { p.edit ([] (Patch& x) { x.harmony.open = ! x.harmony.open; }); };
    for (auto* c : std::initializer_list<juce::Component*> { &source, &lasts, &count, &boxes, &chordStrikes, &chordHold, &voices, &open, &bassStrikes, &bassHold, &lift, &follow })
        addAndMakeVisible (c);
}

void ChordPane::refresh (const Patch& p, int root)
{
    boxes.refresh (p, root);
    for (auto* c : { &lasts, &count, &chordStrikes, &chordHold, &voices, &bassStrikes, &bassHold, &lift, &follow })
        c->refresh (p);
    source.setSelected (p.harmony.fromNodes ? 0 : 1);
    count.setUsable (! p.harmony.fromNodes);
    open.setToggleState (p.harmony.open, juce::dontSendNotification);
    open.setButtonText (p.harmony.open ? "Open" : "Close");
    if (const std::array<bool, 3> now { p.has (Part::Chord), p.has (Part::Bass), p.has (Part::Melody) }; now != plays)
    {
        plays = now;
        repaint();
    }
    for (auto* c : std::initializer_list<juce::Component*> { &chordStrikes, &chordHold, &voices, &open })
        c->setVisible (plays[0]);
    for (auto* c : { &bassStrikes, &bassHold })
        c->setVisible (plays[1]);
    for (auto* c : { &lift, &follow })
        c->setVisible (plays[2]);
}

void ChordPane::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    const char* const names[] { "CHORD", "BASS", "MELODY" };
    for (int row = 0; row < 3; ++row)
    {
        const auto on = plays[(size_t) row];
        g.setColour (on ? p.text : p.dim);
        g.setFont (labelFont());
        g.drawText (names[row], partsLeft, row * rowStep, 70, 24, juce::Justification::centredLeft, false);
        if (! on)
            drawSmall (g, "NO RAIL PLAYS THIS YET", juce::Rectangle<int> (partsLeft + 72, row * rowStep, 260, 24).toFloat(), p.dim, juce::Justification::centredLeft);
    }
}

void ChordPane::resized()
{
    source.setBounds (0, 0, 128, 24);
    lasts.setBounds (0, rowStep, 128, 24);
    count.setBounds (0, 2 * rowStep, 128, 24);
    boxes.setBounds (144, 0, 508, 80);
    const auto place = [] (juce::Component& c, int row, int column, int wide = 86) { c.setBounds (partsLeft + 72 + column * 90, row * rowStep, wide, 24); };
    place (chordStrikes, 0, 0);
    place (chordHold, 0, 1);
    place (voices, 0, 2);
    place (open, 0, 3, 60);
    place (bassStrikes, 1, 0);
    place (bassHold, 1, 1);
    place (lift, 2, 0);
    place (follow, 2, 1);
}

} // namespace fd17
