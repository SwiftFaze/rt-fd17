#pragma once

#include "Parameters.h"
#include "dsp/Engine.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace fd17
{

class Processor : public juce::AudioProcessor
{
public:
    Processor();

    //== The sound. Message thread.
    Patch shownPatch() const;
    void edit (const std::function<void (Patch&)>&); // a change by hand

    //== For the window
    struct Shown // written by the audio thread after each block
    {
        std::array<std::atomic<float>, maxNodes> x {}, y {};
        std::atomic<bool> active { false };
        std::atomic<int> transposedTo { -1 };
    };
    const Shown& display() const { return shown; }
    int takeHits (Hit* into, int most); // the plucks since last time. One reader: the field
    bool isSwitchedOff() const { return hostBypassed.load() || released.load(); }

    juce::AudioProcessorValueTreeState& parameters() { return state; }

    //== AudioProcessor
    void prepareToPlay (double, int) override;
    void releaseResources() override { released = true; }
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

private:
    void apply (const Patch&, bool newSound);

    // Audio thread.
    void takeIncoming();
    Settings readSettings() const;
    Transport readTransport() const;
    void send (juce::MidiBuffer&);
    void publish();

    juce::AudioProcessorValueTreeState state;
    std::atomic<float>*run, *transpose, *speed, *quantize, *strength, *length, *motion, *velocityMin, *velocityMax;

    mutable juce::SpinLock editedLock;
    Patch edited = startingPatch();

    struct Incoming
    {
        Patch patch;
        bool newSound = false, waiting = false;
    };
    juce::SpinLock incomingLock;
    Incoming incoming;

    // Audio thread only.
    Engine engine;
    Patch held = startingPatch();
    std::array<NoteIn, 256> notesIn;

    Shown shown;
    juce::AbstractFifo hitQueue { 512 };
    std::array<Hit, 512> hits;
    std::atomic<bool> hostBypassed { false }, released { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Processor)
};

} // namespace fd17
