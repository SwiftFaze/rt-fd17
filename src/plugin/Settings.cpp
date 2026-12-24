#include "Settings.h"

namespace fd17
{

namespace
{
constexpr int rowHeight = 38, controlHeight = 26, iconSize = 20, gap = 8, labelWidth = 230, pad = 12;
const juce::StringArray often { "Never", "Sometimes", "Always" };

struct Shelf { const char* name; std::vector<const char*> rows; };
const std::array<Shelf, 4> shelves { {
    { "MOTION", { "NODES", "WAVES", "SURGE AND SWELL", "SPIN" } },
    { "WIRES", { "WIRES IN ALL", "MELODY WIRE LENGTH" } },
    { "PITCH", { "OCTAVES AROUND THE ROOT" } },
    { "CHORDS", { "CHORDS", "BASS", "NOTES IN A CHORD", "A CHORD LASTS" } },
} };

// The shelves one under the other.
juce::Rectangle<int> shelfArea (int index, int width)
{
    int y = 0;
    for (int i = 0; i < index; ++i)
        y += (int) shelves[(size_t) i].rows.size() * rowHeight + 2 * pad + gap;
    return { 0, y, width, (int) shelves[(size_t) index].rows.size() * rowHeight + 2 * pad };
}

juce::Rectangle<int> rowArea (int shelf, int row, int width)
{
    return shelfArea (shelf, width).withTrimmedLeft (railLabelWidth + pad).withTrimmedRight (pad).withTrimmedTop (pad + row * rowHeight).withHeight (rowHeight);
}
}

//==============================================================================

SettingsPage::Range::Range (int low, int high, int gapBetween, const juce::String& what)
    : lowest (low), highest (high), apart (gapBetween),
      lowerFrom (Icon::Minus, "Less at least"), raiseFrom (Icon::Plus, "More at least"),
      lowerTo (Icon::Minus, "Less at most"), raiseTo (Icon::Plus, "More at most")
{
    setTitle (what);
    text = [] (int v) { return juce::String (v); };
    lowerFrom.onClick = [this] { change (from - 1, to); };
    raiseFrom.onClick = [this] { change (from + 1, juce::jmax (to, from + 1 + apart)); };
    lowerTo.onClick = [this] { change (juce::jmin (from, to - 1 - apart), to - 1); };
    raiseTo.onClick = [this] { change (from, to + 1); };
    for (auto* b : { &lowerFrom, &raiseFrom, &lowerTo, &raiseTo })
        addAndMakeVisible (b);
}

void SettingsPage::Range::set (RollSettings::Range r)
{
    from = r.low;
    to = r.high;
    lowerFrom.setEnabled (from > lowest);
    raiseFrom.setEnabled (from < highest - apart);
    lowerTo.setEnabled (to > lowest + apart);
    raiseTo.setEnabled (to < highest);
    repaint();
}

void SettingsPage::Range::change (int newFrom, int newTo)
{
    if (newFrom < lowest || newTo > highest)
        return;
    set ({ newFrom, newTo });
    if (onChange)
        onChange();
}

void SettingsPage::Range::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.setFont (labelFont());
    g.setColour (p.text);
    const auto between = [&] (const juce::Component& left, const juce::Component& right, const juce::String& what)
    {
        g.drawText (what, left.getRight(), 0, right.getX() - left.getRight(), getHeight(), juce::Justification::centred, false);
    };
    between (lowerFrom, raiseFrom, text (from));
    between (lowerTo, raiseTo, text (to));
    g.setColour (p.dim);
    between (raiseFrom, lowerTo, "TO");
}

void SettingsPage::Range::resized()
{
    auto r = getLocalBounds().withSizeKeepingCentre (getWidth(), iconSize);
    for (const auto& [button, skip] : { std::pair { &lowerFrom, 36 }, std::pair { &raiseFrom, 40 }, std::pair { &lowerTo, 36 }, std::pair { &raiseTo, 0 } })
    {
        button->setBounds (r.removeFromLeft (iconSize));
        r.removeFromLeft (skip);
    }
}

//==============================================================================

SettingsPage::SettingsPage (Processor& p)
    : processor (p),
      nodes (1, maxNodes, 0, "Nodes"), wires (1, maxWires, 0, "Wires"),
      octaves (-octavesEitherWay, octavesEitherWay, 1, "Octaves"), voices (fewestVoices, mostVoices, 0, "Notes in a chord"),
      waves { OutlineButton ("Sine", "Random may use a sine"), OutlineButton ("Tri", "Random may use a triangle"), OutlineButton ("Rand", "Random may use a random path") },
      lasts { OutlineButton (chordLengthText (0), "Chords may last half a bar"), OutlineButton (chordLengthText (1), "Chords may last a bar"),
              OutlineButton (chordLengthText (2), "Chords may last two bars"), OutlineButton (chordLengthText (3), "Chords may last four bars") },
      bend ({ "Less", "Normal", "More" }, "Surge and Swell"), spin (often, "Spin"), wireLength ({ "Short", "Mixed", "Long" }, "Wire length"),
      chords (often, "Chords"), bass (often, "Bass"), defaults ("Defaults", "Put Random back as it came")
{
    setWantsKeyboardFocus (true);
    nodes.setTooltip ("How many nodes Random uses");
    wires.setTooltip ("How many wires Random makes");
    octaves.setTooltip ("How far the node pitches reach");
    voices.setTooltip ("How many notes its chords have");
    bend.setTooltip ("How uneven Random makes the motion");
    spin.setTooltip ("How often Random spins the field");
    wireLength.setTooltip ("How long its melody wires are");
    chords.setTooltip ("How often there's a chord wire");
    bass.setTooltip ("How often there's a bass wire");
    octaves.text = [] (int v) { return (v > 0 ? "+" : "") + juce::String (v); };
    for (auto* r : { &nodes, &wires, &octaves, &voices })
    {
        r->onChange = [this] { save(); };
        addAndMakeVisible (r);
    }
    for (auto* s : { &bend, &spin, &wireLength, &chords, &bass })
    {
        s->onPick = [this, s] (int i)
        {
            s->setSelected (i);
            save();
        };
        addAndMakeVisible (s);
    }
    const auto choices = [this] (auto& all)
    {
        for (auto& b : all)
        {
            b.setClickingTogglesState (true);
            b.onClick = [this, &all, &b]
            {
                if (std::none_of (all.begin(), all.end(), [] (const auto& x) { return x.getToggleState(); }))
                    b.setToggleState (true, juce::dontSendNotification); // it has to use one
                save();
            };
            addAndMakeVisible (b);
        }
    };
    choices (waves);
    choices (lasts);
    defaults.onClick = [this]
    {
        processor.setRollSettings ({});
        show();
    };
    addAndMakeVisible (defaults);
}

void SettingsPage::show()
{
    const auto s = processor.rollSettings();
    nodes.set (s.nodes);
    wires.set (s.wires);
    octaves.set (s.octaves);
    voices.set (s.voices);
    for (size_t i = 0; i < waves.size(); ++i)
        waves[i].setToggleState (s.waves[i], juce::dontSendNotification);
    for (size_t i = 0; i < lasts.size(); ++i)
        lasts[i].setToggleState (s.lasts[i], juce::dontSendNotification);
    bend.setSelected (s.bend);
    spin.setSelected ((int) s.spin);
    wireLength.setSelected (s.wireLength);
    chords.setSelected ((int) s.chords);
    bass.setSelected ((int) s.bass);
    setVisible (true);
    toFront (true);
}

void SettingsPage::save()
{
    RollSettings s;
    s.nodes = nodes.get();
    s.wires = wires.get();
    s.octaves = octaves.get();
    s.voices = voices.get();
    for (size_t i = 0; i < waves.size(); ++i)
        s.waves[i] = waves[i].getToggleState();
    for (size_t i = 0; i < lasts.size(); ++i)
        s.lasts[i] = lasts[i].getToggleState();
    s.bend = bend.getSelected();
    s.spin = (Often) spin.getSelected();
    s.wireLength = wireLength.getSelected();
    s.chords = (Often) chords.getSelected();
    s.bass = (Often) bass.getSelected();
    processor.setRollSettings (s);
}

bool SettingsPage::keyPressed (const juce::KeyPress& key)
{
    if (! key.isKeyCode (juce::KeyPress::escapeKey))
        return false; // R still rolls, to hear what a change does
    if (onClose)
        onClose();
    return true;
}

void SettingsPage::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.fillAll (p.ground); // over the page under it
    for (int i = 0; i < (int) shelves.size(); ++i)
    {
        const auto& shelf = shelves[(size_t) i];
        drawRail (g, p, shelfArea (i, getWidth()), shelf.name);
        g.setColour (p.dim);
        g.setFont (labelFont());
        for (int row = 0; row < (int) shelf.rows.size(); ++row)
            g.drawText (shelf.rows[(size_t) row], rowArea (i, row, getWidth()).withWidth (labelWidth + 60), juce::Justification::centredLeft, false);
    }
}

void SettingsPage::resized()
{
    const auto row = [this] (int shelf, int index)
    {
        const auto r = rowArea (shelf, index, getWidth()).withTrimmedLeft (labelWidth + 60);
        return r.withSizeKeepingCentre (r.getWidth(), controlHeight);
    };
    const auto spread = [] (auto& buttons, juce::Rectangle<int> r)
    {
        for (auto& b : buttons)
        {
            b.setBounds (r.removeFromLeft (92));
            r.removeFromLeft (gap);
        }
    };
    constexpr int range = 4 * iconSize + 2 * 36 + 40, choice = 292;
    nodes.setBounds (row (0, 0).withWidth (range));
    spread (waves, row (0, 1));
    bend.setBounds (row (0, 2).withWidth (choice));
    spin.setBounds (row (0, 3).withWidth (choice));
    wires.setBounds (row (1, 0).withWidth (range));
    wireLength.setBounds (row (1, 1).withWidth (choice));
    octaves.setBounds (row (2, 0).withWidth (range));
    chords.setBounds (row (3, 0).withWidth (choice));
    bass.setBounds (row (3, 1).withWidth (choice));
    voices.setBounds (row (3, 2).withWidth (range));
    spread (lasts, row (3, 3));
    const auto last = shelfArea ((int) shelves.size() - 1, getWidth());
    defaults.setBounds (last.getRight() - 100, last.getBottom() + gap, 100, controlHeight);
}

} // namespace fd17
