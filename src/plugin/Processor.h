#pragma once

#include "Library.h"
#include "dsp/Engine.h"
#include "dsp/History.h"
#include "dsp/Roll.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace fd17
{

// When a roll takes over from the sound before it.
enum class Landing { Now, Beat, Bar };

class Processor : public juce::AudioProcessor,
                  private juce::Timer
{
public:
    // libraryFolder is only given by tests.
    explicit Processor (juce::File libraryFolder = {});

    //== The sound. Message thread.
    Patch shownPatch() const; // what is playing now, which automation may have rolled
    void edit (const std::function<void (Patch&)>&); // a change by hand. Keeps an automated roll

    void roll();
    void rollOwn (Section); // a section's own dice
    void reset();           // back to the starting sound. Back undoes it
    void goBack() { travel (-1); }
    void goForward() { travel (1); }
    bool canGoBack() const { return cursor > 0; }
    bool canGoForward() const { return cursor + 1 < visited.size(); }
    void recall (const Patch&); // adds it to the history

    Locks locks() const;
    void setLocked (Section, bool);
    bool canRoll() const; // false when everything Random rolls is locked
    Density density() const;
    void setDensity (Density);
    Landing landing() const { return (Landing) landingWhen.load(); }
    void setLanding (Landing);
    bool isLanding() const { return waitingToLand.load() && ! isSwitchedOff(); } // a roll waits for its beat or bar

    Library library;

    //== The history. Kept up to date even with the window closed.
    template <typename Read>
    auto withHistory (Read&& read) const
    {
        const juce::ScopedLock lock (historyLock);
        return read (history);
    }
    void collectHistory(); // what the audio thread has sent since last time. Any thread but the audio one
    // Saves part of it as a .mid in the temp folder, to drag out. An empty file when nothing is in it.
    juce::File writeClip (Span) const;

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
    Patch editedPatch() const;
    void apply (const Patch&, bool newSound);
    void remember (const Patch&);
    void travel (int steps);
    void rollNotes (int number);
    void projectChanged();
    void timerCallback() override { collectHistory(); }

    // Audio thread.
    struct Song : Transport
    {
        double barStart = 0.0, barBeats = 4.0;
    };
    void takeIncoming();
    void rollFromSong (const Song&);
    void dropOverlay();
    void land (const Patch&, bool isOverlay);
    const Patch& playing() const { return overlayOn ? overlay : held; }
    int samplesToLanding (const Song&, double from, int numSamples) const;
    void run (const Song&, const Settings&, int start, int numSamples, int numIn, juce::MidiBuffer&);
    Settings readSettings() const;
    Song readSong() const;
    void send (juce::MidiBuffer&, int offset);
    void log (const HistoryItem&);
    void logEnds();
    void logBlock (const Song&, double from, int numSamples);
    void publish();

    juce::AudioProcessorValueTreeState state;
    std::atomic<float>*random, *runs, *transpose, *speed, *quantize, *strength, *length, *motion, *velocityMin, *velocityMax;

    mutable juce::SpinLock editedLock;
    Patch edited = startingPatch();

    struct Incoming
    {
        Patch patch;
        bool newSound = false, waiting = false;
    };
    juce::SpinLock incomingLock;
    Incoming incoming;

    std::atomic<int> lockBits { 0 }; // by Section
    std::atomic<int> fewestNotes { Density {}.least }, mostNotes { Density {}.most };
    std::atomic<int> landingWhen { 0 };
    std::atomic<bool> waitingToLand { false };

    // Audio thread only. held is the sound as set by hand or rolled in the window. An
    // automated roll plays over it until playback starts again.
    Engine engine;
    Patch held = startingPatch(), overlay, arriving;
    bool overlayOn = false, overlayDirty = false, arrives = false, arrivingIsOverlay = false;
    bool randomWasDown = false, wasPlaying = false;
    double lastPpq = 0.0;
    uint64_t idleRolls = 0;
    std::array<NoteIn, 256> notesIn;
    juce::MidiBuffer out;
    double clock = 0.0;       // the history's: beats, only while notes can come
    double expected = -1.0e9; // where in the song the next part should start

    juce::AbstractFifo logQueue { 8192 };
    std::vector<HistoryItem> logged = std::vector<HistoryItem> (8192); // on the heap: 200 KB
    std::atomic<double> clockShown { 0.0 }, bpmShown { 120.0 };
    juce::CriticalSection historyLock;
    History history;
    double historyBase = 0.0; // added to the audio thread's clock: a reopened project carries on from its history

    // What the audio thread rolled, for the window.
    mutable juce::SpinLock overlayLock;
    Patch overlayShown;
    std::atomic<bool> overlayIsShown { false };

    // Message thread only.
    std::vector<Patch> visited;
    size_t cursor = 0;
    juce::Random dice;

    Shown shown;
    juce::AbstractFifo hitQueue { 512 };
    std::array<Hit, 512> hits;
    std::atomic<bool> hostBypassed { false }, released { false };

    JUCE_DECLARE_WEAK_REFERENCEABLE (Processor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Processor)
};

} // namespace fd17
