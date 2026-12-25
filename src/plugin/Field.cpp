#include "FieldLine.h"

namespace fd17
{

namespace
{
constexpr float closing = 0.62f;                  // seconds the sight takes
constexpr float buttonsStay = 3.0f;               // seconds without the mouse
constexpr float handlesAt = 0.38f, lineHandles = 10.0f; // along a rail, and how far a plain line's stand off
constexpr float radiansPerPixel = 1.0f / 260.0f;

float easing (double seconds, float quickness) { return 1.0f - std::exp (-(float) seconds * quickness); }

float distanceTo (juce::Point<float> p, juce::Point<float> a, juce::Point<float> b)
{
    return juce::Line<float> (a, b).findNearestPointTo (p).getDistanceFrom (p);
}
}

Field::Field (Processor& p)
    : processor (p), view ({ "3D", "Front" }, "View"), add ("+ Rail", "Add a rail"), showUi ("Show UI", "Bring everything back (H)"), rails (p, Section::Wires, "rails"), opacityDial ("Opacity"),
      frames (this, [this] (double now)
      {
          if (now - lastFrame < 1.0 / 75.0) // 60 frames a second are enough on a faster screen
              return;
          advance (lastFrame > 0.0 ? juce::jlimit (0.0, 0.1, now - lastFrame) : 0.0);
          lastFrame = now;
      })
{
    setTitle ("Field");
    setOpaque (true);
    drawn = p.shownPatch();
    camera.aim (looksAt);
    view.setTooltip ("Seen from the side or the front");
    view.onPick = [this] (int i) { setFront (i == 1); };
    add.onClick = [this] { addRail(); };
    showUi.onClick = [this] { if (onShowUi) onShowUi(); };
    opacityDial.setTooltip ("Fades the rails and the grid");
    opacityDial.setRange (0.0, 1.0);
    opacityDial.setDoubleClickReturnValue (true, 1.0);
    opacityDial.valueText = [this] { return juce::String (juce::roundToInt (opacityDial.getValue() * 100.0)) + "%"; };
    opacityDial.setValue (p.library.railOpacity(), juce::dontSendNotification);
    railsShown = (float) opacityDial.getValue();
    opacityDial.onValueChange = [this]
    {
        railsShown = (float) opacityDial.getValue();
        if (! opacityDial.isMouseButtonDown())
            processor.library.setRailOpacity (railsShown);
    };
    opacityDial.onDragEnd = [this] { processor.library.setRailOpacity (railsShown); };
    for (auto* c : std::initializer_list<juce::Component*> { &view, &add, &rails.dice, &rails.lock, &opacityDial })
        addAndMakeVisible (c);
    addChildComponent (showUi);
}

void Field::resized()
{
    const auto w = getWidth(), h = getHeight();
    if (alone)
    {
        showUi.setBounds (w - 104, 20, 84, 28);
        view.setBounds (20, h - 46, 128, 22);
        opacityDial.setBounds (w - 84, h - 100, 64, 80);
    }
    else
    {
        view.setBounds (14, h - 34, 128, 22);
        rails.dice.setBounds (152, h - 34, 22, 22);
        rails.lock.setBounds (176, h - 34, 22, 22);
        add.setBounds (204, h - 34, 70, 22); // last, as it goes when there's no room for more
        opacityDial.setBounds (w - 76, h - 88, 64, 80);
    }
    if (shownWidth <= 0.0f)
        shownWidth = (float) w - 124.0f;
    camera.fit (0.0f, shownWidth, (float) h);
}

//== What's picked

void Field::pick (int wire)
{
    const auto changed = pickedWire != wire || lockedNode >= 0;
    pickedWire = wire;
    lockedNode = -1;
    if (changed && onPick)
        onPick();
}

void Field::lockOn (int node)
{
    if (node == lockedNode)
        return;
    flownFrom = lockedNode >= 0;
    if (flownFrom)
        lockFrom = nodeOnScreen (lockedNode);
    lockedNode = node;
    pickedWire = -1;
    sinceLock = 0.0;
    if (onPick)
        onPick();
}

void Field::letGo() { pick (-1); }

float Field::locking() const { return still ? 1.0f : juce::jlimit (0.0f, 1.0f, (float) sinceLock / closing); }

void Field::removePicked()
{
    if (pickedWire < 0 || pickedWire >= processor.shownPatch().wireCount)
        return;
    processor.edit ([w = pickedWire] (Patch& p) { removeWire (p, w); });
    under = held = {};
    pick (-1);
}

void Field::addRail()
{
    int added = -1;
    processor.edit ([&] (Patch& p) { added = addWire (p, widestGap (p)); });
    if (added >= 0)
        pick (added);
}

void Field::setLitNode (int node) { litNode = node; }

void Field::setOpacity (float o) { opacityDial.setValue (o, juce::sendNotificationSync); }

void Field::setFront (bool f)
{
    front = f;
    wanted = f ? Camera::Angle::front() : Camera::Angle {};
    view.setSelected (f ? 1 : 0);
}

void Field::setAlone (bool a)
{
    alone = a;
    idle = 0.0;
    if (! alone)
        shownWidth = 0.0f;
    showChrome();
    resized();
}

// With the rest hidden, the buttons come up when the mouse moves, then go away.
void Field::showChrome()
{
    const auto shown = alone ? juce::jlimit (0.0f, 1.0f, buttonsStay - (float) idle) : 1.0f;
    for (auto* c : std::initializer_list<juce::Component*> { &view, &opacityDial, &showUi })
    {
        c->setVisible (shown > 0.0f && (c != &showUi || alone));
        c->setAlpha (shown);
    }
    rails.dice.setVisible (! alone);
    rails.lock.setVisible (! alone);
    add.setVisible (! alone && drawn.wireCount < maxWires);
}

//== One frame

float Field::depthOf (int node) const
{
    const auto highest = highestStep (drawn.scale);
    return -Camera::halfDeep * (float) juce::jlimit (-highest, highest, drawn.nodes[(size_t) node].step) / (float) highest;
}

const Field::Played* Field::lastOn (int node) const
{
    const auto found = std::find_if (played.rbegin(), played.rend(), [node] (const Played& k) { return k.hit.node == node; });
    return found == played.rend() ? nullptr : &*found;
}

const Field::Played* Field::soundingOn (int node) const
{
    if (drawn.nodes[(size_t) node].muted)
        return nullptr;
    const auto found = std::find_if (played.rbegin(), played.rend(), [node] (const Played& k) { return k.hit.node == node && k.isSounding(); });
    return found == played.rend() ? nullptr : &*found;
}

void Field::advance (double seconds)
{
    if (! processor.isLanding())
    {
        const auto number = drawn.number, count = drawn.wireCount;
        drawn = processor.shownPatch();
        if (drawn.number != number || drawn.wireCount < count) // these rails are gone
        {
            played.clear();
            misses.clear();
        }
        if (lockedNode >= drawn.nodeCount)
            letGo();
    }

    const auto& shown = processor.display();
    sinceStep += (float) seconds;
    if (sinceStep >= trailStep || filled == 0)
    {
        sinceStep = std::fmod (sinceStep, trailStep);
        head = (head + 1) % trailLength;
        filled = juce::jmin (trailLength, filled + 1);
    }
    for (size_t n = 0; n < maxNodes; ++n)
        trails[n][(size_t) head] = { shown.x[n].load() * Camera::halfWide, shown.y[n].load() * Camera::halfHigh };

    for (auto& f : flashes)
        f = juce::jmax (0.0f, f - (float) (seconds / 0.45));
    takeHits (shown.active.load() ? (float) (seconds * processor.tempo() / 60.0) : 0.0f);

    clock += seconds;
    sinceLock += seconds;
    if (alone)
    {
        const auto mouse = getMouseXYRelative().toFloat();
        idle = mouse == lastMouse && ! isTurning ? idle + seconds : 0.0;
        lastMouse = mouse;
        if (! front && ! isTurning && ! still)
            wanted.yaw = juce::jlimit (-Camera::mostYaw, Camera::mostYaw, wanted.yaw + (float) (std::cos (clock / 9.0) * 0.054 * seconds));
        if (idle > buttonsStay)
            setMouseCursor (juce::MouseCursor::NoCursor);
    }
    showChrome();

    const auto turn = isTurning || still ? 1.0f : easing (seconds, 10.5f);
    looksAt.yaw += (wanted.yaw - looksAt.yaw) * turn;
    looksAt.pitch += (wanted.pitch - looksAt.pitch) * turn;
    looksAt.depth += (wanted.depth - looksAt.depth) * turn;
    const auto room = (float) getWidth() - (alone ? 0.0f : pickedWire >= 0 || lockedNode >= 0 ? (float) (boxWidth + boxMargin) : 124.0f);
    shownWidth = shownWidth <= 0.0f ? room : shownWidth + (room - shownWidth) * turn;
    camera.aim (looksAt);
    camera.fit (0.0f, shownWidth, (float) getHeight());
    placeTags();
    repaint();
}

void Field::takeHits (float beats)
{
    const auto active = processor.display().active.load();
    for (auto& k : played)
    {
        k.age += beats;
        if (! active)
            k.inside = k.rings = 0.0f;
        if (! k.isSounding())
            continue;
        k.inside -= beats;
        k.rings += juce::jmin (0.0f, k.inside); // it only lets go once the node is out
        k.inside = juce::jmax (0.0f, k.inside);
        const auto now = trails[(size_t) k.hit.node][(size_t) head];
        if (const auto away = now.getDistanceFrom (k.path.back()); k.inside > 0.0f && away > 1.5f && away < 90.0f && k.path.size() < (size_t) longestPath) // further, and it jumped
            k.path.push_back (now);
    }
    for (auto& m : misses)
        m.age += beats;
    played.erase (std::remove_if (played.begin(), played.end(), [] (const Played& k) { return k.age >= dotsLast; }), played.end());
    misses.erase (std::remove_if (misses.begin(), misses.end(), [] (const Missed& m) { return m.age >= 8.0f; }), misses.end());

    std::array<Hit, 128> hits;
    for (int i = 0, n = processor.takeHits (hits.data(), (int) hits.size()); i < n; ++i)
        if (hits[(size_t) i].wire < drawn.wireCount)
            take (hits[(size_t) i]);
    if (played.size() > mostPlayed)
        played.erase (played.begin(), played.end() - (std::ptrdiff_t) mostPlayed);
}

void Field::take (const Hit& h)
{
    const auto& wire = drawn.wires[(size_t) h.wire];
    const Line line (wire);
    const auto where = line.at (h.forward ? line.half : -line.half, h.where);
    if (h.missed)
    {
        misses.push_back ({ h.node, where });
        return;
    }
    for (auto& k : played)
        if (k.hit.node == h.node && k.hit.wire == h.wire)
            k.inside = k.rings = 0.0f;
    Played k;
    k.hit = h;
    k.where = where;
    k.along = line.along;
    k.velocity = (float) h.velocity / 127.0f;
    k.inside = h.inside;
    k.rings = k.ringsFor = h.rings;
    k.serial = serial++;
    if (wire.part == Part::Chord)
    {
        const auto degree = drawn.harmony.fromNodes ? degreeOfStep (drawn.scale, drawn.nodes[(size_t) h.node].step) : juce::jmax (0, processor.display().degree.load());
        const auto transposed = processor.display().transposedTo.load();
        k.name = chordName (drawn, degree, transposed >= 0 ? transposed : drawn.root) + " CHORD";
    }
    else
        k.name = noteName (h.pitch);
    for (int ago = juce::jmin (filled - 1, 20); ago > 0; --ago)
        k.before.push_back (trails[(size_t) h.node][(size_t) ((head - ago + trailLength) % trailLength)]);
    k.path.push_back (where);
    played.push_back (std::move (k));
    flashes[(size_t) h.wire] = 1.0f;
}

//== By hand

juce::Point<float> Field::handleOnScreen (int wire, int side) const
{
    const auto& w = drawn.wires[(size_t) wire];
    const Line line (w);
    if (! w.isRail()) // a wire's are on its ends
        return at (line.at (0.0f, side < 0 ? 0.0f : 1.0f, -Camera::halfDeep));
    return at (line.at ((float) side * (line.half > 0.0f ? line.half : lineHandles), handlesAt, -Camera::halfDeep));
}

Field::Under Field::whatIsAt (Point2 p) const
{
    const auto railsWork = railsShown >= 0.05f;
    if (railsWork && pickedWire >= 0 && pickedWire < drawn.wireCount)
    {
        const auto low = handleOnScreen (pickedWire, -1), high = handleOnScreen (pickedWire, 1);
        const auto reach = juce::jlimit (5.0f, 12.0f, low.getDistanceFrom (high) * 0.35f); // the middle still moves it
        for (const auto side : { -1, 1 })
            if ((side < 0 ? low : high).getDistanceFrom (p) < reach)
                return { drawn.wires[(size_t) pickedWire].isRail() ? Kind::Handle : Kind::End, pickedWire, side };
    }
    if (! alone && pickedWire < 0 && lockedNode < 0)
        for (int i = 0; i < juce::jmin ((int) mostRecent, (int) played.size()); ++i)
            if (playedBox (i).withTrimmedBottom (-20.0f).contains (p))
                return { Kind::Played, played[played.size() - 1 - (size_t) i].hit.node };
    if (railsWork)
        for (int i = drawn.wireCount; --i >= 0;)
            if (tags[(size_t) i].box.contains (p))
                return { Kind::Rail, i };

    Under found;
    auto nearest = alone ? 24.0f : 16.0f;
    for (int n = 0; n < drawn.nodeCount && filled > 0; ++n)
        if (const auto away = nodeOnScreen (n).getDistanceFrom (p); away < nearest)
        {
            nearest = away;
            found = { Kind::Node, n };
        }
    if (found.kind == Kind::Node || ! railsWork)
        return found;

    nearest = 13.0f;
    for (int i = 0; i < drawn.wireCount; ++i)
    {
        const Line line (drawn.wires[(size_t) i]);
        const Point2 c[] { at (line.at (-line.half, 0.0f, -Camera::halfDeep)), at (line.at (-line.half, 1.0f, -Camera::halfDeep)),
                           at (line.at (line.half, 1.0f, -Camera::halfDeep)), at (line.at (line.half, 0.0f, -Camera::halfDeep)) };
        juce::Path wall;
        wall.addQuadrilateral (c[0].x, c[0].y, c[1].x, c[1].y, c[2].x, c[2].y, c[3].x, c[3].y);
        const auto away = 3.0f + (line.half > 0.0f && wall.contains (p) ? line.half / 40.0f : juce::jmin (distanceTo (p, c[0], c[1]), distanceTo (p, c[3], c[2]))); // of two there, the narrower
        if (away < nearest)
        {
            nearest = away;
            found = { Kind::Rail, i };
        }
    }
    nearest = 13.0f;
    for (const auto& k : played)
        if (const auto away = at ({ k.where.x, k.where.y, depthOf (k.hit.node) }).getDistanceFrom (p); k.age < 24.0f && k.hit.node < drawn.nodeCount && away < nearest)
        {
            nearest = away;
            found.maker = k.hit.node;
        }
    if (found.kind == Kind::Nothing && found.maker >= 0)
        return { Kind::Node, found.maker };
    return found;
}

void Field::setCursorFor (const Under& u)
{
    const auto isUpright = u.index >= 0 && u.index < maxWires && drawn.wires[(size_t) u.index].isUpright();
    setMouseCursor (u.kind == Kind::Handle ? (isUpright ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::UpDownResizeCursor)
                    : u.kind == Kind::End  ? juce::MouseCursor::CrosshairCursor
                    : u.kind == Kind::Rail ? juce::MouseCursor::DraggingHandCursor
                    : u.kind == Kind::Nothing ? juce::MouseCursor::NormalCursor : juce::MouseCursor::PointingHandCursor);
}

void Field::mouseMove (const juce::MouseEvent& e)
{
    under = whatIsAt (e.position);
    setCursorFor (under);
}

void Field::mouseExit (const juce::MouseEvent&) { under = {}; }

void Field::mouseDown (const juce::MouseEvent& e)
{
    held = whatIsAt (e.position);
    heldAt = e.position;
    hasMoved = false;
    heldAngle = wanted;
    if (held.kind == Kind::Node || held.kind == Kind::Played)
        lockOn (held.index);
    else if (held.kind != Kind::Nothing)
    {
        const auto on = camera.onFront ({ e.position.x, e.position.y });
        heldFrom = { on.x / Camera::halfWide, on.y / Camera::halfHigh };
        heldWire = drawn.wires[(size_t) held.index];
    }
}

void Field::mouseDrag (const juce::MouseEvent& e)
{
    if (held.kind == Kind::Node || held.kind == Kind::Played || (! hasMoved && e.position.getDistanceFrom (heldAt) < 4.0f))
        return;
    hasMoved = true;
    if (held.kind == Kind::Nothing)
    {
        isTurning = true;
        front = false;
        view.setSelected (0);
        wanted = { juce::jlimit (-Camera::mostYaw, Camera::mostYaw, heldAngle.yaw - (e.position.x - heldAt.x) * radiansPerPixel),
                   juce::jlimit (-Camera::mostPitch, Camera::mostPitch, heldAngle.pitch - (e.position.y - heldAt.y) * radiansPerPixel), 1.0f };
        return;
    }
    pick (held.index);
    const auto on = camera.onFront ({ e.position.x, e.position.y });
    const Point2 now { on.x / Camera::halfWide, on.y / Camera::halfHigh }, moved = now - heldFrom;
    processor.edit ([&] (Patch& p)
    {
        if (held.index >= p.wireCount)
            return;
        auto& w = p.wires[(size_t) held.index];
        if (held.kind == Kind::End)
            return moveEnd (w, held.side < 0 ? WirePart::Soft : WirePart::Loud, now.x, now.y);
        // From where it was picked up, so it comes back from the edge.
        w.softX = heldWire.softX;
        w.softY = heldWire.softY;
        w.loudX = heldWire.loudX;
        w.loudY = heldWire.loudY;
        w.width = heldWire.width;
        if (held.kind == Kind::Rail)
            moveBody (w, moved.x, moved.y);
        else
            setWidth (w, w.width + (float) held.side * 2.0f * (w.isUpright() ? moved.x : moved.y));
    });
}

void Field::mouseUp (const juce::MouseEvent&)
{
    if (! hasMoved && held.kind == Kind::Nothing)
        letGo();
    else if (! hasMoved && held.kind == Kind::Rail)
        held.maker >= 0 ? lockOn (held.maker) : pick (held.index);
    held = {};
    isTurning = false;
}

} // namespace fd17
