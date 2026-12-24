#pragma once

// The look, following Starve's DESIGN.md: ink or bone paper, hairlines, square corners,
// no shadows. Red is only for the obi and for what is live or playing. Cyan is only for
// focus. Each node has its own colour, used only for that node and the notes it plays.

#include "dsp/Patch.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace fd17
{

struct Palette
{
    juce::Colour ground, raised, sunk, line, lineStrong, text, dim, faint, red, cyan, stripe;
    std::array<juce::Colour, maxNodes> node;
    static Palette dark();
    static Palette light();
};

inline const juce::Colour obiInk { 0xff0c0c12 }; // text on red, in both themes

enum class Face { Display, Text, Mono };
juce::Font font (Face, float height, float spacing = 0.0f);
inline juce::Font labelFont() { return font (Face::Mono, 11.0f, 0.06f); } // always set in capitals

enum class Icon { Dice, Locked, Unlocked, Back, Forward, Star, StarFilled, List, Reset, Cross, Gear, Plus, Minus, Turn, Up, Down };
void drawIcon (juce::Graphics&, Icon, juce::Rectangle<float>, juce::Colour);

class Look : public juce::LookAndFeel_V4
{
public:
    Look() { setPalette (Palette::dark()); }
    void setPalette (const Palette&);
    const Palette& palette() const { return current; }

    juce::Font getPopupMenuFont() override { return font (Face::Text, 15.0f); }
    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
    void drawTooltip (juce::Graphics&, const juce::String&, int width, int height) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;

private:
    Palette current;
};

const Palette& paletteOf (const juce::Component&);

// A shelf: raised, no box, its name upright at the left like the obi's, and a strong line
// along its top.
inline constexpr int railLabelWidth = 28; // the name's column
void drawRail (juce::Graphics&, const Palette&, juce::Rectangle<int>, const juce::String& name);

} // namespace fd17
