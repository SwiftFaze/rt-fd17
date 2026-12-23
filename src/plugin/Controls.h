#pragma once

#include "Style.h"

namespace fd17
{

// An outlined button. Fills on hover, and while switched on.
class OutlineButton : public juce::Button
{
public:
    explicit OutlineButton (const juce::String& text, const juce::String& tip = {});
    bool live = false; // fills with red while switched on

private:
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

class IconButton : public juce::Button
{
public:
    IconButton (Icon, const juce::String& name);
    void setIcon (Icon);

private:
    void paintButton (juce::Graphics&, bool over, bool down) override;
    Icon icon;
};

// One choice out of a few, shown side by side.
class Segments : public juce::Component,
                 public juce::SettableTooltipClient
{
public:
    Segments (juce::StringArray names, const juce::String& title);
    void setSelected (int);
    int getSelected() const { return selected; }
    std::function<void (int)> onPick;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    int indexAt (juce::Point<int>) const;
    juce::StringArray names;
    int selected = 0, hovered = -1;
};

// A knob with its name below, which turns into the value while it's used.
class Dial : public juce::Slider
{
public:
    explicit Dial (const juce::String& label);
    std::function<juce::String()> valueText;
    bool bipolar = false;

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    juce::String label;
};

} // namespace fd17
