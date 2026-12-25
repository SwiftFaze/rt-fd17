#pragma once

#include "HistoryStrip.h"
#include "Panes.h"
#include "Settings.h"

namespace fd17
{

// The caution stripes at the foot of the obi: the theme switch. They crawl while the mouse is over it.
class Chevrons : public juce::Button,
                 private juce::Timer
{
public:
    Chevrons();
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void crawl() { startTimerHz (60); }

private:
    void timerCallback() override;
    float offset = 0.0f, speed = 0.0f;
};

// The red spine down the left side. All of it but the stripes is the Random button. Held down it turns
// ink with red letters. After a roll, RANDOM spins like a slot reel and its letters land
// one by one, from R to M.
class Obi : public juce::Button
{
public:
    Obi();
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override;
    void setRoll (double elapsedMs); // since the roll; past the end, at rest
    std::function<void()> onStripes;

private:
    double roll = 1.0e9;
    Chevrons chevrons;
};

// Over everything that makes notes while the host has the plugin switched off. Clicks go
// through: it can still be edited.
class SwitchedOff : public juce::Component
{
public:
    SwitchedOff() { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;
};

// Everything on screen, at a fixed size. The editor scales it.
class Panel : public juce::Component,
              public juce::DragAndDropContainer,
              private juce::Timer
{
public:
    static constexpr int width = 1280, height = 908;

    explicit Panel (Processor&);
    ~Panel() override;
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void setLight (bool);
    void showRollAt (double ms); // for the host check: the roll, frozen that long after the press
    Field field;
    HistoryStrip& strip() { return history; }
    void showSettings (bool);
    void showOnlyField (bool); // it fills the window, to be looked at

private:
    void timerCallback() override { refresh(); }

    // The roll: the obi's reel, the number rolling like an odometer and the rails drawing
    // themselves in. It starts when the roll lands.
    static constexpr double rollLength = 700.0;
    void roll();
    void startRoll();
    void rollFrame();
    double sinceRoll() const;
    struct Frames : juce::Timer
    {
        std::function<void()> tick;
        void timerCallback() override { tick(); }
    };
    Frames rollFrames;
    double rollStarted = -1.0, frozenRoll = -1.0;
    bool rollQueued = false;

    void showBox(); // of what's picked in the field
    void showFavourites();
    void showScales();
    void showRoots();

    Processor& processor;
    Look look;
    Sound shown;
    bool shownIsFavourite = false;

    Obi obi;
    IconButton back, forward, star, list, reset, gear;
    OutlineButton hideUi, run, free;
    juce::ButtonParameterAttachment runAttachment, freeAttachment;

    PitchList pitches;
    NodeBox nodeBox;
    RailBox railBox;
    SectionButtons motion, harmony;
    LfoRow x, y;
    HostDial speed;
    PatchDial spin, nodes, bunch, solo, loose;
    ChordPane chords;
    HistoryStrip history;
    DragTile dragOut;

    SwitchedOff switchedOff;
    SettingsPage settingsPage;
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
