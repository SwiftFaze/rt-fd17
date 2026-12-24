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
      fm (p, "FM", 0.0, 1.0, 0.0, 0.0, [w] (const Patch& x) { return (x.*w).fm; },
          [w] (Patch& x, double v) { (x.*w).fm = (float) v; }, [w] (const Patch& x) { return percentText ((x.*w).fm); }),
      am (p, "AM", 0.0, 1.0, 0.0, 0.0, [w] (const Patch& x) { return (x.*w).am; },
          [w] (Patch& x, double v) { (x.*w).am = (float) v; }, [w] (const Patch& x) { return percentText ((x.*w).am); })
{
    freq.setTooltip ("Speed across this axis");
    phase.setTooltip ("Spread between neighbours");
    variation.setTooltip ("How much faster each node is");
    amp.setTooltip ("How far the nodes swing");
    fm.setTooltip ("Random speed, node by node");
    am.setTooltip ("Random swing, node by node");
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
    auto left = area.removeFromLeft (126).withSizeKeepingCentre (126, 50);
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
    const juce::Point<float> forward { -(wire.loudY - wire.softY) / length, -(wire.loudX - wire.softX) / length };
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
        const auto way = i == 2 ? -forward : forward;
        const juce::Line<float> line (cell.toFloat().getCentre() - way * 8.0f, cell.toFloat().getCentre() + way * 8.0f);
        juce::Path arrow;
        arrow.addArrow (line, 1.5f, 8.0f, 6.0f);
        if (i == 0)
            arrow.addArrow (line.reversed(), 1.5f, 8.0f, 6.0f);
        g.fillPath (arrow);
        g.setColour (p.lineStrong);
        if (i > 0)
            g.fillRect (left, 0, 1, getHeight());
    }
    g.setColour (p.lineStrong);
    g.drawRect (getLocalBounds());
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
    : processor (p), field (f),
      pitch (makeDial ("Pitch", -24, 24, 1, 0, [] (const Wire& w) { return (double) w.pitch; },
                       [] (Wire& w, double v) { w.pitch = juce::roundToInt (v); }, [] (const Wire& w) { return semitoneText (w.pitch); })),
      chance (makeDial ("Chance", 0, 1, 0, 1, [] (const Wire& w) { return (double) w.chance; },
                        [] (Wire& w, double v) { w.chance = (float) v; }, [] (const Wire& w) { return percentText (w.chance); })),
      stretch (makeDial ("Length", -2, 2, 0, 0, [] (const Wire& w) { return (double) w.stretch; },
                         [] (Wire& w, double v) { w.stretch = (float) v; }, [] (const Wire& w) { return stretchText (w.stretch); })),
      remove (Icon::Cross, "Remove this wire (Delete)")
{
    setInterceptsMouseClicks (false, true); // the section's dice and lock sit in its corner
    pitch.setTooltip ("Added to the node's pitch");
    chance.setTooltip ("How often a hit plays");
    stretch.setTooltip ("Against the length in NOTES");
    remove.onClick = [this] { field.removePicked(); };
    direction.onPick = [this] (Direction d)
    {
        processor.edit ([&] (Patch& x)
        {
            if (field.picked() >= 0 && field.picked() < x.wireCount)
                x.wires[(size_t) field.picked()].direction = d;
        });
    };
    for (auto* c : std::initializer_list<juce::Component*> { &pitch, &chance, &stretch, &direction, &remove })
        addAndMakeVisible (c);
}

void WirePane::refresh (const Patch& p)
{
    const auto w = field.picked();
    const auto any = w >= 0 && w < p.wireCount;
    const auto text = any ? "WIRE " + juce::String (w + 1) + "/" + juce::String (p.wireCount)
                          : p.wireCount == 0 ? juce::String ("NO WIRES") : juce::String (p.wireCount) + (p.wireCount == 1 ? " WIRE" : " WIRES");
    if (text != title)
    {
        title = text;
        repaint();
    }
    for (auto* d : { &pitch, &chance, &stretch })
    {
        d->setEnabled (any);
        d->setAlpha (any ? 1.0f : 0.4f);
        d->refresh (p);
    }
    remove.setEnabled (any);
    direction.show (any ? &p.wires[(size_t) w] : nullptr);
}

void WirePane::paint (juce::Graphics& g)
{
    g.setColour (paletteOf (*this).dim);
    g.setFont (labelFont());
    g.drawText (title, 6, 0, 120, 20, juce::Justification::centredLeft, false);
}

void WirePane::resized()
{
    remove.setBounds (128, 0, 20, 20);
    auto dials = getLocalBounds().withTrimmedTop (26).withHeight (70);
    direction.setBounds (dials.removeFromRight (120).withSizeKeepingCentre (120, 28));
    dials.removeFromRight (12);
    const auto each = dials.getWidth() / 3;
    for (auto* d : { &pitch, &chance, &stretch })
        d->setBounds (dials.removeFromLeft (each));
}

} // namespace fd17
