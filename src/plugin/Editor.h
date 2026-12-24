#pragma once

#include "HistoryStrip.h"
#include "Panes.h"
#include "Settings.h"

namespace fd17
{

// The red spine down the left side. All of it is the Random button. Held down it turns
// ink with red letters. After a roll, RANDOM spins like a slot reel and its letters land
// one by one, from R to M.
class Obi : public juce::Button
{
public:
    Obi();
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void setRoll (double elapsedMs); // since the roll; past the end, at rest
    std::function<void()> onEnter;

private:
    double roll = 1.0e9;
};

// The caution chevrons at its foot, which switch between dark and light. They crawl
// while the mouse is over them.
class Chevrons : public juce::Button,
                 private juce::Timer
{
public:
    Chevrons();
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void crawl() { startTimerHz (60); }   // the obi is under the mouse: crawl with it
    std::function<bool()> crawlWhile;    // and keep crawling while this says so

private:
    void timerCallback() override;
    float offset = 0.0f, speed = 0.0f;
};

// How few and how many notes a bar Random aims for.
class DensityDial : public Dial
{
public:
    DensityDial (Processor&, bool most);
    void refresh();

private:
    Processor& processor;
    const bool most;
};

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
    void showChords (bool); // the whole shelf, or one line of it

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

    // A section's dice and lock.
    struct SectionButtons
    {
        SectionButtons (const juce::String& what);
        juce::String what;
        IconButton dice, lock;
    };
    std::array<SectionButtons, numDice> sections { SectionButtons { "motion" }, SectionButtons { "rails" }, SectionButtons { "pitches" }, SectionButtons { "notes" }, SectionButtons { "chords" } };
    void showFavourites();
    void showScales();
    void showRoots();

    Processor& processor;
    Look look;
    juce::Image texture;
    Sound shown;
    bool shownIsFavourite = false;

    Obi obi;
    Chevrons chevrons;
    IconButton back, forward, star, list, reset, gear;
    HostDial transpose, speed;
    OutlineButton run, free;
    juce::ButtonParameterAttachment runAttachment, freeAttachment;

    OutlineButton scale, root;
    IconButton scaleLock, rootLock;
    void showLock (IconButton&, Section, const juce::String& what);
    PitchBars pitches;
    WirePane wire;
    HostDial quantize, strength, length, motion, velocityMin, velocityMax;
    LfoPane x, y;
    PatchDial spin, nodes, bunch, solo, loose;
    ChordPane chords;
    ChordLine chordLine;
    IconButton fold;
    bool chordsOpen = false;
    DensityDial fewest, most;
    Segments landing;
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
