#pragma once

#include "Processor.h"
#include "Style.h"
#include "dsp/WireEdit.h"

namespace fd17
{

// The field: nodes with their trails, the ribbon through them, and the wires. Double-click
// adds a wire, dragging moves one or its ends, Delete removes the picked one.
class Field : public juce::Component,
              public juce::SettableTooltipClient
{
public:
    explicit Field (Processor&);

    int picked() const { return pickedWire; }
    void pick (int wire);
    void removePicked();
    void setLitNode (int); // its slider is under the mouse; -1 for none
    int hoveredNode() const { return nodeUnder; }
    void advance (double seconds); // one frame: takes the nodes' places and the plucks
    void setGrow (float g) { grow = g; } // after a roll, wires draw in from their thin ends, 0 to 1
    std::function<void()> onPick;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    juce::Point<float> toScreen (float x, float y) const;
    juce::Point<float> toField (juce::Point<float>) const;

private:
    static constexpr int trailLength = 40;
    static constexpr float inset = 14.0f, reach = 9.0f;
    float scaleX() const { return ((float) getWidth() - 2.0f * inset) * 0.5f; }
    float scaleY() const { return ((float) getHeight() - 2.0f * inset) * 0.5f; }
    void paintWire (juce::Graphics&, const Palette&, const Wire&, int index);
    void paintNodes (juce::Graphics&, const Palette&, const Patch&);

    Processor& processor;
    Patch drawn; // what's on screen: a roll shows when it lands
    float grow = 1.0f;
    int pickedWire = -1;
    Grab hovered, held;
    juce::Point<float> heldFrom;
    Wire heldWire; // as it was when picked up
    int litNode = -1, nodeUnder = -1;

    std::array<std::array<juce::Point<float>, trailLength>, maxNodes> trails; // field units, newest at head
    int head = 0, filled = 0;
    struct Flash { float left = 0.0f; int node = 0; }; // 1 down to 0
    std::array<Flash, maxWires> flashes;
    std::array<float, maxNodes> nodeFlashes {};

    juce::VBlankAttachment frames;
    double lastFrame = 0.0;
};

} // namespace fd17
