#include "Field.h"

namespace fd17
{

Field::Field (Processor& p)
    : processor (p), frames (this, [this] (double now)
      {
          advance (lastFrame > 0.0 ? juce::jlimit (0.0, 0.1, now - lastFrame) : 0.0);
          lastFrame = now;
      })
{
    setTitle ("Field");
    setOpaque (true);
    drawn = p.shownPatch();
}

juce::Point<float> Field::toScreen (float x, float y) const
{
    return { inset + (x + 1.0f) * scaleX(), inset + (1.0f - y) * scaleY() };
}

juce::Point<float> Field::toField (juce::Point<float> s) const
{
    return { (s.x - inset) / scaleX() - 1.0f, 1.0f - (s.y - inset) / scaleY() };
}

void Field::pick (int wire)
{
    if (pickedWire == wire)
        return;
    pickedWire = wire;
    if (onPick)
        onPick();
    repaint();
}

void Field::removePicked()
{
    const auto count = processor.shownPatch().wireCount;
    if (pickedWire < 0 || pickedWire >= count)
        return;
    processor.edit ([w = pickedWire] (Patch& p) { removeWire (p, w); });
    hovered = held = {};
    pick (-1);
}

void Field::setLitNode (int node) { litNode = node; }

void Field::advance (double seconds)
{
    if (! processor.isLanding())
    {
        const auto number = drawn.number, count = drawn.wireCount;
        drawn = processor.shownPatch();
        if (drawn.number != number || drawn.wireCount < count) // these rails are gone
        {
            ringing.clear();
            misses.clear();
        }
    }
    const auto& shown = processor.display();
    head = (head + 1) % trailLength;
    filled = juce::jmin (trailLength, filled + 1);
    for (size_t n = 0; n < maxNodes; ++n)
        trails[n][(size_t) head] = { shown.x[n].load(), shown.y[n].load() };

    const auto fade = (float) (seconds / 0.3);
    for (auto& f : flashes)
        f.left = juce::jmax (0.0f, f.left - fade);
    for (auto& f : nodeFlashes)
        f = juce::jmax (0.0f, f - fade);
    const auto beats = (float) (seconds * processor.tempo() / 60.0);
    for (auto& r : ringing)
    {
        r.inside -= beats;
        r.rings += juce::jmin (0.0f, r.inside); // it only lets go once the node is out
        r.inside = juce::jmax (0.0f, r.inside);
    }
    for (auto& m : misses)
        m.left -= (float) seconds;
    const auto active = shown.active.load();
    ringing.erase (std::remove_if (ringing.begin(), ringing.end(), [active] (const Ring& r) { return ! active || r.rings <= 0.0f; }), ringing.end());
    misses.erase (std::remove_if (misses.begin(), misses.end(), [] (const Miss& m) { return m.left <= 0.0f; }), misses.end());
    std::array<Hit, 128> hits;
    for (int i = 0, n = processor.takeHits (hits.data(), (int) hits.size()); i < n; ++i)
    {
        const auto& h = hits[(size_t) i];
        if (h.missed)
        {
            misses.push_back ({ h });
            continue;
        }
        ringing.erase (std::remove_if (ringing.begin(), ringing.end(), [&h] (const Ring& r) { return r.hit.node == h.node && r.hit.wire == h.wire; }), ringing.end());
        ringing.push_back ({ h, h.inside, h.rings });
        flashes[(size_t) h.wire] = { 1.0f, h.node };
        nodeFlashes[(size_t) h.node] = 1.0f;
    }
    repaint();
}

namespace
{
constexpr float beatPixels = 16.0f, longestBar = 96.0f; // how a note's length is drawn
constexpr float tabHeight = 20.0f, dashLength = 24.0f;
float barOf (double beats) { return juce::jlimit (2.0f, longestBar, (float) beats * beatPixels); }
}

// Across a rail is from its middle, right or down. Along it is from its loud end, at the top
// or the left.
struct Field::Band
{
    Band (const Field& f, const Wire& w)
        : upright (w.isUpright()), at (upright ? f.toScreen (w.middle(), 0.0f).x : f.toScreen (0.0f, w.middle()).y),
          half (w.half() * (upright ? f.scaleX() : f.scaleY())), length ((float) (upright ? f.getHeight() : f.getWidth())) {}
    juce::Point<float> point (float across, float along) const { return upright ? juce::Point<float> { at + across, along } : juce::Point<float> { along, at + across }; }
    juce::Rectangle<float> box (float across, float along, float wide, float deep) const { return { point (across, along), point (across + wide, along + deep) }; }
    float side (bool forward) const { return forward == upright ? 1.0f : -1.0f; } // that a hit comes from
    float place (const Field& f, float where) const { return upright ? f.toScreen (0.0f, where * 2.0f - 1.0f).y : f.toScreen (1.0f - where * 2.0f, 0.0f).x; }

    bool upright;
    float at, half, length;
};

// A see-through band between two lines. Chance is how much of each dash is solid. One
// arrowhead on each side it listens to, by the loud end.
void Field::paintRail (juce::Graphics& g, const Palette& p, const Wire& w, int index)
{
    const Band band (*this, w);
    const auto isPicked = index == pickedWire, isHovered = index == hovered.wire || index == held.wire;
    const auto from = band.length * (1.0f - grow);
    if (band.half > 0.0f)
    {
        g.setColour (p.lineStrong.withAlpha (isHovered ? 0.5f : 0.35f));
        g.fillRect (band.box (-band.half, from, 2.0f * band.half, band.length - from));
    }

    if (grow >= 1.0f)
    {
        g.setColour (isPicked ? p.cyan : p.dim);
        for (const auto forward : { false, true })
            if (w.direction == Direction::Both || (w.direction == Direction::Forward) == forward)
            {
                const auto side = band.side (forward), tip = side * (band.half + 4.0f), along = band.upright ? tabHeight + 14.0f : 140.0f;
                juce::Path arrow;
                arrow.addTriangle (band.point (tip, along), band.point (tip + side * 9.0f, along - 6.0f), band.point (tip + side * 9.0f, along + 6.0f));
                g.fillPath (arrow);
            }
    }

    // The notes on it: from the side the node came in to the other, and on past it by what's
    // left once the node is out.
    for (const auto& r : ringing)
        if (r.hit.wire == index)
        {
            const auto side = band.side (r.hit.forward), wide = 2.0f * band.half + barOf (r.rings), deep = 2.0f + 7.0f * r.hit.where;
            g.setColour (p.node[(size_t) r.hit.node]);
            g.fillRect (band.box (side > 0.0f ? band.half - wide : -band.half, band.place (*this, r.hit.where) - deep * 0.5f, wide, deep));
        }
    for (const auto& m : misses)
        if (m.hit.wire == index)
        {
            g.setColour (p.text.withMultipliedAlpha (juce::jlimit (0.0f, 1.0f, m.left)));
            g.drawRect (juce::Rectangle<float> (10.0f, 10.0f).withCentre (band.point (band.side (m.hit.forward) * band.half, band.place (*this, m.hit.where))), 1.5f);
        }

    g.setColour (isPicked ? p.cyan : p.text);
    const auto line = [&] (float across)
    {
        if (w.chance >= 1.0f)
            g.fillRect (band.box (across - 1.0f, from, 2.0f, band.length - from));
        else
            for (auto u = from; u < band.length; u += dashLength)
                g.fillRect (band.box (across - 1.0f, u, 2.0f, juce::jmin (dashLength * w.chance, band.length - u)));
    };
    line (-band.half);
    if (band.half > 0.0f)
        line (band.half);

    if (isPicked && grow >= 1.0f)
        for (const auto side : { -1.0f, 1.0f })
        {
            const auto big = (hovered.part == WirePart::LowEdge || hovered.part == WirePart::HighEdge) && hovered.wire == index;
            const auto size = big ? handleSize + 3.0f : handleSize;
            g.fillRect (juce::Rectangle<float> (size, size).withCentre (band.point (side * handleFrom (w, scaleX(), scaleY()), band.length * 0.5f + handlesAt * (band.upright ? scaleY() : scaleX()))));
        }
}

// What each rail plays, at its loud end, and how long its notes ring, as a bar. Those of
// rails that are close move apart.
void Field::paintTabs (juce::Graphics& g, const Palette& p, const Patch& patch)
{
    struct Tab { int wire; juce::Rectangle<float> box; float name, bar; };
    std::array<Tab, maxWires> tabs;
    const auto text = font (Face::Mono, 11.0f);
    const auto noteBeats = lengthBeats[(size_t) juce::jlimit (0, (int) lengthBeats.size() - 1, juce::roundToInt (processor.shownNotes()[NoteControl::Length]))];
    for (const auto upright : { true, false })
    {
        int count = 0;
        for (int i = 0; i < patch.wireCount; ++i)
        {
            const auto& w = patch.wires[(size_t) i];
            if (! w.isRail() || w.isUpright() != upright)
                continue;
            const auto name = juce::jmax (30.0f, juce::GlyphArrangement::getStringWidth (text, railName (w, false)) + 14.0f);
            const auto bar = barOf (w.part == Part::Melody ? noteBeats * std::exp2 ((double) w.stretch) : strikeBeats (patch.harmony, w.part) * strikeHold (patch.harmony, w.part, w.stretch));
            const Band band (*this, w);
            tabs[(size_t) count++] = { i, upright ? juce::Rectangle<float> (band.at - name * 0.5f, 0.0f, name + bar + 12.0f, tabHeight)
                                                  : juce::Rectangle<float> (0.0f, band.at - tabHeight * 0.5f, name + bar + 12.0f, tabHeight), name, bar };
        }
        const auto start = [upright] (const Tab& t) { return upright ? t.box.getX() : t.box.getY(); };
        const auto size = [upright] (const Tab& t) { return (upright ? t.box.getWidth() : t.box.getHeight()) + 2.0f; };
        const auto move = [upright] (Tab& t, float to) { t.box.setPosition (upright ? to : 0.0f, upright ? 0.0f : to); };
        std::sort (tabs.begin(), tabs.begin() + count, [&] (const Tab& a, const Tab& b) { return start (a) < start (b); });
        auto free = upright ? 0.0f : tabHeight + 2.0f; // the level ones stay under the others' row
        for (int i = 0; i < count; ++i)
        {
            move (tabs[(size_t) i], juce::jmax (free, start (tabs[(size_t) i])));
            free = start (tabs[(size_t) i]) + size (tabs[(size_t) i]);
        }
        free = (float) (upright ? getWidth() : getHeight());
        for (int i = count; --i >= 0;)
        {
            move (tabs[(size_t) i], juce::jmin (free - size (tabs[(size_t) i]) + 2.0f, start (tabs[(size_t) i])));
            free = start (tabs[(size_t) i]) - 2.0f;
        }

        g.setFont (text);
        for (int i = 0; i < count; ++i)
        {
            const auto& tab = tabs[(size_t) i];
            const auto& flash = flashes[(size_t) tab.wire];
            const auto colour = tab.wire == pickedWire ? p.cyan : p.text;
            const auto name = tab.box.withWidth (tab.name), cell = tab.box.withTrimmedLeft (tab.name);
            g.setColour (colour.interpolatedWith (p.node[(size_t) flash.node], flash.left));
            g.fillRect (name);
            g.setColour (p.sunk);
            g.fillRect (cell);
            g.drawText (railName (patch.wires[(size_t) tab.wire], false), name, juce::Justification::centred, false);
            g.setColour (tab.wire == pickedWire ? p.cyan : p.lineStrong);
            g.drawRect (cell);
            g.setColour (colour);
            g.fillRect (juce::Rectangle<float> (cell.getX() + 6.0f, cell.getCentreY() - 2.0f, tab.bar, 4.0f));
        }
    }
}

// One from an older project.
void Field::paintWire (juce::Graphics& g, const Palette& p, const Wire& w, int index)
{
    const auto soft = toScreen (w.softX, w.softY), loud = soft + (toScreen (w.loudX, w.loudY) - soft) * juce::jmax (0.001f, grow);
    const auto length = juce::jmax (1.0f, soft.getDistanceFrom (loud));
    const auto along = (loud - soft) / length;
    const juce::Point<float> across { -along.y, along.x };
    const auto& flash = flashes[(size_t) index];
    const auto isPicked = index == pickedWire, isHovered = index == hovered.wire || index == held.wire;

    // Thin at the soft end, thick at the loud one. Chance fades it.
    const auto still = (isPicked ? p.cyan : p.text).withMultipliedAlpha (0.35f + 0.65f * w.chance);
    const auto swell = flash.left * flash.left * 2.5f;
    juce::Path body;
    body.startNewSubPath (soft + across * (0.6f + swell));
    body.lineTo (loud + across * (2.6f + swell));
    body.lineTo (loud - across * (2.6f + swell));
    body.lineTo (soft - across * (0.6f + swell));
    body.closeSubPath();
    g.setColour (still.interpolatedWith (p.node[(size_t) flash.node], flash.left));
    g.fillPath (body);

    // Which way it plays, when only one: an arrow through the middle.
    if (w.direction != Direction::Both)
    {
        const auto middle = (soft + loud) * 0.5f;
        const auto way = w.direction == Direction::Forward ? -across : across; // screen y is upside down
        const auto tip = middle - way * 5.0f, base = tip - way * 8.0f;
        juce::Path arrow;
        arrow.addTriangle (tip, base + along * 5.0f, base - along * 5.0f);
        g.setColour (still);
        g.fillPath (arrow);
    }

    if (isPicked || isHovered)
    {
        g.setColour (isPicked ? p.cyan : p.text);
        for (const auto end : { soft, loud })
        {
            const auto big = isHovered && ((end == soft && hovered.part == WirePart::Soft) || (end == loud && hovered.part == WirePart::Loud));
            const auto box = juce::Rectangle<float> (big ? 11.0f : 8.0f, big ? 11.0f : 8.0f).withCentre (end);
            g.fillRect (box);
        }
    }

    // What it plays, when that isn't the melody, and what it adds, past the loud end.
    if ((w.pitch != 0 || w.part != Part::Melody) && grow >= 1.0f)
    {
        g.setColour (isPicked ? p.cyan : p.dim);
        g.setFont (font (Face::Mono, 11.0f));
        const auto isPart = w.part != Part::Melody;
        const auto at = juce::Rectangle<float> (! isPart ? 40.0f : w.pitch == 0 ? 46.0f : 76.0f, 14.0f).withCentre (loud + juce::Point<float> (along.x * (isPart ? 32.0f : 16.0f), along.y * 16.0f))
                            .constrainedWithin (getLocalBounds().toFloat().reduced (3.0f));
        g.drawText (railName (w, false), at, juce::Justification::centred, false);
    }
}

void Field::paintNodes (juce::Graphics& g, const Palette& p, const Patch& patch)
{
    const auto placed = [this] (int node, int ago)
    {
        const auto& at = trails[(size_t) node][(size_t) ((head - ago + trailLength) % trailLength)];
        return toScreen (at.x, at.y);
    };

    // The ribbon through them, in order. Bunches each have their own.
    if (patch.nodeCount > 1 && filled > 0)
    {
        juce::Path ribbon;
        ribbon.startNewSubPath (placed (0, 0));
        for (int n = 1; n < patch.nodeCount; ++n)
            if (patch.bunch <= 1 || patch.groupOf (n) == patch.groupOf (n - 1))
                ribbon.lineTo (placed (n, 0));
            else
                ribbon.startNewSubPath (placed (n, 0));
        g.setColour (p.lineStrong);
        g.strokePath (ribbon, juce::PathStrokeType (1.0f));
    }

    constexpr int bands = 4;
    for (int n = 0; n < patch.nodeCount && filled > 0; ++n)
    {
        const auto muted = patch.nodes[(size_t) n].muted;
        const auto colour = p.node[(size_t) n].withMultipliedAlpha (muted ? 0.35f : 1.0f);
        for (int b = 0; b < bands; ++b)
        {
            juce::Path trail;
            auto drawing = false;
            const auto first = b * trailLength / bands, last = juce::jmin (filled - 1, (b + 1) * trailLength / bands);
            for (int ago = first; ago < last; ++ago)
            {
                const auto from = placed (n, ago), to = placed (n, ago + 1);
                if (from.getDistanceFrom (to) > 90.0f) // it jumped
                {
                    drawing = false;
                    continue;
                }
                if (! drawing)
                    trail.startNewSubPath (from);
                trail.lineTo (to);
                drawing = true;
            }
            g.setColour (colour.withMultipliedAlpha (0.55f * (1.0f - (float) b / bands)));
            g.strokePath (trail, juce::PathStrokeType (2.0f));
        }
        const auto lit = n == litNode || n == nodeUnder;
        const auto size = 10.0f + 7.0f * nodeFlashes[(size_t) n];
        const auto box = juce::Rectangle<float> (size, size).withCentre (placed (n, 0));
        g.setColour (colour);
        if (muted)
            g.drawRect (box, 1.5f);
        else
            g.fillRect (box);
        if (lit)
        {
            g.setColour (p.text);
            g.drawRect (box.expanded (4.0f), 1.5f);
        }
    }
}

void Field::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    const auto& patch = drawn;
    g.fillAll (p.sunk);
    g.setColour (p.line.withMultipliedAlpha (0.7f));
    for (const auto at : { -0.5f, 0.0f, 0.5f })
    {
        const auto s = toScreen (at, at);
        g.fillRect (juce::roundToInt (s.x), 0, 1, getHeight());
        g.fillRect (0, juce::roundToInt (s.y), getWidth(), 1);
    }
    g.setColour (p.line);
    g.drawRect (getLocalBounds());
    const auto paintOne = [&] (int i)
    {
        const auto& w = patch.wires[(size_t) i];
        w.isRail() ? paintRail (g, p, w, i) : paintWire (g, p, w, i);
    };
    for (int i = 0; i < patch.wireCount; ++i)
        if (i != pickedWire)
            paintOne (i);
    if (pickedWire >= 0 && pickedWire < patch.wireCount) // over the others, so its handles can be seen
        paintOne (pickedWire);
    if (grow >= 1.0f)
        paintTabs (g, p, patch);
    paintNodes (g, p, patch);
}

//== By hand

void Field::mouseMove (const juce::MouseEvent& e)
{
    const auto patch = processor.shownPatch();
    const auto at = toField (e.position);
    hovered = grabAt (patch, at.x, at.y, scaleX(), scaleY(), reach, pickedWire);
    nodeUnder = -1;
    for (int n = 0; n < patch.nodeCount; ++n)
    {
        const auto& t = trails[(size_t) n][(size_t) head];
        if (toScreen (t.x, t.y).getDistanceFrom (e.position) < 10.0f)
            nodeUnder = n;
    }
    const auto onEdge = hovered.part == WirePart::LowEdge || hovered.part == WirePart::HighEdge;
    setMouseCursor (onEdge ? (patch.wires[(size_t) hovered.wire].isUpright() ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::UpDownResizeCursor)
                    : hovered.part == WirePart::None ? juce::MouseCursor::NormalCursor
                    : hovered.part == WirePart::Body ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::CrosshairCursor);
}

void Field::mouseExit (const juce::MouseEvent&)
{
    hovered = {};
    nodeUnder = -1;
}

void Field::mouseDown (const juce::MouseEvent& e)
{
    const auto at = toField (e.position);
    const auto patch = processor.shownPatch();
    held = grabAt (patch, at.x, at.y, scaleX(), scaleY(), reach, pickedWire);
    heldFrom = at;
    if (held.wire >= 0)
        heldWire = patch.wires[(size_t) held.wire];
    pick (held.wire);
}

void Field::mouseDrag (const juce::MouseEvent& e)
{
    if (held.wire < 0)
        return;
    const auto at = toField (e.position);
    processor.edit ([&] (Patch& p)
    {
        if (held.wire >= p.wireCount)
            return;
        auto& w = p.wires[(size_t) held.wire];
        const auto dx = at.x - heldFrom.x, dy = at.y - heldFrom.y;
        if (held.part == WirePart::Soft || held.part == WirePart::Loud)
            return moveEnd (w, held.part, at.x, at.y);
        // From where it was picked up, so it comes back from the edge.
        w.softX = heldWire.softX;
        w.softY = heldWire.softY;
        w.loudX = heldWire.loudX;
        w.loudY = heldWire.loudY;
        w.width = heldWire.width;
        if (held.part == WirePart::Body)
            moveBody (w, dx, dy);
        else
            setWidth (w, w.width + (held.part == WirePart::HighEdge ? 2.0f : -2.0f) * (w.isUpright() ? dx : dy));
    });
}

void Field::mouseUp (const juce::MouseEvent&) { held = {}; }

void Field::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto at = toField (e.position);
    if (grabAt (processor.shownPatch(), at.x, at.y, scaleX(), scaleY(), reach, pickedWire).wire >= 0)
        return;
    int added = -1;
    processor.edit ([&] (Patch& p) { added = addWire (p, at.x); });
    if (added >= 0)
        pick (added);
}

} // namespace fd17
