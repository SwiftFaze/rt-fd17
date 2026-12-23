#include "Editor.h"

namespace fd17
{

namespace
{
constexpr int obiWidth = 92, pad = 16, gap = 8;
constexpr int buttonSize = 28, smallButton = 20;
constexpr int headHeight = 56;
constexpr int contentLeft = obiWidth + pad, contentWidth = Panel::width - contentLeft - pad;
constexpr int columnWidth = 400, columnLeft = contentLeft + contentWidth - columnWidth;
constexpr int fieldHeight = 490;
constexpr int shelfTop = headHeight + fieldHeight + gap, shelfHeight = 118;
constexpr int motionWidth = 764;

struct Shelves
{
    juce::Rectangle<int> pitch { columnLeft, headHeight, columnWidth, 230 };
    juce::Rectangle<int> wires { columnLeft, headHeight + 238, columnWidth, 122 };
    juce::Rectangle<int> notes { columnLeft, headHeight + 368, columnWidth, 122 };
    juce::Rectangle<int> motion { contentLeft, shelfTop, motionWidth, shelfHeight };
    juce::Rectangle<int> random { contentLeft + motionWidth + gap, shelfTop, contentWidth - motionWidth - gap, shelfHeight };
};

// Right of the shelf's name, with a margin all round.
juce::Rectangle<int> inside (juce::Rectangle<int> shelf) { return shelf.withTrimmedLeft (railLabelWidth).withTrimmedRight (8).reduced (0, 10); }
}

void SwitchedOff::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.fillAll (p.ground.withAlpha (0.72f));
    g.setColour (p.text);
    g.setFont (font (Face::Display, 30.0f));
    g.drawText ("BYPASSED", getLocalBounds(), juce::Justification::centred, false);
}

Panel::Panel (Processor& p)
    : field (p), processor (p),
      transpose (p, id::transpose, "Transpose"), speed (p, id::speed, "Speed"),
      run ("Run", "Keep going while Live is stopped"), runAttachment (*p.parameters().getParameter (id::run), run),
      scale ("Scale", "Scale"), root ("C3", "Root note"),
      pitches (p), wire (p, field),
      quantize (p, id::quantize, "Quantize"), strength (p, id::strength, "Strength"), length (p, id::length, "Length"),
      motion (p, id::motion, "Motion"), velocityMin (p, id::velocityMin, "Vel min"), velocityMax (p, id::velocityMax, "Vel max"),
      x (p, "X", &Patch::x), y (p, "Y", &Patch::y),
      nodes (p, "Nodes", 1, maxNodes, 1, 8, [] (const Patch& patch) { return patch.nodeCount; },
             [] (Patch& patch, double v) { patch.nodeCount = juce::roundToInt (v); }, [] (const Patch& patch) { return juce::String (patch.nodeCount); })
{
    setLookAndFeel (&look);
    setWantsKeyboardFocus (true);
    run.setClickingTogglesState (true);
    run.live = true;
    scale.onClick = [this] { showScales(); };
    root.onClick = [this] { showRoots(); };
    transpose.setTooltip ("Moves every note");
    speed.setTooltip ("Speed of both axes");
    quantize.setTooltip ("Grid notes wait for");
    strength.setTooltip ("How close to the grid");
    length.setTooltip ("Note length");
    motion.setTooltip ("Slow hits last longer");
    velocityMin.setTooltip ("Velocity at a wire's thin end");
    velocityMax.setTooltip ("Velocity at a wire's thick end");
    nodes.setTooltip ("How many nodes");
    for (auto* c : std::initializer_list<juce::Component*> { &field, &transpose, &speed, &run, &scale, &root, &pitches, &wire, &quantize, &strength,
                                                             &length, &motion, &velocityMin, &velocityMax, &x, &y, &nodes })
        addAndMakeVisible (c);
    addChildComponent (switchedOff);
    setSize (width, height);
    refresh();
    startTimerHz (30);
}

Panel::~Panel() { setLookAndFeel (nullptr); }

void Panel::refresh()
{
    switchedOff.setVisible (processor.isSwitchedOff());
    const auto patch = processor.shownPatch();
    const auto transposed = processor.display().transposedTo.load();
    pitches.refresh (patch, transposed);
    field.setLitNode (pitches.hoveredNode());
    pitches.setLitNode (field.hoveredNode());
    wire.refresh (patch);
    x.refresh (patch);
    y.refresh (patch);
    nodes.refresh (patch);
    scale.setButtonText (scales[(size_t) patch.scale].name);
    // A note held from a clip shows beside the root it stands in for.
    root.setButtonText (transposed >= 0 && transposed != patch.root ? noteName (patch.root) + " > " + noteName (transposed) : noteName (patch.root));
}

void Panel::paint (juce::Graphics& g)
{
    const auto& p = look.palette();
    g.fillAll (p.ground);
    g.setColour (p.text);
    g.setFont (font (Face::Display, 18.0f));
    g.drawText ("RT-FD17", contentLeft, 0, 120, headHeight, juce::Justification::centredLeft, false);
    const Shelves s;
    drawRail (g, p, s.pitch, "PITCH");
    drawRail (g, p, s.wires, "WIRES");
    drawRail (g, p, s.notes, "NOTES");
    drawRail (g, p, s.motion, "MOTION");
    g.setColour (p.dim);
    g.setFont (labelFont());
    const auto m = inside (s.motion);
    g.drawText ("X", m.getX() + 6, m.getY(), 20, smallButton, juce::Justification::centredLeft, false);
    g.drawText ("Y", m.getX() + LfoPane::width + 12 + 6, m.getY(), 20, smallButton, juce::Justification::centredLeft, false);
}

void Panel::resized()
{
    const Shelves s;
    field.setBounds (contentLeft, headHeight, columnLeft - gap - contentLeft, fieldHeight);
    switchedOff.setBounds (contentLeft, headHeight, contentWidth, shelfTop + shelfHeight - headHeight);

    const auto right = contentLeft + contentWidth;
    run.setBounds (right - 72, (headHeight - buttonSize) / 2, 72, buttonSize);
    speed.setBounds (right - 72 - 12 - 64, 2, 64, 52);
    transpose.setBounds (right - 72 - 12 - 64 - 78, 2, 76, 52);

    auto pitch = inside (s.pitch);
    auto top = pitch.removeFromTop (22);
    scale.setBounds (top.removeFromLeft (170));
    top.removeFromLeft (6);
    root.setBounds (top.removeFromLeft (100));
    pitch.removeFromTop (6);
    pitches.setBounds (pitch);

    wire.setBounds (inside (s.wires).withHeight (WirePane::height));

    auto notes = inside (s.notes).withTrimmedTop (26).withHeight (70);
    const auto each = notes.getWidth() / 6;
    for (auto* d : { &quantize, &strength, &length, &motion, &velocityMin, &velocityMax })
        d->setBounds (notes.removeFromLeft (each));

    auto m = inside (s.motion).withTrimmedTop (24).withHeight (LfoPane::height);
    x.setBounds (m.removeFromLeft (LfoPane::width));
    m.removeFromLeft (12);
    y.setBounds (m.removeFromLeft (LfoPane::width));
    nodes.setBounds (m);
}

bool Panel::keyPressed (const juce::KeyPress& key)
{
    if (key.getModifiers().isCommandDown() || key.getModifiers().isAltDown())
        return false; // leave the host's shortcuts alone
    if (key.isKeyCode (juce::KeyPress::deleteKey) || key.isKeyCode (juce::KeyPress::backspaceKey))
        field.removePicked();
    else
        return false;
    return true;
}

void Panel::showScales()
{
    juce::PopupMenu menu;
    menu.setLookAndFeel (&look);
    menu.addSectionHeader ("SCALE");
    const auto now = processor.shownPatch().scale;
    for (int s = 0; s < (int) scales.size(); ++s)
        menu.addItem (s + 1, scales[(size_t) s].name, true, s == now);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (scale), [safe = juce::Component::SafePointer<Panel> (this)] (int picked)
    {
        if (safe != nullptr && picked > 0)
            safe->processor.edit ([&] (Patch& p) { p.scale = picked - 1; });
    });
}

void Panel::showRoots()
{
    juce::PopupMenu menu;
    menu.setLookAndFeel (&look);
    menu.addSectionHeader ("ROOT");
    const auto now = processor.shownPatch().root;
    for (int octave = 24; octave <= 84; octave += 12)
    {
        juce::PopupMenu notes;
        notes.setLookAndFeel (&look);
        for (int n = octave; n < octave + 12; ++n)
            notes.addItem (n, noteName (n), true, n == now);
        menu.addSubMenu (noteName (octave) + " - " + noteName (octave + 11), notes, true, nullptr, now >= octave && now < octave + 12);
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (root), [safe = juce::Component::SafePointer<Panel> (this)] (int picked)
    {
        if (safe != nullptr && picked > 0)
            safe->processor.edit ([&] (Patch& p) { p.root = picked; });
    });
}

Editor::Editor (Processor& p) : AudioProcessorEditor (p), panel (p)
{
    addAndMakeVisible (panel);
    panel.sendLookAndFeelChange();
    setResizable (true, true);
    setResizeLimits (Panel::width * 2 / 3, Panel::height * 2 / 3, Panel::width * 2, Panel::height * 2);
    getConstrainer()->setFixedAspectRatio ((double) Panel::width / Panel::height);
    setSize (Panel::width, Panel::height);
}

void Editor::resized()
{
    panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) Panel::width));
}

} // namespace fd17
