#pragma once

// The look, a sibling of RT-TOIL's: green-black or pale paper, hairlines, corner brackets,
// square corners, no shadows. Red is Random, whatever sounds, the mark on a value and the
// sight on a node. Each node has its own soft colour, used only for that node and its notes.

#include "dsp/Patch.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace fd17
{

struct Palette
{
    juce::Colour ground, raised, sunk, line, lineStrong, mid, text, dim, red, on; // on: over red or the text colour
    std::array<juce::Colour, maxNodes> node;
    static Palette dark();
    static Palette light();
};

inline const juce::Colour obiInk { 0xff0c0e0d }; // text on red, in both themes

enum class Face { Display, Text, Mono };
juce::Font font (Face, float height, float spacing = 0.0f);
inline juce::Font labelFont() { return font (Face::Mono, 12.0f, 0.033f); } // always set in capitals

enum class Icon { Dice, Locked, Unlocked, Back, Forward, Star, StarFilled, List, Reset, Cross, Gear, Plus, Minus, Turn };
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

// Lines of one colour. Direct2D is far quicker with lines than with paths.
struct Strokes
{
    void line (juce::Point<float> a, juce::Point<float> b, float thickness = 1.0f);
    void dashed (juce::Point<float> a, juce::Point<float> b, float thickness, float solid, float every);
    void corners (juce::Rectangle<float>, float size, float thickness);
    void draw (juce::Graphics&, juce::Colour) const;
    std::vector<std::pair<juce::Line<float>, float>> lines; // and how thick
};

void drawCorners (juce::Graphics&, juce::Rectangle<int>, juce::Colour, float size = 8.0f);
void drawSmall (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Colour, juce::Justification, float size = 11.0f);

// A shelf: a hairline with brackets at its corners, and its name upright at the left.
inline constexpr int shelfLabelWidth = 28; // the name's column
void drawShelf (juce::Graphics&, const Palette&, juce::Rectangle<int>, const juce::String& name);

bool prefersReducedMotion(); // Windows' own setting

} // namespace fd17
