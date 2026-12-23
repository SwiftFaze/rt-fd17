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
    g.setColour ((filled ? (live && on ? obiInk : p.ground) : p.text).withMultipliedAlpha (isEnabled() ? 1.0f : 0.4f));
    g.setFont (labelFont());
    g.drawText (getButtonText().toUpperCase(), getLocalBounds(), juce::Justification::centred);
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
              (filled ? p.ground : p.text).withMultipliedAlpha (isEnabled() ? 1.0f : 0.3f));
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
    g.setFont (labelFont());
    for (int i = 0; i < names.size(); ++i)
    {
        const auto left = i * getWidth() / names.size(), right = (i + 1) * getWidth() / names.size();
        const juce::Rectangle<int> cell (left, 0, right - left, getHeight());
        if (i == selected || i == hovered)
        {
            g.setColour (i == selected ? p.text : p.raised);
            g.fillRect (cell);
        }
        g.setColour (i == selected ? p.ground : p.text);
        g.drawText (names[i].toUpperCase(), cell, juce::Justification::centred);
        g.setColour (p.lineStrong);
        if (i > 0)
            g.fillRect (left, 0, 1, getHeight());
    }
    g.setColour (p.lineStrong);
    g.drawRect (getLocalBounds());
}

//==============================================================================

Dial::Dial (const juce::String& text) : label (text)
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    setTitle (text);
    setWantsKeyboardFocus (false);
    setMouseDragSensitivity (180);
}

void Dial::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    auto area = getLocalBounds().toFloat();
    const auto text = area.removeFromBottom (16.0f);
    const auto centre = area.getCentre();
    const auto radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 6.0f;
    const auto angle = [] (float v) { return juce::jmap (v, -2.4f, 2.4f); };
    const auto arc = [&] (float from, float to, float r, float thickness, juce::Colour colour)
    {
        juce::Path path;
        path.addCentredArc (centre.x, centre.y, r, r, 0.0f, angle (juce::jmin (from, to)), angle (juce::jmax (from, to)), true);
        g.setColour (colour);
        g.strokePath (path, juce::PathStrokeType (thickness));
    };
    const auto hand = [&] (float v, float from, float to, float thickness, juce::Colour colour)
    {
        const auto a = angle (v);
        const juce::Point<float> direction { std::sin (a), -std::cos (a) };
        g.setColour (colour);
        g.drawLine ({ centre + direction * from, centre + direction * to }, thickness);
    };

    const auto value = (float) valueToProportionOfLength (getValue());
    arc (0.0f, 1.0f, radius, 2.0f, p.lineStrong);
    arc (bipolar ? 0.5f : 0.0f, value, radius, 3.0f, p.text);
    hand (value, radius * 0.45f, radius, 3.0f, p.text);

    const auto active = isMouseOverOrDragging() && isEnabled() && valueText;
    g.setFont (active ? font (Face::Mono, 11.0f) : labelFont());
    g.setColour (active ? p.text : p.dim);
    // A few pixels clear of the next dial's label, squeezing a long name to fit.
    g.drawFittedText (active ? valueText() : label.toUpperCase(), text.toNearestInt().reduced (3, 0), juce::Justification::centred, 1, 0.7f);
}

} // namespace fd17
