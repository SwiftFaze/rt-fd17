#include "Editor.h"

namespace fd17
{

namespace
{
constexpr int obiWidth = 92, chevronHeight = 72;
constexpr int buttonSize = 28, smallButton = 20, headHeight = 56;
constexpr int contentLeft = 108, contentRight = Panel::width - 16, insideLeft = contentLeft + shelfLabelWidth;
constexpr int numberLeft = 226;
const juce::Rectangle<int> fieldArea { contentLeft, headHeight, 932, 518 }, pitchArea { 1048, headHeight, contentRight - 1048, 518 };
const juce::Rectangle<int> motionArea { contentLeft, 582, contentRight - contentLeft, 90 }, chordsArea { contentLeft, 680, contentRight - contentLeft, 100 };
const juce::Rectangle<int> historyArea { insideLeft, 798, 1020, 100 }, dragArea { contentRight - 100, 798, 100, 100 };
constexpr int historyTop = 788;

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
    setTooltip ("A new pattern (R)");
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    chevrons.onClick = [this] { if (onStripes) onStripes(); };
    addAndMakeVisible (chevrons);
}

void Obi::resized() { chevrons.setBounds (getLocalBounds().removeFromBottom (chevronHeight)); }

void Obi::mouseEnter (const juce::MouseEvent& e)
{
    Button::mouseEnter (e);
    chevrons.crawl();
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
    auto x = (float) chevronHeight + 20.0f;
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

// Speeds up while the mouse is over, then coasts to a stop.
Chevrons::Chevrons() : Button ("Theme")
{
    setTooltip ("Dark or light");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void Chevrons::mouseEnter (const juce::MouseEvent& e)
{
    Button::mouseEnter (e);
    crawl();
}

void Chevrons::timerCallback()
{
    const auto over = getParentComponent()->isMouseOver (true);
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
    g.setColour (p.on);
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
      back (Icon::Back, "Previous sound (Left arrow)"), forward (Icon::Forward, "Next sound (Right arrow)"),
      star (Icon::Star, "Add to favourites (F)"), list (Icon::List, "Favourites"), reset (Icon::Reset, "Start over (Left arrow undoes)"), gear (Icon::Gear, "How Random works"),
      hideUi ("Hide UI", "Only the field (H)"), run ("Run", "Keep going while Live is stopped"), free ("Free", "Never line up with the song"),
      runAttachment (*p.parameters().getParameter (id::run), run), freeAttachment (*p.parameters().getParameter (id::free), free),
      pitches (p, field), nodeBox (p, field), railBox (p, field), motion (p, Section::Motion, "motion"), harmony (p, Section::Chords, "chords"),
      x (p, "X", &Patch::x), y (p, "Y", &Patch::y), speed (p, id::speed, "Speed"),
      spin (p, InPatch { -fastestSpin, fastestSpin, 1, 0, [] (const Patch& patch) { return patch.spin; },
                         [] (Patch& patch, double v) { patch.spin = juce::roundToInt (v); }, [] (const Patch& patch) { return spinText (patch.spin); } }, "Spin"),
      nodes (p, InPatch { 1, maxNodes, 1, 8, [] (const Patch& patch) { return patch.nodeCount; },
                          [] (Patch& patch, double v) { patch.nodeCount = juce::roundToInt (v); }, [] (const Patch& patch) { return juce::String (patch.nodeCount); } }, "Nodes"),
      bunch (p, InPatch { 1, biggestBunch, 1, 1, [] (const Patch& patch) { return patch.bunch; },
                          [] (Patch& patch, double v) { patch.bunch = juce::roundToInt (v); }, [] (const Patch& patch) { return patch.bunch == 1 ? juce::String ("Off") : juce::String (patch.bunch); } }, "Bunch"),
      solo (p, InPatch { 0, mostSolo, 1, 2, [] (const Patch& patch) { return patch.solo; },
                         [] (Patch& patch, double v) { patch.solo = juce::roundToInt (v); }, [] (const Patch& patch) { return juce::String (patch.solo); } }, "Solo"),
      loose (p, InPatch { 0.0, 1.0, 0.0, 0.3, [] (const Patch& patch) { return patch.loose; },
                          [] (Patch& patch, double v) { patch.loose = (float) v; }, [] (const Patch& patch) { return percentText (patch.loose); } }, "Loose"),
      chords (p), history (p), dragOut (history), settingsPage (p)
{
    setLookAndFeel (&look);
    setWantsKeyboardFocus (true);
    obi.onClick = [this] { roll(); };
    rollFrames.tick = [this] { rollFrame(); };
    back.onClick = [this] { processor.goBack(); };
    forward.onClick = [this] { processor.goForward(); };
    star.onClick = [this]
    {
        shown = processor.shownSound();
        processor.library.toggleFavourite (shown);
        shownIsFavourite = processor.library.isFavourite (shown);
    };
    list.onClick = [this] { showFavourites(); };
    reset.onClick = [this] { processor.reset(); };
    gear.onClick = [this] { showSettings (! settingsPage.isVisible()); };
    settingsPage.onClose = [this] { showSettings (false); };
    obi.onStripes = [this]
    {
        settingsPage.onLight (! processor.library.lightTheme());
        refresh();
    };
    settingsPage.onLight = [this] (bool light)
    {
        processor.library.setLightTheme (light);
        setLight (light);
    };
    hideUi.onClick = [this] { showOnlyField (true); };
    field.onShowUi = [this] { showOnlyField (false); };
    field.onPick = [this] { showBox(); };
    pitches.scale.onClick = [this] { showScales(); };
    pitches.root.onClick = [this] { showRoots(); };
    run.setClickingTogglesState (true);
    run.live = true;
    free.setClickingTogglesState (true);
    speed.setTooltip ("Speed of both axes");
    nodes.setTooltip ("How many nodes");
    bunch.setTooltip ("Nodes that travel together as a chord");
    solo.setTooltip ("First nodes left alone, for melody");
    loose.setTooltip ("How loosely a bunch strikes");
    spin.setTooltip ("Turns everything round the middle");
    for (auto* c : std::initializer_list<juce::Component*> { &field, &obi, &back, &forward, &star, &list, &reset, &gear, &hideUi, &free, &run, &pitches, &x, &y, &speed, &spin, &nodes, &bunch, &solo, &loose,
                                                             &motion.dice, &motion.lock, &chords, &harmony.dice, &harmony.lock, &history, &dragOut })
        addAndMakeVisible (c);
    addChildComponent (nodeBox);
    addChildComponent (railBox);
    addChildComponent (switchedOff);
    addChildComponent (settingsPage);
    setSize (width, height);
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
    if (const auto now = processor.shownSound(); ! (now == shown))
    {
        if (patch.number != shown.patch.number)
        {
            repaint (contentLeft, 0, 320, headHeight);
            if (field.picked() >= 0)
                field.letGo(); // it's gone
        }
        shown = now;
        shownIsFavourite = processor.library.isFavourite (shown);
    }
    back.setEnabled (processor.canGoBack());
    forward.setEnabled (processor.canGoForward());
    star.setIcon (shownIsFavourite ? Icon::StarFilled : Icon::Star);
    star.setTooltip (shownIsFavourite ? "Remove from favourites (F)" : "Add to favourites (F)");
    field.refreshButtons();
    history.refresh();
    dragOut.refresh();
    motion.refresh();
    harmony.refresh();
    const auto transposed = processor.display().transposedTo.load();
    pitches.refresh (patch, transposed);
    showBox();
    nodeBox.refresh (patch, shown.notes, transposed);
    railBox.refresh (patch);
    x.refresh (patch);
    y.refresh (patch);
    for (auto* d : { &nodes, &spin, &bunch, &solo, &loose })
        d->refresh (patch);
    for (auto* d : { &solo, &loose })
        d->setUsable (patch.bunch > 1);
    speed.show (shown.notes[NoteControl::Speed]);
    settingsPage.refresh();
    chords.refresh (patch, transposed >= 0 ? transposed : patch.root);
}

void Panel::showBox()
{
    nodeBox.setVisible (! field.isAlone() && field.target() >= 0);
    railBox.setVisible (! field.isAlone() && field.picked() >= 0);
}

void Panel::paint (juce::Graphics& g)
{
    const auto& p = look.palette();
    g.fillAll (p.ground);
    g.setColour (p.text);
    g.setFont (font (Face::Display, 17.0f));
    g.drawText ("RT-FD17", contentLeft, 0, 120, headHeight, juce::Justification::centredLeft, false);
    g.setFont (font (Face::Display, 30.0f));
    {
        // While rolling, each digit spins like an odometer's and lands in turn.
        const auto number = catalogueNumber (shown.patch.number);
        const auto display = font (Face::Display, 30.0f);
        const auto since = sinceRoll();
        auto at = (float) numberLeft;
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
    drawShelf (g, p, motionArea, "MOTION");
    drawShelf (g, p, chordsArea, "CHORDS");
    g.setColour (p.dim);
    g.setFont (labelFont());
    const char* const columns[] { "FREQ", "PHASE", "VARY", "AMP", "SURGE", "SWELL" };
    for (int i = 0; i < 6; ++i)
        g.drawText (columns[i], insideLeft + LfoRow::cellsLeft + i * LfoRow::cellStep, motionArea.getY() + 8, LfoRow::cellWide, 18, juce::Justification::centred, false);
    g.setColour (p.lineStrong);
    g.fillRect (nodes.getX() - 5, motionArea.getY() + 12, 1, motionArea.getHeight() - 24); // the way they move, and who does

    g.setColour (p.line);
    g.fillRect (obiWidth, historyTop, width - obiWidth, 1);
    const juce::Graphics::ScopedSaveState saved (g);
    g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi).translated ((float) contentLeft, (float) historyArea.getBottom()));
    g.setColour (p.dim);
    g.setFont (labelFont());
    g.drawText ("HISTORY", 0, 0, historyArea.getHeight(), shelfLabelWidth, juce::Justification::centred, false);
}

void Panel::resized()
{
    obi.setBounds (0, 0, obiWidth, height);
    constexpr int buttonsTop = (headHeight - buttonSize) / 2;
    auto button = contentLeft + 326;
    for (auto* b : { &back, &forward, &star, &list, &reset, &gear })
    {
        b->setBounds (button, buttonsTop, buttonSize, buttonSize);
        button += buttonSize + 6;
    }
    hideUi.setBounds (contentRight - 252, buttonsTop, 84, buttonSize);
    free.setBounds (contentRight - 152, buttonsTop, 72, buttonSize);
    run.setBounds (contentRight - 72, buttonsTop, 72, buttonSize);

    field.setBounds (field.isAlone() ? getLocalBounds() : fieldArea);
    pitches.setBounds (pitchArea);
    const juce::Rectangle<int> box (fieldArea.getRight() - Field::boxWidth - Field::boxMargin, fieldArea.getY() + Field::boxMargin, Field::boxWidth, Field::boxHeight);
    nodeBox.setBounds (box);
    railBox.setBounds (box);

    const auto stack = [] (SectionButtons& s, juce::Rectangle<int> shelf)
    {
        s.dice.setBounds (shelf.getRight() - 28, shelf.getY() + 10, smallButton, smallButton);
        s.lock.setBounds (s.dice.getBounds().translated (0, smallButton + 2));
    };
    stack (motion, motionArea);
    stack (harmony, chordsArea);
    x.setBounds (insideLeft, motionArea.getY() + 28, LfoRow::width, LfoRow::height);
    y.setBounds (insideLeft, motionArea.getY() + 56, LfoRow::width, LfoRow::height);
    auto dial = insideLeft + 746 - Dial::wide / 2;
    for (auto* d : std::initializer_list<juce::Component*> { &speed, &spin, &nodes, &bunch, &solo, &loose })
    {
        dial += d == &nodes ? 10 : 0;
        d->setBounds (dial, motionArea.getY() + 5, Dial::wide, Dial::high);
        dial += Dial::wide;
    }
    chords.setBounds (insideLeft, chordsArea.getY() + 10, 1096, 80);
    history.setBounds (historyArea);
    dragOut.setBounds (dragArea);

    const juce::Rectangle<int> content (contentLeft, headHeight, contentRight - contentLeft, chordsArea.getBottom() - headHeight);
    switchedOff.setBounds (content);
    settingsPage.setBounds (content);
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
    else if (letter == 'h')
        showOnlyField (! field.isAlone());
    else if (key.isKeyCode (juce::KeyPress::escapeKey))
        field.isAlone() ? showOnlyField (false) : field.letGo();
    else
        return false;
    return true;
}

void Panel::setLight (bool light)
{
    look.setPalette (light ? Palette::light() : Palette::dark());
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

void Panel::showOnlyField (bool only)
{
    if (settingsPage.isVisible())
        showSettings (false);
    field.setAlone (only);
    only ? field.toFront (false) : field.toBack(); // it covers the rest, which then isn't drawn
    resized();
    showBox();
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
    repaint (numberLeft, 0, 204, headHeight);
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
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (pitches.scale), [safe = juce::Component::SafePointer<Panel> (this)] (int picked)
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
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (pitches.root), [safe = juce::Component::SafePointer<Panel> (this)] (int picked)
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
