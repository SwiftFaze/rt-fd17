#pragma once

#include "dsp/TestPattern.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace fd17
{

class Processor : public juce::AudioProcessor
{
public:
    Processor();

    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "RT-FD17"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState state;

    // For the window.
    std::atomic<int> lastNote { -1 }; // received
    std::atomic<double> beat { 0.0 };
    std::atomic<bool> songPlaying { false };

private:
    std::atomic<float>* run = nullptr;
    std::atomic<float>* alternate = nullptr;
    TestPattern pattern; // keeps a note it still owes an end, even across being switched off
    juce::MidiBuffer out;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Processor)
};

// One bar of C3 sixteenths as a .mid in the temp folder, to drag into Live.
juce::File writeTestClip();

} // namespace fd17
