#pragma once

#include "Processor.h"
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

// A value to drag, with its text always in it.
class Value : public juce::Slider
{
public:
    explicit Value (const juce::String& label);
    std::function<juce::String()> valueText;
    bool bipolar = false;
    void setUsable (bool); // dimmed when nothing listens to it
    void setLabel (const juce::String&);

protected:
    void enablementChanged() override;
    juce::String text() const; // in capitals, and x2 with a proper sign
    juce::String label;
};

// A ring of ticks, an arc up to the value and a red mark on it. Its name is below.
class Dial : public Value
{
public:
    explicit Dial (const juce::String& label);
    static constexpr int wide = 58, high = 78; // what it needs, with the ring's middle 30 down
    void paint (juce::Graphics&) override;
};

// A box that fills up to the value, underlined in red.
class Cell : public Value
{
public:
    // With named, the label is written before the value.
    explicit Cell (const juce::String& label, bool named = false);
    void paint (juce::Graphics&) override;

private:
    bool named;
};

// Two marks on a line: the least and the most.
class RangeBar : public juce::Component,
                 public juce::SettableTooltipClient
{
public:
    RangeBar (const juce::String& title, double lowest, double highest, double apart = 0.0, double skew = 1.0);
    void set (double low, double high); // ignored while it's being dragged
    double low() const { return from; }
    double high() const { return to; }
    std::function<void()> onStart, onChange, onEnd;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    static constexpr float margin = 6.0f;
    float placeOf (double) const;
    double valueAt (float x) const;
    const double lowest, highest, apart, skew;
    double from, to;
    bool holdsLow = false, held = false;
};

// Makes any of these set something in the patch.
struct InPatch
{
    double low, high, step, usual;
    std::function<double (const Patch&)> get;
    std::function<void (Patch&, double)> set;
    std::function<juce::String (const Patch&)> text;
};

template <typename Control>
class Patched : public Control
{
public:
    template <typename... Args>
    Patched (Processor& p, InPatch what, Args&&... args) : Control (std::forward<Args> (args)...), get (what.get)
    {
        this->setRange (what.low, what.high, what.step);
        this->setDoubleClickReturnValue (true, what.usual);
        this->bipolar = what.low < 0.0;
        this->onValueChange = [this, &p, set = what.set] { p.edit ([&] (Patch& patch) { set (patch, this->getValue()); }); };
        this->valueText = [&p, text = what.text] { return text (p.shownPatch()); };
    }
    void refresh (const Patch& p)
    {
        if (! this->isMouseButtonDown())
            this->setValue (get (p), juce::dontSendNotification);
        if (const auto now = this->text(); now != shown) // the same value can read differently
        {
            shown = now;
            this->repaint();
        }
    }

private:
    std::function<double (const Patch&)> get;
    juce::String shown;
};
using PatchDial = Patched<Dial>;
using PatchCell = Patched<Cell>;

// And these, a host parameter.
template <typename Control>
class Hosted : public Control
{
public:
    template <typename... Args>
    Hosted (Processor& p, const char* parameter, Args&&... args)
        : Control (std::forward<Args> (args)...), attachment (*p.parameters().getParameter (parameter), *this)
    {
        auto* param = p.parameters().getParameter (parameter);
        this->setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        this->valueText = [this, param] { return param->getText (param->convertTo0to1 ((float) this->getValue()), 32); };
        this->bipolar = param->getNormalisableRange().start < 0.0f && param->getNormalisableRange().end > 0.0f;
    }
    void show (float v) // what's playing, which automation may have rolled over the parameter
    {
        if (! this->isMouseButtonDown())
            this->setValue (v, juce::dontSendNotification);
    }

private:
    juce::SliderParameterAttachment attachment;
};
using HostDial = Hosted<Dial>;
using HostCell = Hosted<Cell>;

// A section's dice and lock.
struct SectionButtons
{
    SectionButtons (Processor&, Section, const juce::String& what);
    void refresh();
    static constexpr int size = 20;
    Processor& processor;
    Section section;
    juce::String what;
    IconButton dice, lock;
};
void showLock (IconButton&, const Processor&, Section, const juce::String& what);

} // namespace fd17
