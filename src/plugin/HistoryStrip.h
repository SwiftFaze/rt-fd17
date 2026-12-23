#pragma once

#include "Processor.h"
#include "Style.h"

namespace fd17
{

// A piano roll of the last ten minutes. It follows what's playing until it's scrolled or
// something is selected. Drag to select whole bars, drag the selection out to Live.
class HistoryStrip : public juce::Component,
                     public juce::SettableTooltipClient
{
public:
    explicit HistoryStrip (Processor&);
    void refresh();

    bool hasSelection() const { return selection.length() > 0.0; }
    Span toDrag() const; // the selection, or else the last four bars
    void dragOut();
    void select (Span s);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    double beatAt (float x) const { return viewStart + (double) x / juce::jmax (1, getWidth()) * viewLength; }
    float xOf (double beat) const { return (float) ((beat - viewStart) / viewLength * getWidth()); }
    void follow();

    Processor& processor;
    double viewStart = 0.0, viewLength = 32.0;
    bool following = true;
    Span selection;
    double grabbed = 0.0, shownNow = -1.0;
    size_t shownNotes = 0;
    bool selecting = false, onSelection = false, draggingOut = false;
};

// A box to drag from.
class DragTile : public juce::Component,
                 public juce::SettableTooltipClient
{
public:
    explicit DragTile (HistoryStrip&);
    void refresh();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { started = false; }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    HistoryStrip& strip;
    juce::String text;
    bool started = false;
};

} // namespace fd17
