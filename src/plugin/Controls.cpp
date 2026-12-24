#include "Controls.h"

namespace fd17
{

OutlineButton::OutlineButton (const juce::String& text, const juce::String& tip) : Button (text)
{
    setButtonText (text);
    setTooltip (tip);
    setWantsKeyboardFocus (false); // keeps R and the arrows working after a click
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void OutlineButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto& p = paletteOf (*this);
    const auto on = getToggleState();
    const auto filled = on != (over && ! down);
    const auto accent = live && on ? p.red : p.text;
    if (filled)
        g.fillAll (accent);
    g.setColour (filled ? accent : p.lineStrong);
    g.drawRect (getLocalBounds());
    g.setColour ((filled ? p.on : p.text).withMultipliedAlpha (isEnabled() ? 1.0f : 0.4f));
    g.setFont (getHeight() < 24 ? font (Face::Mono, 11.0f) : labelFont());
    g.drawFittedText (getButtonText().toUpperCase(), getLocalBounds().reduced (3, 0), juce::Justification::centred, 1, 0.8f);
}

IconButton::IconButton (Icon i, const juce::String& name) : Button (name), icon (i)
{
    setTitle (name);
    setTooltip (name);
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void IconButton::setIcon (Icon newIcon)
{
    if (icon == newIcon)
        return;
    icon = newIcon;
    repaint();
}

void IconButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto& p = paletteOf (*this);
    const auto filled = isEnabled() && getToggleState() != (over && ! down);
    if (filled)
        g.fillAll (p.text);
    g.setColour (filled ? p.text : p.lineStrong);
    g.drawRect (getLocalBounds());
    const auto size = (float) juce::jmin (getWidth(), getHeight()) * 0.46f;
    drawIcon (g, icon, getLocalBounds().toFloat().withSizeKeepingCentre (size, size),
              (filled ? p.on : p.text).withMultipliedAlpha (isEnabled() ? 1.0f : 0.3f));
}

//==============================================================================

Segments::Segments (juce::StringArray n, const juce::String& title) : names (std::move (n))
{
    setTitle (title);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void Segments::setSelected (int index)
{
    if (selected == index)
        return;
    selected = index;
    repaint();
}

int Segments::indexAt (juce::Point<int> p) const
{
    return juce::jlimit (0, names.size() - 1, p.x * names.size() / juce::jmax (1, getWidth()));
}

void Segments::mouseDown (const juce::MouseEvent& e)
{
    if (onPick)
        onPick (indexAt (e.getPosition()));
}

void Segments::mouseMove (const juce::MouseEvent& e)
{
    hovered = indexAt (e.getPosition());
    repaint();
}

void Segments::mouseExit (const juce::MouseEvent&)
{
    hovered = -1;
    repaint();
}

void Segments::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.setFont (getHeight() < 24 ? font (Face::Mono, 11.0f) : labelFont());
    for (int i = 0; i < names.size(); ++i)
    {
        const auto left = i * getWidth() / names.size(), right = (i + 1) * getWidth() / names.size();
        const juce::Rectangle<int> cell (left, 0, right - left, getHeight());
        if (i == selected || i == hovered)
        {
            g.setColour (i == selected ? p.text : p.raised);
            g.fillRect (cell);
        }
        g.setColour (i == selected ? p.on : p.text);
        g.drawText (names[i].toUpperCase(), cell, juce::Justification::centred);
        g.setColour (p.lineStrong);
        if (i > 0)
            g.fillRect (left, 0, 1, getHeight());
    }
    g.setColour (p.lineStrong);
    g.drawRect (getLocalBounds());
}

//==============================================================================

Value::Value (const juce::String& text) : label (text)
{
    setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    setTitle (text);
    setWantsKeyboardFocus (false);
}

juce::String Value::text() const
{
    const auto t = valueText ? valueText().toUpperCase() : juce::String();
    return t.length() > 1 && t[0] == 'X' && juce::CharacterFunctions::isDigit (t[1]) ? juce::String::charToString (0xd7) + t.substring (1) : t;
}

void Value::setUsable (bool usable)
{
    if (isEnabled() != usable)
        setEnabled (usable);
}

void Value::enablementChanged()
{
    juce::Slider::enablementChanged();
    setAlpha (isEnabled() ? 1.0f : 0.4f);
}

void Value::setLabel (const juce::String& text)
{
    if (label == text)
        return;
    label = text;
    repaint();
}

Dial::Dial (const juce::String& text) : Value (text)
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setMouseDragSensitivity (180);
}

void Dial::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    const float radius = 21.0f, sweep = juce::MathConstants<float>::pi * 0.75f;
    const juce::Point<float> centre ((float) getWidth() * 0.5f, 30.0f);
    const auto towards = [sweep] (float v) // 0 to 1, from the lower left round to the lower right
    {
        const auto a = juce::jmap (v, -sweep, sweep);
        return juce::Point<float> (std::sin (a), -std::cos (a));
    };
    const auto isOver = isMouseOverOrDragging() && isEnabled();
    Strokes ticks, mark;
    for (int i = 0; i <= 20; ++i)
        ticks.line (centre + towards ((float) i / 20.0f) * radius, centre + towards ((float) i / 20.0f) * (radius + (i % 5 == 0 ? 5.0f : 2.5f)));
    ticks.draw (g, isOver ? p.text : p.mid);

    const auto value = (float) valueToProportionOfLength (getValue()), from = bipolar ? 0.5f : 0.0f;
    juce::Path arc;
    arc.addCentredArc (centre.x, centre.y, radius - 2.0f, radius - 2.0f, 0.0f, juce::jmap (juce::jmin (from, value), -sweep, sweep), juce::jmap (juce::jmax (from, value), -sweep, sweep), true);
    g.setColour (p.text);
    g.strokePath (arc, juce::PathStrokeType (2.0f));
    mark.line (centre + towards (value) * (radius - 6.0f), centre + towards (value) * (radius + 5.0f), 2.0f);
    mark.draw (g, p.red);

    // The value inside, its unit under it: "3 / BARS".
    const auto shown = text();
    const auto number = shown.upToFirstOccurrenceOf (" ", false, false), unit = shown.fromFirstOccurrenceOf (" ", false, false);
    const auto line = juce::Rectangle<float> (40.0f, 14.0f).withCentre (centre);
    drawSmall (g, number, unit.isEmpty() ? line : line.translated (0.0f, -5.0f), p.text, juce::Justification::centred, number.length() > 4 ? 8.5f : 10.0f);
    if (unit.isNotEmpty())
        drawSmall (g, unit, line.translated (0.0f, 6.0f), p.text, juce::Justification::centred, 7.5f);
    g.setColour (p.dim);
    g.setFont (labelFont());
    g.drawText (label.toUpperCase(), juce::Rectangle<float> (0.0f, 58.0f, (float) getWidth(), 16.0f), juce::Justification::centred, false);
}

Cell::Cell (const juce::String& text, bool isNamed) : Value (text), named (isNamed)
{
    setSliderStyle (juce::Slider::LinearBar);
    setSliderSnapsToMousePosition (true);
    setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
}

void Cell::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    const auto area = getLocalBounds().toFloat();
    const auto value = (float) valueToProportionOfLength (getValue()), from = bipolar ? 0.5f : 0.0f;
    const auto filled = area.withX (area.getWidth() * juce::jmin (from, value)).withWidth (area.getWidth() * std::abs (value - from));
    g.setColour (p.line);
    g.fillRect (filled);
    g.setColour (isMouseOverOrDragging() && isEnabled() ? p.text : p.lineStrong);
    g.drawRect (getLocalBounds());
    g.setColour (p.red);
    g.fillRect (filled.withTop (area.getBottom() - 3.0f).withWidth (juce::jmax (2.0f, filled.getWidth())));
    g.setColour (p.text);
    g.setFont (font (Face::Mono, 11.0f));
    g.drawFittedText (named ? label.toUpperCase() + " " + text() : text(), getLocalBounds().reduced (3, 0), juce::Justification::centred, 1, 0.75f);
}

//==============================================================================

RangeBar::RangeBar (const juce::String& title, double l, double h, double a, double s) : lowest (l), highest (h), apart (a), skew (s), from (l), to (h)
{
    setTitle (title);
    setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
}

void RangeBar::set (double low, double high)
{
    if (held || (low == from && high == to))
        return;
    from = low;
    to = high;
    repaint();
}

float RangeBar::placeOf (double v) const { return margin + ((float) getWidth() - 2.0f * margin) * (float) std::pow ((v - lowest) / (highest - lowest), 1.0 / skew); }

double RangeBar::valueAt (float x) const
{
    const auto along = juce::jlimit (0.0, 1.0, (double) (x - margin) / juce::jmax (1.0, (double) getWidth() - 2.0 * margin));
    return std::round (lowest + (highest - lowest) * std::pow (along, skew));
}

void RangeBar::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    const auto y = (float) getHeight() * 0.5f, a = placeOf (from), b = placeOf (to);
    g.setColour (p.lineStrong);
    g.fillRect (margin, y - 0.5f, (float) getWidth() - 2.0f * margin, 1.0f);
    g.setColour (p.text);
    g.fillRect (a, y - 1.5f, b - a, 3.0f);
    g.setColour (p.red);
    for (const auto x : { a, b })
        g.fillRect (x - 2.0f, y - 8.0f, 4.0f, 16.0f);
}

void RangeBar::mouseDown (const juce::MouseEvent& e)
{
    const auto a = placeOf (from), b = placeOf (to);
    holdsLow = std::abs (e.position.x - a) == std::abs (e.position.x - b) ? e.position.x < a : std::abs (e.position.x - a) < std::abs (e.position.x - b);
    held = true;
    if (onStart)
        onStart();
    mouseDrag (e);
}

void RangeBar::mouseDrag (const juce::MouseEvent& e)
{
    const auto v = valueAt (e.position.x);
    if (holdsLow)
        from = juce::jlimit (lowest, to - apart, v);
    else
        to = juce::jlimit (from + apart, highest, v);
    if (onChange)
        onChange();
    repaint();
}

void RangeBar::mouseUp (const juce::MouseEvent&)
{
    held = false;
    if (onEnd)
        onEnd();
}

//==============================================================================

SectionButtons::SectionButtons (Processor& p, Section s, const juce::String& w)
    : processor (p), section (s), what (w), dice (Icon::Dice, "Randomise " + w), lock (Icon::Unlocked, "Lock " + w)
{
    dice.onClick = [this] { processor.rollOwn (section); };
    lock.onClick = [this] { processor.setLocked (section, ! processor.locks()[section]); };
}

void SectionButtons::refresh()
{
    dice.setEnabled (processor.canRollOwn (section));
    showLock (lock, processor, section, what);
}

void showLock (IconButton& button, const Processor& processor, Section section, const juce::String& what)
{
    const auto locked = processor.locks()[section];
    button.setToggleState (locked, juce::dontSendNotification);
    button.setIcon (locked ? Icon::Locked : Icon::Unlocked);
    button.setTooltip ((locked ? "Unlock " : "Lock ") + what);
}

} // namespace fd17
