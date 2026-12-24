#include "Settings.h"

namespace fd17
{

namespace
{
constexpr int rowHeight = 34, controlHeight = 24, iconSize = 20, gap = 8, labelWidth = 200, pad = 8, headerHeight = 26;
constexpr int changesLeft = 690, across = 4; // where the list of what Random changes starts
const juce::StringArray often { "Never", "Sometimes", "Always" };

struct Shelf
{
    const char* name;
    Section section;
    std::vector<const char*> rows;
    std::vector<std::pair<const char*, Item>> items;
};
const std::array<Shelf, 5> shelves { {
    { "MOTION", Section::Motion, { "NODES", "NODES IN BUNCHES", "WAVES", "SURGE AND SWELL", "SPIN" },
      { { "Wave", Item::Wave }, { "Freq", Item::Freq }, { "Phase", Item::Phase }, { "Vary", Item::Vary }, { "Amp", Item::Amp }, { "Surge", Item::Surge }, { "Swell", Item::Swell },
        { "Spin", Item::Spin }, { "Nodes", Item::NodeCount }, { "Bunch", Item::Bunch }, { "Solo", Item::Solo }, { "Loose", Item::Loose } } },
    { "RAILS", Section::Wires, { "RAILS IN ALL", "MELODY RAIL WIDTH" },
      { { "Number", Item::WireCount }, { "Place", Item::Place }, { "Part", Item::Parts }, { "Pitch", Item::WirePitch }, { "Chance", Item::Chance }, { "Length", Item::WireLength }, { "Direction", Item::WireDirection }, { "Width", Item::RailWidth } } },
    { "PITCH", Section::Pitch, { "OCTAVES ROUND THE ROOT" }, { { "Pitches", Item::NodePitch }, { "Mutes", Item::Mutes } } },
    { "NOTES", Section::Notes, { "" },
      { { "Quantize", Item::Quantize }, { "Strength", Item::Strength }, { "Length", Item::Length }, { "Motion", Item::Motion }, { "Vel min", Item::VelocityMin }, { "Vel max", Item::VelocityMax } } },
    { "CHORDS", Section::Chords, { "CHORD RAIL", "BASS RAIL", "CHORDS COME FROM", "NOTES IN A CHORD", "A CHORD LASTS" },
      { { "Source", Item::Source }, { "Steps", Item::Progression }, { "Chords", Item::ChordCount }, { "Lasts", Item::Lasts }, { "Notes", Item::Voices }, { "Spread", Item::Spread },
        { "Strikes", Item::ChordStrikes }, { "Hold", Item::ChordHold }, { "Bass strikes", Item::BassStrikes }, { "Bass hold", Item::BassHold }, { "Lift", Item::Lift }, { "Follow", Item::Follow } } },
} };
constexpr int notesShelf = 3;

// The shelves one under the other.
juce::Rectangle<int> shelfArea (int index, int width)
{
    int y = headerHeight;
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
      nodes (1, maxNodes, 0, "Nodes"), wires (1, maxWires, 0, "Rails"),
      octaves (-octavesEitherWay, octavesEitherWay, 1, "Octaves"), voices (fewestVoices, mostVoices, 0, "Notes in a chord"),
      waves { OutlineButton ("Sine", "Random may use a sine"), OutlineButton ("Tri", "Random may use a triangle"), OutlineButton ("Rand", "Random may use a random path") },
      lasts { OutlineButton (chordLengthText (0), "Chords may last half a bar"), OutlineButton (chordLengthText (1), "Chords may last a bar"),
              OutlineButton (chordLengthText (2), "Chords may last two bars"), OutlineButton (chordLengthText (3), "Chords may last four bars") },
      bend ({ "Less", "Normal", "More" }, "Surge and Swell"), spin (often, "Spin"), bunches (often, "Bunches"), railWidth ({ "Narrow", "Mixed", "Wide" }, "Rail width"),
      chords (often, "Chords"), bass (often, "Bass"), source ({ "Nodes", "Either", "Steps" }, "Chords come from"), defaults ("Defaults", "Put Random back as it came")
{
    setWantsKeyboardFocus (true);
    nodes.setTooltip ("How many nodes Random uses");
    wires.setTooltip ("How many rails Random makes");
    octaves.setTooltip ("How far the node pitches reach");
    voices.setTooltip ("How many notes its chords have");
    bend.setTooltip ("How uneven Random makes the motion");
    spin.setTooltip ("How often Random spins the field");
    railWidth.setTooltip ("Wide rails hold notes longer");
    bunches.setTooltip ("How often nodes travel in chords");
    source.setTooltip ("The nodes' pitches, or a progression");
    chords.setTooltip ("How often there's a chord rail");
    bass.setTooltip ("How often there's a bass rail");
    octaves.text = [] (int v) { return (v > 0 ? "+" : "") + juce::String (v); };
    for (auto* r : { &nodes, &wires, &octaves, &voices })
    {
        r->onChange = [this] { save(); };
        addAndMakeVisible (r);
    }
    for (auto* s : { &bend, &spin, &bunches, &railWidth, &chords, &bass, &source })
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
    for (const auto& shelf : shelves)
    {
        const auto add = [&] (Section section, int item, const juce::String& name)
        {
            auto& b = changes.emplace_back (std::make_unique<Change> (section, item, name))->button;
            b.setClickingTogglesState (true);
            b.onClick = [this, section, item, &b]
            {
                if (item < 0)
                    processor.setLocked (section, ! b.getToggleState());
                else
                    save();
            };
            addAndMakeVisible (b);
        };
        for (const auto& [name, item] : shelf.items)
            add (shelf.section, (int) item, name);
        if (shelf.section == Section::Pitch)
        {
            add (Section::Scale, -1, "Scale");
            add (Section::Root, -1, "Root");
        }
    }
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
    railWidth.setSelected (s.railWidth);
    chords.setSelected ((int) s.chords);
    bass.setSelected ((int) s.bass);
    bunches.setSelected ((int) s.bunches);
    source.setSelected (s.source);
    for (auto& c : changes)
        if (c->item >= 0)
            c->button.setToggleState (s.changes[(size_t) c->item], juce::dontSendNotification);
    setVisible (true);
    refresh();
    toFront (true);
}

void SettingsPage::refresh()
{
    if (! isVisible())
        return;
    const auto locks = processor.locks();
    for (auto& c : changes)
    {
        const auto locked = locks[c->section];
        if (c->item < 0)
            c->button.setToggleState (! locked, juce::dontSendNotification);
        else
            c->button.setAlpha (locked ? 0.4f : 1.0f); // its whole section is
        c->button.setTooltip (c->item >= 0 && locked ? "Its section is locked" : c->button.getToggleState() ? "Random changes this" : "Random leaves this alone");
    }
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
    s.railWidth = railWidth.getSelected();
    s.chords = (Often) chords.getSelected();
    s.bass = (Often) bass.getSelected();
    s.bunches = (Often) bunches.getSelected();
    s.source = source.getSelected();
    for (const auto& c : changes)
        if (c->item >= 0)
            s.changes[(size_t) c->item] = c->button.getToggleState();
    processor.setRollSettings (s);
    refresh();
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
    g.setColour (p.text);
    g.setFont (labelFont());
    const auto left = railLabelWidth + pad;
    g.drawText ("HOW RANDOM WORKS", left, 0, 400, headerHeight, juce::Justification::centredLeft, false);
    g.drawText ("LIT: RANDOM CHANGES IT. CLICK TO SWITCH", changesLeft, 0, getWidth() - changesLeft, headerHeight, juce::Justification::centredLeft, false);
    g.setColour (p.dim);
    const auto last = shelfArea ((int) shelves.size() - 1, getWidth());
    g.drawText ("RANDOM NEVER CHANGES: SYNC, TRANSPOSE, SPEED, FREE, RUN, FEWEST, MOST, NOW/BEAT/BAR", left, last.getBottom() + gap, getWidth() - 140, controlHeight, juce::Justification::centredLeft, false);
    for (int i = 0; i < (int) shelves.size(); ++i)
    {
        const auto& shelf = shelves[(size_t) i];
        drawRail (g, p, shelfArea (i, getWidth()), shelf.name);
        g.setColour (p.dim);
        g.setFont (labelFont());
        for (int row = 0; row < (int) shelf.rows.size(); ++row)
            g.drawText (shelf.rows[(size_t) row], rowArea (i, row, getWidth()).withWidth (labelWidth), juce::Justification::centredLeft, false);
    }
}

void SettingsPage::resized()
{
    const auto row = [this] (int shelf, int index)
    {
        const auto r = rowArea (shelf, index, getWidth()).withTrimmedLeft (labelWidth);
        return r.withSizeKeepingCentre (r.getWidth(), controlHeight);
    };
    const auto spread = [] (auto& buttons, juce::Rectangle<int> r)
    {
        for (auto& b : buttons)
        {
            b.setBounds (r.removeFromLeft (84));
            r.removeFromLeft (gap);
        }
    };
    constexpr int range = 4 * iconSize + 2 * 36 + 40, choice = 292;
    nodes.setBounds (row (0, 0).withWidth (range));
    bunches.setBounds (row (0, 1).withWidth (choice));
    spread (waves, row (0, 2));
    bend.setBounds (row (0, 3).withWidth (choice));
    spin.setBounds (row (0, 4).withWidth (choice));
    wires.setBounds (row (1, 0).withWidth (range));
    railWidth.setBounds (row (1, 1).withWidth (choice));
    octaves.setBounds (row (2, 0).withWidth (range));
    chords.setBounds (row (4, 0).withWidth (choice));
    bass.setBounds (row (4, 1).withWidth (choice));
    voices.setBounds (row (4, 3).withWidth (range));
    spread (lasts, row (4, 4));
    source.setBounds (row (4, 2).withWidth (choice));

    // What Random changes, in columns that line up from shelf to shelf. NOTES has nothing
    // beside it, so there they start further left.
    const auto column = (getWidth() - pad - changesLeft + gap) / across;
    for (int i = 0; i < (int) shelves.size(); ++i)
    {
        int n = i == notesShelf ? -2 : 0;
        for (auto& c : changes)
            if (c->section == shelves[(size_t) i].section || (c->item < 0 && shelves[(size_t) i].section == Section::Pitch))
            {
                const auto line = juce::jmax (0, n) / across, place = n < 0 ? n : n % across;
                const auto r = rowArea (i, line, getWidth());
                c->button.setBounds (changesLeft + place * column, r.getY() + (rowHeight - controlHeight) / 2, column - gap, controlHeight);
                ++n;
            }
    }
    const auto last = shelfArea ((int) shelves.size() - 1, getWidth());
    defaults.setBounds (last.getRight() - 100, last.getBottom() + gap, 100, controlHeight);
}

} // namespace fd17
