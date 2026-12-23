#pragma once

#include "Processor.h"

namespace fd17
{

// Step 1's throwaway window.
class Editor : public juce::AudioProcessorEditor,
               public juce::DragAndDropContainer,
               private juce::Timer
{
public:
    explicit Editor (Processor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct DragTile : juce::Component
    {
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override { started = false; }
        void mouseDrag (const juce::MouseEvent&) override;
        bool started = false;
    };

    void timerCallback() override;

    Processor& processor;
    juce::ToggleButton run { "Run while Live is stopped" }, alternate { "Alternate channels 1 and 2" };
    juce::AudioProcessorValueTreeState::ButtonAttachment runAttachment, alternateAttachment;
    juce::Label status;
    DragTile tile;
};

} // namespace fd17
