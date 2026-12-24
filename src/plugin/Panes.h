#pragma once

#include "Controls.h"
#include "Field.h"

namespace fd17
{

// A dial for something in the patch.
class PatchDial : public Dial
{
public:
    PatchDial (Processor&, const juce::String& label, double low, double high, double step, double usual,
               std::function<double (const Patch&)> get, std::function<void (Patch&, double)> set,
               std::function<juce::String (const Patch&)> text);
    void refresh (const Patch&);

private:
    std::function<double (const Patch&)> get;
};

// A dial for a host parameter.
class HostDial : public Dial
{
public:
    HostDial (Processor&, const char* parameter, const juce::String& label);
    void show (float); // what's playing, which automation may have rolled over the parameter

private:
    juce::SliderParameterAttachment attachment;
};

// One axis of the motion: wave, sync and six dials.
class LfoPane : public juce::Component
{
public:
    static constexpr int width = 420, height = 70;
    LfoPane (Processor&, const juce::String& axis, AxisLfo Patch::*which);
    void refresh (const Patch&);
    void resized() override;

private:
    AxisLfo Patch::*which;
    Segments wave;
    OutlineButton sync;
    PatchDial freq, phase, variation, amp, fm, am;
};

// A bar for each node, up or down from the root in steps of the scale, and a square under
// it that mutes the node. Dragging sideways draws across them.
class PitchBars : public juce::Component,
                  public juce::SettableTooltipClient
{
public:
    explicit PitchBars (Processor&);
    void setLitNode (int);
    int hoveredNode() const { return hovered; }
    void refresh (const Patch&, int transposedTo);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    static constexpr int muteHeight = 20, nameHeight = 14;
    int nodeAt (int x) const { return juce::jlimit (0, maxNodes - 1, x * maxNodes / juce::jmax (1, getWidth())); }
    juce::Rectangle<int> column (int node) const;
    void setFrom (const juce::MouseEvent&);

    Processor& processor;
    Patch shown;
    int hovered = -1, lit = -1, transposed = -1;
    bool drawing = false;
};

// Both ways, or one of the two, drawn as they lie on the picked rail.
class DirectionPicker : public juce::Component,
                        public juce::SettableTooltipClient
{
public:
    DirectionPicker();
    void show (const Wire*);
    std::function<void (Direction)> onPick;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    Wire wire;
    bool any = false;
};

// The progression: a column for each chord, as high as the step of the scale it's built on.
// Dragging sideways draws across them. The one playing is lit. When the nodes choose the
// chords, the one playing and the node that chose it.
class ChordSteps : public juce::Component,
                   public juce::SettableTooltipClient
{
public:
    explicit ChordSteps (Processor&);
    void refresh (const Patch&, int root, bool playing);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { setFrom (e); }
    void mouseDrag (const juce::MouseEvent& e) override { setFrom (e); }

private:
    static constexpr int nameHeight = 16;
    void setFrom (const juce::MouseEvent&);
    Processor& processor;
    Patch shown;
    int rootShown = 60, lit = -1, degree = -1, node = 0;
};

// CHORDS in one line, while it's folded.
class ChordLine : public juce::Button
{
public:
    ChordLine();
    void refresh (const Patch&, int root);
    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    juce::String text;
};

// The chords and the bass, and what the melody makes of them.
class ChordPane : public juce::Component
{
public:
    explicit ChordPane (Processor&);
    void refresh (const Patch&, int root, bool playing);
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    ChordSteps steps;
    PatchDial count, lasts, voices, chordStrikes, chordHold, bassStrikes, bassHold, lift, follow;
    Segments source, spread;
    bool hasChord = true, hasBass = true;
};

// All eight rails, as what they play. A click picks one, or adds one in an empty place.
class RailCells : public juce::Component,
                  public juce::SettableTooltipClient
{
public:
    RailCells (Processor&, Field&);
    void refresh (const Patch&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::Rectangle<int> cell (int index) const { return { index * (getWidth() + 5) / maxWires, 0, (getWidth() + 5) / maxWires - 5, getHeight() }; }
    Processor& processor;
    Field& field;
    Patch shown;
};

// The rails, and the picked one.
class WirePane : public juce::Component
{
public:
    static constexpr int height = 174;
    WirePane (Processor&, Field&);
    void refresh (const Patch&);
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    PatchDial makeDial (const juce::String& label, double low, double high, double step, double usual,
                        std::function<double (const Wire&)>, std::function<void (Wire&, double)>, std::function<juce::String (const Wire&)>);
    Processor& processor;
    Field& field;
    RailCells cells;
    PatchDial pitch, width, chance, stretch;
    DirectionPicker direction;
    Segments part;
    IconButton turn, remove;
    juce::String title;
};

} // namespace fd17
