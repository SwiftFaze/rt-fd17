#pragma once

#include "Controls.h"
#include "Processor.h"

namespace fd17
{

// The settings page, over everything between the head and the history: how Random builds a
// sound. Every change is saved at once. The gear opens and closes it, or Escape.
class SettingsPage : public juce::Component
{
public:
    explicit SettingsPage (Processor&);

    void show();                   // reads the settings as they are now
    void refresh();                // the locks
    std::function<void()> onClose; // Escape

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    // "- 2 +  TO  - 5 +": a range of whole numbers, low never above high.
    class Range : public juce::Component,
                  public juce::SettableTooltipClient
    {
    public:
        Range (int lowest, int highest, int apart, const juce::String& what);
        void set (RollSettings::Range);
        RollSettings::Range get() const { return { from, to }; }
        std::function<void()> onChange;
        std::function<juce::String (int)> text;

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        void change (int newFrom, int newTo);
        const int lowest, highest, apart;
        int from = 0, to = 0;
        IconButton lowerFrom, raiseFrom, lowerTo, raiseTo;
    };

    // One thing in the plugin, lit while Random changes it.
    struct Change
    {
        Change (Section s, int i, const juce::String& name) : section (s), item (i), button (name) {}
        Section section;
        int item; // or -1 for the scale and the root, which go by their locks
        OutlineButton button;
    };
    void save();

    Processor& processor;
    Range nodes, wires, octaves, voices;
    std::array<OutlineButton, 3> waves;
    std::array<OutlineButton, chordBeats.size()> lasts;
    Segments bend, spin, bunches, wireLength, chords, bass, source;
    std::vector<std::unique_ptr<Change>> changes;
    OutlineButton defaults;
};

} // namespace fd17
