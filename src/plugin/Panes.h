#pragma once

#include "Controls.h"
#include "Field.h"

namespace fd17
{

// One axis of the motion on one line: its wave, sync and six values.
class LfoRow : public juce::Component
{
public:
    static constexpr int width = 702, height = 24, cellsLeft = 238, cellWide = 74, cellStep = 78;
    LfoRow (Processor&, const juce::String& axis, AxisLfo Patch::*which);
    void refresh (const Patch&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::String name;
    AxisLfo Patch::*which;
    Segments wave;
    OutlineButton sync;
    PatchCell freq, phase, variation, amp, fm, am;
};

// The scale, the root and every node on a line of its own: a number that mutes it, its note,
// which locks on to it, and its pitch, up or down from the root in steps of the scale.
class PitchList : public juce::Component,
                  public juce::SettableTooltipClient
{
public:
    PitchList (Processor&, Field&);
    void refresh (const Patch&, int transposedTo);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { drawing = -1; }
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    OutlineButton scale, root;

private:
    static constexpr int left = shelfLabelWidth, rowsTop = 72, barLeft = left + 66;
    static constexpr float rowHigh = 36.5f;
    int nodeAt (int y) const { return juce::jlimit (0, maxNodes - 1, (int) ((float) (y - rowsTop) / rowHigh)); }
    juce::Rectangle<float> bar() const { return { (float) barLeft, (float) rowsTop, (float) (getWidth() - barLeft - 10), rowHigh * maxNodes }; }
    void setFrom (const juce::MouseEvent&);

    Processor& processor;
    Field& field;
    IconButton scaleLock, rootLock;
    SectionButtons section;
    HostCell transpose;
    Patch shown;
    int transposed = -1, target = -1, sounding = 0, drawing = -1; // sounding: a bit for each node
};

// Both ways, or one of the two, drawn as they lie on the picked rail.
class DirectionPicker : public juce::Component,
                        public juce::SettableTooltipClient
{
public:
    DirectionPicker();
    void show (const Wire&);
    std::function<void (Direction)> onPick;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    Wire wire;
};

// The box of whatever is picked, docked in the field: a close-up on top, its controls below.
class DockedBox : public juce::Component
{
public:
    explicit DockedBox (Field&);
    void resized() override;

protected:
    static juce::Rectangle<int> closeUp() { return { 8, 30, Field::boxWidth - 16, 106 }; }
    void paintFrame (juce::Graphics&, const juce::String& title, const juce::Colour* own) const;
    Field& field;
    IconButton close;
};

class NodeBox : public DockedBox
{
public:
    NodeBox (Processor&, Field&);
    void refresh (const Patch&, const NoteControls&, int transposedTo);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void step (int by); // to the node before or after, and round
    Processor& processor;
    Patch shown;
    int transposed = -1;
    IconButton before, after;
    Cell pitch;
    OutlineButton mute;
    SectionButtons section;
    HostDial grid, pull, length, bySpeed;
    RangeBar velocity;
    juce::ParameterAttachment velocityMin, velocityMax;
};

class RailBox : public DockedBox
{
public:
    RailBox (Processor&, Field&);
    void refresh (const Patch&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    InPatch onRail (double low, double high, double step, double usual,
                    std::function<double (const Wire&)>, std::function<void (Wire&, double)>, std::function<juce::String (const Wire&)>);
    void change (const std::function<void (Wire&)>&);
    Processor& processor;
    SectionButtons section;
    IconButton turn;
    Segments part;
    PatchDial pitch, width, chance, stretch;
    DirectionPicker direction;
    OutlineButton remove;
    juce::String title;
};

// The chords themselves: the steps of the progression, each dragged up and down, or the last
// few the nodes chose. The one playing has a red line that runs along it.
class ChordBoxes : public juce::Component,
                   public juce::SettableTooltipClient
{
public:
    explicit ChordBoxes (Processor&);
    void refresh (const Patch&, int root);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    static constexpr int kept = 4;
    int count() const { return shown.harmony.fromNodes ? kept : shown.harmony.count; }
    void paintChord (juce::Graphics&, juce::Rectangle<float>, int degree, const juce::String& under, bool isNow) const;
    Processor& processor;
    Patch shown;
    int rootShown = 60;
    std::array<int, kept> chosen { -1, -1, -1, -1 }; // by the nodes, newest last
    int64_t chosenAt = 0;
    double beat = 0.0;
    bool playing = false;
    int held = -1, heldDegree = 0;
};

// Where the chords come from, the chords, and how each part plays them.
class ChordPane : public juce::Component
{
public:
    explicit ChordPane (Processor&);
    void refresh (const Patch&, int root);
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    static constexpr int partsLeft = 670, rowStep = 28;
    Segments source;
    PatchCell lasts, count;
    ChordBoxes boxes;
    PatchCell chordStrikes, chordHold, voices, bassStrikes, bassHold, lift, follow;
    OutlineButton open;
    std::array<bool, 3> plays {}; // chord, bass, melody
};

} // namespace fd17
