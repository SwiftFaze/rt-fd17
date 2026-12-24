#include "Editor.h"

namespace fd17
{

namespace
{
constexpr int obiWidth = 92, chevronHeight = 72, pad = 16, gap = 8;
constexpr int buttonSize = 28, smallButton = 20;
constexpr int headHeight = 56;
constexpr int contentLeft = obiWidth + pad, contentWidth = Panel::width - contentLeft - pad;
constexpr int columnWidth = 400, columnLeft = contentLeft + contentWidth - columnWidth;
constexpr int historyHeight = 120, historyTop = Panel::height - historyHeight;

// Folded, CHORDS leaves its room to the field and to PITCH.
struct Shelves
{
    explicit Shelves (bool chordsOpen)
        : chordsHeight (chordsOpen ? 100 : 28), fieldHeight (historyTop - gap - chordsHeight - gap - motionHeight - gap - headHeight) {}
    static constexpr int motionHeight = 118, wiresHeight = 194, notesHeight = 122;
    int chordsHeight, fieldHeight;
    juce::Rectangle<int> column { columnLeft, headHeight, columnWidth, fieldHeight };
    juce::Rectangle<int> notes = column.removeFromBottom (notesHeight);
    juce::Rectangle<int> wires = column.withTrimmedBottom (gap).removeFromBottom (wiresHeight);
    juce::Rectangle<int> pitch = column.withTrimmedBottom (gap + wiresHeight + gap);
    juce::Rectangle<int> motion { contentLeft, headHeight + fieldHeight + gap, contentWidth, motionHeight };
    juce::Rectangle<int> chords { contentLeft, motion.getBottom() + gap, contentWidth, chordsHeight };
};

// Right of the shelf's name, with a margin all round.
juce::Rectangle<int> inside (juce::Rectangle<int> shelf) { return shelf.withTrimmedLeft (railLabelWidth).withTrimmedRight (8).reduced (0, 10); }

// Faint print grain, so the flat areas don't look like a screen.
juce::Image makeGrain()
{
    juce::Image image (juce::Image::ARGB, 128, 128, true);
    juce::Random random (11);
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 128; ++x)
            image.setPixelAt (x, y, (random.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (random.nextFloat() * 0.035f));
    return image;
}

// "FD 0427   8 nodes, 3 rails, Dorian"
juce::String describe (const Patch& p)
{
    return catalogueNumber (p.number) + "   " + juce::String (p.nodeCount) + (p.nodeCount == 1 ? " node, " : " nodes, ")
         + juce::String (p.wireCount) + (p.wireCount == 1 ? " rail, " : " rails, ") + scales[(size_t) p.scale].name;
}
}

//==============================================================================

Obi::Obi() : Button ("Random")
{
    setTooltip ("A new sound (R)");
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void Obi::mouseEnter (const juce::MouseEvent& e)
{
    Button::mouseEnter (e);
    if (onEnter)
        onEnter();
}

void Obi::setRoll (double elapsedMs)
{
    roll = elapsedMs;
    repaint();
}

void Obi::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto& p = paletteOf (*this);
    g.fillAll (down ? obiInk : p.red);
    const auto ink = down ? p.red : obiInk;

    const juce::Graphics::ScopedSaveState saved (g);
    g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi).translated (0.0f, (float) getHeight()));
    const juce::Rectangle<int> along (0, 0, getHeight(), getWidth());

    // RANDOM, a letter at a time: while rolling, each spins until it lands, R first, then
    // settles with a little bounce across the obi.
    const auto display = font (Face::Display, 58.0f);
    g.setFont (display);
    g.setColour (ink);
    const juce::String word ("RANDOM");
    auto x = 24.0f;
    for (int k = 0; k < word.length(); ++k)
    {
        const juce::String letter = juce::String::charToString (word[k]);
        const auto width = juce::GlyphArrangement::getStringWidth (display, letter);
        auto shown = letter;
        auto across = 0.0f;
        const auto lands = 110.0 + 62.0 * k;
        if (roll < lands)
        {
            shown = juce::String::charToString ((juce::juce_wchar) ('A' + ((int) (roll / 38.0) + k * 11) % 26));
            across = ((int) (roll / 38.0) + k) % 2 == 0 ? -5.0f : 5.0f;
        }
        else if (roll < lands + 140.0)
        {
            const auto t = (float) ((roll - lands) / 140.0);
            across = 9.0f * (1.0f - t) * (1.0f - t) * std::cos (t * juce::MathConstants<float>::pi * 1.5f);
        }
        g.drawText (shown, juce::Rectangle<float> (x, across, width + 8.0f, (float) along.getHeight()), juce::Justification::centredLeft, false);
        x += width;
    }

    // PRESS R, on an ink tag while the mouse is over.
    const auto label = labelFont();
    g.setFont (label);
    const auto tagWidth = juce::GlyphArrangement::getStringWidth (label, "PRESS R") + 10.0f;
    const auto tag = juce::Rectangle<float> ((float) along.getRight() - 24.0f - tagWidth + 5.0f, (float) along.getCentreY() - 9.0f, tagWidth, 18.0f);
    if (over && ! down)
    {
        g.setColour (obiInk);
        g.fillRect (tag);
    }
    g.setColour (over || down ? p.red : obiInk);
    g.drawText ("PRESS R", tag, juce::Justification::centred, false);
}

constexpr float chevronTile = 22.0f;

Chevrons::Chevrons() : Button ("Switch between dark and light")
{
    setTooltip ("Switch to the light theme");
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void Chevrons::mouseEnter (const juce::MouseEvent& e)
{
    Button::mouseEnter (e);
    startTimerHz (60);
}

// Speeds up while the mouse is over, then coasts to a stop.
void Chevrons::timerCallback()
{
    const auto over = isMouseOver() || (crawlWhile && crawlWhile());
    const auto wanted = over ? 0.9f : 0.0f;
    speed += (wanted - speed) * 0.12f;
    offset = std::fmod (offset + speed, chevronTile);
    repaint();
    if (! over && speed < 0.01f)
    {
        speed = 0.0f;
        stopTimer();
    }
}

void Chevrons::paintButton (juce::Graphics& g, bool, bool)
{
    const auto& p = paletteOf (*this);
    g.fillAll (p.red);
    g.setColour (p.stripe);
    constexpr auto tile = chevronTile;
    const auto h = (float) getHeight();
    for (float x = -h - tile + offset; x < (float) getWidth() + tile; x += tile)
    {
        juce::Path stripe;
        stripe.addQuadrilateral (x, h, x + tile * 0.5f, h, x + tile * 0.5f + h, 0.0f, x + h, 0.0f);
        g.fillPath (stripe);
    }
}

//==============================================================================

DensityDial::DensityDial (Processor& p, bool isMost) : Dial (isMost ? "Most" : "Fewest"), processor (p), most (isMost)
{
    setRange (1, highestDensity, 1);
    setSkewFactorFromMidPoint (12);
    setDoubleClickReturnValue (true, isMost ? Density {}.most : Density {}.least);
    setTooltip (isMost ? "Most notes a bar Random makes" : "Fewest notes a bar Random makes");
    valueText = [this] { return juce::String (juce::roundToInt (getValue())) + " /bar"; };
    onValueChange = [this]
    {
        auto d = processor.density();
        const auto v = juce::roundToInt (getValue());
        if (most) // the other one gives way
            d = { juce::jmin (d.least, v), v };
        else
            d = { v, juce::jmax (d.most, v) };
        processor.setDensity (d);
    };
}

void DensityDial::refresh()
{
    if (! isMouseButtonDown())
        setValue (most ? processor.density().most : processor.density().least, juce::dontSendNotification);
}

void SwitchedOff::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.fillAll (p.ground.withAlpha (0.72f));
    g.setColour (p.text);
    g.setFont (font (Face::Display, 30.0f));
    g.drawText ("BYPASSED", getLocalBounds(), juce::Justification::centred, false);
}

Panel::SectionButtons::SectionButtons (const juce::String& w) : what (w), dice (Icon::Dice, "Randomise " + w), lock (Icon::Unlocked, "Lock " + w) {}

Panel::Panel (Processor& p)
    : field (p), processor (p), texture (makeGrain()),
      back (Icon::Back, "Previous sound (Left arrow)"), forward (Icon::Forward, "Next sound (Right arrow)"),
      star (Icon::Star, "Add to favourites (F)"), list (Icon::List, "Favourites"), reset (Icon::Reset, "Start over (Left arrow undoes)"), gear (Icon::Gear, "How Random works"),
      transpose (p, id::transpose, "Transpose"), speed (p, id::speed, "Speed"),
      run ("Run", "Keep going while Live is stopped"), free ("Free", "Never line up with the song"),
      runAttachment (*p.parameters().getParameter (id::run), run), freeAttachment (*p.parameters().getParameter (id::free), free),
      scale ("Scale", "Scale"), root ("C3", "Root note"), scaleLock (Icon::Locked, "Unlock scale"), rootLock (Icon::Locked, "Unlock root"),
      pitches (p), wire (p, field),
      quantize (p, id::quantize, "Quantize"), strength (p, id::strength, "Strength"), length (p, id::length, "Length"),
      motion (p, id::motion, "Motion"), velocityMin (p, id::velocityMin, "Vel min"), velocityMax (p, id::velocityMax, "Vel max"),
      x (p, "X", &Patch::x), y (p, "Y", &Patch::y),
      spin (p, "Spin", -fastestSpin, fastestSpin, 1, 0, [] (const Patch& patch) { return patch.spin; },
            [] (Patch& patch, double v) { patch.spin = juce::roundToInt (v); }, [] (const Patch& patch) { return spinText (patch.spin); }),
      nodes (p, "Nodes", 1, maxNodes, 1, 8, [] (const Patch& patch) { return patch.nodeCount; },
             [] (Patch& patch, double v) { patch.nodeCount = juce::roundToInt (v); }, [] (const Patch& patch) { return juce::String (patch.nodeCount); }),
      bunch (p, "Bunch", 1, biggestBunch, 1, 1, [] (const Patch& patch) { return patch.bunch; },
             [] (Patch& patch, double v) { patch.bunch = juce::roundToInt (v); }, [] (const Patch& patch) { return patch.bunch == 1 ? juce::String ("Off") : juce::String (patch.bunch); }),
      solo (p, "Solo", 0, mostSolo, 1, 2, [] (const Patch& patch) { return patch.solo; },
            [] (Patch& patch, double v) { patch.solo = juce::roundToInt (v); }, [] (const Patch& patch) { return juce::String (patch.solo); }),
      loose (p, "Loose", 0.0, 1.0, 0.0, 0.3, [] (const Patch& patch) { return patch.loose; },
             [] (Patch& patch, double v) { patch.loose = (float) v; }, [] (const Patch& patch) { return percentText (patch.loose); }),
      chords (p), fold (Icon::Down, "Open the chords"), chordsOpen (p.library.chordsOpen()), fewest (p, false), most (p, true), landing ({ "Now", "Beat", "Bar" }, "When a roll lands"),
      history (p), dragOut (history), settingsPage (p)
{
    setLookAndFeel (&look);
    setWantsKeyboardFocus (true);
    obi.setTooltip ("A new pattern (R)");
    obi.onClick = [this] { roll(); };
    obi.onEnter = [this] { chevrons.crawl(); };
    chevrons.crawlWhile = [this] { return obi.isMouseOver(); };
    chevrons.onClick = [this]
    {
        const auto light = ! processor.library.lightTheme();
        processor.library.setLightTheme (light);
        setLight (light);
    };
    rollFrames.tick = [this] { rollFrame(); };
    back.onClick = [this] { processor.goBack(); };
    forward.onClick = [this] { processor.goForward(); };
    star.onClick = [this]
    {
        processor.library.toggleFavourite (shown);
        shownIsFavourite = processor.library.isFavourite (shown);
    };
    list.onClick = [this] { showFavourites(); };
    reset.onClick = [this] { processor.reset(); };
    gear.onClick = [this] { showSettings (! settingsPage.isVisible()); };
    settingsPage.onClose = [this] { showSettings (false); };
    landing.setTooltip ("When a roll takes over");
    landing.onPick = [this] (int i) { processor.setLanding ((Landing) i); };
    addAndMakeVisible (chordLine);
    addAndMakeVisible (fold);
    fold.onClick = [this] { showChords (! chordsOpen); };
    chordLine.onClick = [this] { showChords (true); };
    for (int i = 0; i < numDice; ++i)
    {
        auto& buttons = sections[(size_t) i];
        buttons.dice.onClick = [this, i] { processor.rollOwn ((Section) i); };
        buttons.lock.onClick = [this, i] { processor.setLocked ((Section) i, ! processor.locks()[(Section) i]); };
        addAndMakeVisible (buttons.dice);
        addAndMakeVisible (buttons.lock);
    }

    run.setClickingTogglesState (true);
    run.live = true;
    free.setClickingTogglesState (true);
    scaleLock.onClick = [this] { processor.setLocked (Section::Scale, ! processor.locks()[Section::Scale]); };
    rootLock.onClick = [this] { processor.setLocked (Section::Root, ! processor.locks()[Section::Root]); };
    scale.onClick = [this] { showScales(); };
    root.onClick = [this] { showRoots(); };
    transpose.setTooltip ("Moves every note");
    speed.setTooltip ("Speed of both axes");
    quantize.setTooltip ("Grid notes wait for");
    strength.setTooltip ("How close to the grid");
    length.setTooltip ("Note length");
    motion.setTooltip ("Slow hits last longer");
    velocityMin.setTooltip ("Velocity at a rail's quiet end");
    velocityMax.setTooltip ("Velocity at a rail's loud end");
    nodes.setTooltip ("How many nodes");
    bunch.setTooltip ("Nodes that travel together as a chord");
    solo.setTooltip ("First nodes left alone, for melody");
    loose.setTooltip ("How loosely a bunch strikes");
    spin.setTooltip ("Turns everything round the middle");
    for (auto* c : std::initializer_list<juce::Component*> { &obi, &chevrons, &back, &forward, &star, &list, &reset, &gear, &fewest, &most, &landing, &history, &dragOut, &field, &transpose, &speed, &run, &free, &scale, &root, &scaleLock, &rootLock, &pitches, &wire, &quantize, &strength,
                                                             &length, &motion, &velocityMin, &velocityMax, &x, &y, &spin, &nodes, &bunch, &solo, &loose, &chords })
        addAndMakeVisible (c);
    addChildComponent (switchedOff);
    addChildComponent (settingsPage);
    setSize (width, height);
    showChords (chordsOpen);
    setLight (processor.library.lightTheme());
    refresh();
    startTimerHz (30);
}

Panel::~Panel() { setLookAndFeel (nullptr); }

void Panel::refresh()
{
    switchedOff.setVisible (processor.isSwitchedOff());
    if (rollQueued && ! processor.isLanding())
        startRoll();
    const auto patch = processor.shownPatch();
    if (const Sound now { patch, processor.shownNotes() }; ! (now == shown))
    {
        if (patch.number != shown.patch.number)
        {
            repaint (contentLeft, 0, 420, headHeight);
            field.pick (-1); // the rail that was picked is gone
        }
        shown = now;
        shownIsFavourite = processor.library.isFavourite (shown);
    }
    back.setEnabled (processor.canGoBack());
    forward.setEnabled (processor.canGoForward());
    star.setIcon (shownIsFavourite ? Icon::StarFilled : Icon::Star);
    star.setTooltip (shownIsFavourite ? "Remove from favourites (F)" : "Add to favourites (F)");
    history.refresh();
    dragOut.refresh();
    fewest.refresh();
    most.refresh();
    landing.setSelected ((int) processor.landing());
    for (int i = 0; i < numDice; ++i)
    {
        auto& buttons = sections[(size_t) i];
        buttons.dice.setEnabled (processor.canRollOwn ((Section) i));
        showLock (buttons.lock, (Section) i, buttons.what);
    }
    showLock (scaleLock, Section::Scale, "scale");
    showLock (rootLock, Section::Root, "root");
    HostDial* const noteDials[] { &quantize, &strength, &length, &motion, &velocityMin, &velocityMax };
    for (size_t i = 0; i < shown.notes.value.size(); ++i)
        noteDials[i]->show (shown.notes.value[i]);
    const auto transposed = processor.display().transposedTo.load();
    pitches.refresh (patch, transposed);
    field.setLitNode (pitches.hoveredNode());
    pitches.setLitNode (field.hoveredNode());
    wire.refresh (patch);
    x.refresh (patch);
    y.refresh (patch);
    nodes.refresh (patch);
    spin.refresh (patch);
    for (auto* d : { &bunch, &solo, &loose })
        d->refresh (patch);
    for (auto* d : { &solo, &loose })
        d->setAlpha (patch.bunch > 1 ? 1.0f : 0.4f);
    settingsPage.refresh();
    chords.refresh (patch, transposed >= 0 ? transposed : patch.root, processor.display().active);
    chordLine.refresh (patch, transposed >= 0 ? transposed : patch.root);
    scale.setButtonText (scales[(size_t) patch.scale].name);
    // A note held from a clip shows beside the root it stands in for.
    root.setButtonText (transposed >= 0 && transposed != patch.root ? noteName (patch.root) + " > " + noteName (transposed) : noteName (patch.root));
}

void Panel::showLock (IconButton& button, Section section, const juce::String& what)
{
    const auto locked = processor.locks()[section];
    button.setToggleState (locked, juce::dontSendNotification);
    button.setIcon (locked ? Icon::Locked : Icon::Unlocked);
    button.setTooltip ((locked ? "Unlock " : "Lock ") + what);
}

void Panel::paint (juce::Graphics& g)
{
    const auto& p = look.palette();
    g.fillAll (p.ground);
    g.setTiledImageFill (texture, 0, 0, 1.0f);
    g.fillRect (getLocalBounds());
    g.setColour (p.text);
    g.setFont (font (Face::Display, 18.0f));
    g.drawText ("RT-FD17", contentLeft, 0, 120, headHeight, juce::Justification::centredLeft, false);
    g.setFont (font (Face::Display, 30.0f));
    {
        // While rolling, each digit spins like an odometer's and lands in turn.
        const auto number = catalogueNumber (shown.patch.number);
        const auto display = font (Face::Display, 30.0f);
        const auto since = sinceRoll();
        auto at = (float) contentLeft + 124.0f;
        const auto digits = number.length() - 4;
        for (int k = 0; k < number.length(); ++k)
        {
            const juce::String glyph = juce::String::charToString (number[k]);
            const auto w = juce::GlyphArrangement::getStringWidth (display, glyph);
            auto drawn = glyph;
            auto dy = 0.0f;
            const auto d = k - digits;
            if (d >= 0)
            {
                const auto lands = 150.0 + 75.0 * d;
                if (since < lands)
                {
                    drawn = juce::String ((int) (since / 30.0 + d * 3) % 10);
                    dy = -6.0f + (float) std::fmod (since / 30.0, 1.0) * 12.0f;
                }
                else if (since < lands + 120.0)
                    dy = -5.0f * (1.0f - (float) ((since - lands) / 120.0));
            }
            g.drawText (drawn, juce::Rectangle<float> (at, dy, w + 4.0f, (float) headHeight), juce::Justification::centredLeft, false);
            at += w;
        }
    }
    const Shelves s (chordsOpen);
    drawRail (g, p, s.pitch, "PITCH");
    drawRail (g, p, s.wires, "RAILS");
    drawRail (g, p, s.notes, "NOTES");
    drawRail (g, p, s.motion, "MOTION");
    drawRail (g, p, s.chords, chordsOpen ? "CHORDS" : ""); // its line has the name
    // The foot runs from the obi to the edge, like RT-TOIL's deck.
    g.setColour (p.raised);
    g.fillRect (obiWidth, historyTop, width - obiWidth, historyHeight);
    drawRail (g, p, { contentLeft, historyTop, contentWidth, historyHeight }, "HISTORY");
    g.setColour (p.lineStrong);
    g.fillRect (obiWidth, historyTop, width - obiWidth, 1);
    g.setColour (p.dim);
    g.setFont (labelFont());
    const auto m = inside (s.motion);
    g.drawText ("X", m.getX() + 6, m.getY(), 20, smallButton, juce::Justification::centredLeft, false);
    g.drawText ("Y", m.getX() + LfoPane::width + 16 + 6, m.getY(), 20, smallButton, juce::Justification::centredLeft, false);
}

void Panel::resized()
{
    const Shelves s (chordsOpen);
    obi.setBounds (0, 0, obiWidth, height - chevronHeight);
    chevrons.setBounds (0, height - chevronHeight, obiWidth, chevronHeight);
    auto button = contentLeft + 326;
    for (auto* b : { &back, &forward, &star, &list, &reset, &gear })
    {
        b->setBounds (button, (headHeight - buttonSize) / 2, buttonSize, buttonSize);
        button += buttonSize + 6;
    }
    const auto corner = [this] (Section section, juce::Rectangle<int> shelf)
    {
        auto top = inside (shelf).removeFromTop (smallButton);
        sections[(size_t) section].lock.setBounds (top.removeFromRight (smallButton));
        top.removeFromRight (2);
        sections[(size_t) section].dice.setBounds (top.removeFromRight (smallButton));
    };
    corner (Section::Motion, s.motion);
    corner (Section::Wires, s.wires);
    corner (Section::Pitch, s.pitch);
    corner (Section::Notes, s.notes);
    if (chordsOpen)
    {
        corner (Section::Chords, s.chords);
        fold.setBounds (sections[(size_t) Section::Chords].lock.getBounds().translated (0, smallButton + 4));
    }
    else
    {
        auto line = s.chords.withTrimmedRight (8).withSizeKeepingCentre (contentWidth - 8, smallButton).withX (contentLeft);
        fold.setBounds (line.removeFromRight (smallButton));
        line.removeFromRight (6);
        sections[(size_t) Section::Chords].lock.setBounds (line.removeFromRight (smallButton));
        line.removeFromRight (2);
        sections[(size_t) Section::Chords].dice.setBounds (line.removeFromRight (smallButton));
        chordLine.setBounds (s.chords.withRight (line.getRight() - 8));
    }
    chords.setBounds (inside (s.chords).withTrimmedRight (2 * smallButton + 10));
    // How Random rolls, after the buttons.
    fewest.setBounds (button + 6, 2, 64, 52);
    most.setBounds (button + 70, 2, 64, 52);
    landing.setBounds (button + 140, (headHeight - buttonSize) / 2, 138, buttonSize);
    field.setBounds (contentLeft, headHeight, columnLeft - gap - contentLeft, s.fieldHeight);
    switchedOff.setBounds (contentLeft, headHeight, contentWidth, s.chords.getBottom() - headHeight);
    settingsPage.setBounds (contentLeft, headHeight, contentWidth, historyTop - headHeight);

    const auto right = contentLeft + contentWidth;
    dragOut.setBounds (right - 100, historyTop + 10, 100, historyHeight - 20);
    history.setBounds (contentLeft + railLabelWidth, historyTop + 10, contentWidth - railLabelWidth - 100 - gap, historyHeight - 20);
    run.setBounds (right - 72, (headHeight - buttonSize) / 2, 72, buttonSize);
    free.setBounds (right - 72 - 6 - 72, (headHeight - buttonSize) / 2, 72, buttonSize);
    speed.setBounds (right - 150 - 8 - 64, 2, 64, 52);
    transpose.setBounds (right - 150 - 8 - 64 - 76, 2, 76, 52);

    auto pitch = inside (s.pitch);
    auto top = pitch.removeFromTop (22);
    const auto withLock = [&top] (juce::Component& c, int wide, juce::Component& lock)
    {
        c.setBounds (top.removeFromLeft (wide));
        top.removeFromLeft (2);
        lock.setBounds (top.removeFromLeft (smallButton).withHeight (smallButton));
        top.removeFromLeft (8);
    };
    withLock (scale, 162, scaleLock);
    withLock (root, 80, rootLock);
    pitch.removeFromTop (6);
    pitches.setBounds (pitch);

    wire.setBounds (inside (s.wires).withHeight (WirePane::height));

    auto notes = inside (s.notes).withTrimmedTop (26).withHeight (70);
    const auto each = notes.getWidth() / 6;
    for (auto* d : { &quantize, &strength, &length, &motion, &velocityMin, &velocityMax })
        d->setBounds (notes.removeFromLeft (each));

    auto m = inside (s.motion).withTrimmedTop (24).withHeight (LfoPane::height);
    x.setBounds (m.removeFromLeft (LfoPane::width));
    m.removeFromLeft (16);
    y.setBounds (m.removeFromLeft (LfoPane::width));
    m.removeFromLeft (16);
    const auto dial = m.getWidth() / 5;
    for (auto* d : { &nodes, &bunch, &solo, &loose, &spin })
        d->setBounds (m.removeFromLeft (dial));
}

bool Panel::keyPressed (const juce::KeyPress& key)
{
    if (key.getModifiers().isCommandDown() || key.getModifiers().isAltDown())
        return false; // leave the host's shortcuts alone
    const auto letter = juce::CharacterFunctions::toLowerCase (key.getTextCharacter());
    if (letter == 'r')
        roll();
    else if (letter == 'f')
        star.onClick();
    else if (key.isKeyCode (juce::KeyPress::leftKey))
        processor.goBack();
    else if (key.isKeyCode (juce::KeyPress::rightKey))
        processor.goForward();
    else if (key.isKeyCode (juce::KeyPress::deleteKey) || key.isKeyCode (juce::KeyPress::backspaceKey))
        field.removePicked();
    else
        return false;
    return true;
}

void Panel::setLight (bool light)
{
    look.setPalette (light ? Palette::light() : Palette::dark());
    chevrons.setTooltip (light ? "Switch to the dark theme" : "Switch to the light theme");
    sendLookAndFeelChange();
    repaint();
}

void Panel::showSettings (bool show)
{
    gear.setToggleState (show, juce::dontSendNotification);
    gear.setTooltip (show ? "Close (Esc)" : "How Random works");
    if (show)
        settingsPage.show();
    else
    {
        settingsPage.setVisible (false);
        grabKeyboardFocus();
    }
}

void Panel::showChords (bool open)
{
    if (open != chordsOpen)
        processor.library.setChordsOpen (open);
    chordsOpen = open;
    chords.setVisible (open);
    chordLine.setVisible (! open);
    fold.setIcon (open ? Icon::Up : Icon::Down);
    fold.setTooltip (open ? "Fold the chords to a line" : "Open the chords");
    resized();
    repaint();
}

void Panel::roll()
{
    if (! processor.canRoll())
        return;
    processor.roll();
    rollQueued = true;
    refresh();
}

void Panel::startRoll()
{
    rollQueued = false;
    frozenRoll = -1.0;
    rollStarted = juce::Time::getMillisecondCounterHiRes();
    rollFrames.startTimerHz (60);
    rollFrame();
}

void Panel::showRollAt (double ms)
{
    rollFrames.stopTimer();
    frozenRoll = ms < rollLength ? ms : -1.0;
    rollStarted = frozenRoll >= 0.0 ? 0.0 : juce::Time::getMillisecondCounterHiRes() - rollLength;
    rollFrame();
    repaint();
}

double Panel::sinceRoll() const
{
    return rollStarted < 0.0 ? 1.0e9 : frozenRoll >= 0.0 ? frozenRoll : juce::Time::getMillisecondCounterHiRes() - rollStarted;
}

void Panel::rollFrame()
{
    const auto since = sinceRoll();
    const auto done = since >= rollLength;
    const auto t = juce::jlimit (0.0, 1.0, (since - 80.0) / 480.0);
    obi.setRoll (done ? 1.0e9 : since);
    field.setGrow (done ? 1.0f : (float) (1.0 - std::pow (1.0 - t, 3.0)));
    repaint (contentLeft + 120, 0, 200, headHeight);
    if (done)
    {
        rollFrames.stopTimer();
        rollStarted = -1.0;
    }
}

void Panel::showFavourites()
{
    const auto favourites = processor.library.favourites();
    juce::PopupMenu menu;
    menu.setLookAndFeel (&look);
    menu.addSectionHeader ("FAVOURITES");
    if (favourites.empty())
        menu.addItem (-1, "None yet", false);
    for (size_t i = 0; i < favourites.size(); ++i)
        menu.addItem ((int) i + 1, describe (favourites[i].patch));
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (list), [safe = juce::Component::SafePointer<Panel> (this), favourites] (int picked)
    {
        if (safe != nullptr && picked > 0 && picked <= (int) favourites.size())
            safe->processor.recall (favourites[(size_t) picked - 1]);
    });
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
