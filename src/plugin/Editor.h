#pragma once

#include "Panes.h"

namespace fd17
{

// Over the field and the shelves while the host has the plugin switched off. Clicks go
// through: it can still be edited.
class SwitchedOff : public juce::Component
{
public:
    SwitchedOff() { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;
};

// Everything on screen, at a fixed size. The editor scales it.
class Panel : public juce::Component,
              private juce::Timer
{
public:
    static constexpr int width = 1280, height = 800;

    explicit Panel (Processor&);
    ~Panel() override;
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    Field field;

private:
    void timerCallback() override { refresh(); }
    void showScales();
    void showRoots();

    Processor& processor;
    Look look;

    HostDial transpose, speed;
    OutlineButton run;
    juce::ButtonParameterAttachment runAttachment;

    OutlineButton scale, root;
    PitchBars pitches;
    WirePane wire;
    HostDial quantize, strength, length, motion, velocityMin, velocityMax;
    LfoPane x, y;
    PatchDial nodes;

    SwitchedOff switchedOff;
    juce::TooltipWindow tooltips { this, 900 };
};

class Editor : public juce::AudioProcessorEditor
{
public:
    explicit Editor (Processor&);
    void resized() override;
    Panel panel;
};

} // namespace fd17
