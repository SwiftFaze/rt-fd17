#pragma once

#include "dsp/Patch.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace fd17
{

// Never change these: Live saves automation under them.
namespace id
{
inline constexpr auto random = "random", run = "run", transpose = "transpose", speed = "speed";
inline constexpr auto quantize = "quantize", strength = "strength", length = "length", motion = "motion";
inline constexpr auto velocityMin = "vel_min", velocityMax = "vel_max";
}

inline constexpr std::array<double, 8> gridBeats { 0.0, 1.0, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
inline constexpr std::array<double, 11> lengthBeats { 0.0625, 0.125, 0.1875, 0.25, 0.375, 0.5, 0.75, 1.0, 1.5, 2.0, 4.0 };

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

std::unique_ptr<juce::XmlElement> toXml (const Patch&);
Patch patchFromXml (const juce::XmlElement&); // anything out of range is brought back into it
inline constexpr int patchFormat = 1;

} // namespace fd17
