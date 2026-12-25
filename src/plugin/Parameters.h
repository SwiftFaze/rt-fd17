#pragma once

#include "dsp/Roll.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace fd17
{

// Never change these: Live saves automation under them.
namespace id
{
inline constexpr auto random = "random", run = "run", transpose = "transpose", speed = "speed", free = "free";
inline constexpr auto quantize = "quantize", strength = "strength", length = "length", motion = "motion";
inline constexpr auto velocityMin = "vel_min", velocityMax = "vel_max";
}

inline constexpr std::array<double, 8> gridBeats { 0.0, 1.0, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
inline constexpr std::array<double, 11> lengthBeats { 0.0625, 0.125, 0.1875, 0.25, 0.375, 0.5, 0.75, 1.0, 1.5, 2.0, 4.0 };

inline constexpr std::array<const char*, numNoteControls> noteIds { id::quantize, id::strength, id::length, id::motion, id::velocityMin, id::velocityMax, id::speed, id::transpose }; // by NoteControl

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

juce::String catalogueNumber (int number); // "FD 0427", or "FD ----" for one never rolled
juce::String noteName (int note);          // "C3" for 60, as Live has it

// What a knob position means.
juce::String freqText (const AxisLfo&);
juce::String phaseText (float);
juce::String variationText (float);
juce::String percentText (float);
juce::String semitoneText (int);
juce::String stretchText (float);
juce::String widthText (float); // of a rail, against the field
juce::String railName (const Wire&, bool brief); // what it plays: "+7", "BASS", or in full "BASS +7"
juce::String spinText (int);
juce::String chordLengthText (int lasts);
juce::String chordName (const Patch&, int degree, int root); // the note it's built on, like "D#"

std::unique_ptr<juce::XmlElement> toXml (const RollSettings&);
RollSettings rollSettingsFromXml (const juce::XmlElement*); // the usual ones for none

std::unique_ptr<juce::XmlElement> toXml (const Patch&);
Patch patchFromXml (const juce::XmlElement&); // anything out of range is brought back into it
inline constexpr int patchFormat = 1;

// What Random makes, Back returns to and a favourite keeps.
struct Sound
{
    Patch patch;
    NoteControls notes;
    bool hasNotes = true; // favourites from before Random rolled NOTES have none
    bool free = false, run = false;
    bool hasPlay = true;  // nor, from before favourites kept everything, Speed, Transpose, Free and Run

    // Free and Run are how it's played, and don't make it another sound.
    bool operator== (const Sound& o) const
    {
        if (! (patch == o.patch))
            return false;
        auto theirs = o.notes;
        if (! hasPlay || ! o.hasPlay)
            for (const auto c : { NoteControl::Speed, NoteControl::Transpose })
                theirs[c] = notes[c];
        return ! hasNotes || ! o.hasNotes || notes == theirs;
    }
};
std::unique_ptr<juce::XmlElement> toXml (const Sound&); // a patch with its notes inside
Sound soundFromXml (const juce::XmlElement&);

} // namespace fd17
