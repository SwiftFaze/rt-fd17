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
        drawn = processor.shownPatch();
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
    std::array<Hit, 128> hits;
    for (int i = 0, n = processor.takeHits (hits.data(), (int) hits.size()); i < n; ++i)
    {
        const auto& h = hits[(size_t) i];
        flashes[(size_t) h.wire] = { 1.0f, h.node };
        nodeFlashes[(size_t) h.node] = 1.0f;
    }
    repaint();
}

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
    if (const auto part = w.part == Part::Melody ? juce::String() : juce::String (w.part == Part::Chord ? "CHORD" : "BASS");
        (w.pitch != 0 || part.isNotEmpty()) && grow >= 1.0f)
    {
        g.setColour (isPicked ? p.cyan : p.dim);
        g.setFont (font (Face::Mono, 11.0f));
        const auto at = juce::Rectangle<float> (part.isEmpty() ? 40.0f : w.pitch == 0 ? 46.0f : 76.0f, 14.0f).withCentre (loud + juce::Point<float> (along.x * (part.isEmpty() ? 16.0f : 32.0f), along.y * 16.0f))
                            .constrainedWithin (getLocalBounds().toFloat().reduced (3.0f));
        const auto adds = w.pitch == 0 ? juce::String() : (w.pitch > 0 ? "+" : "") + juce::String (w.pitch);
        g.drawText ((part + " " + adds).trim(), at, juce::Justification::centred, false);
    }
}

void Field::paintNodes (juce::Graphics& g, const Palette& p, const Patch& patch)
{
    const auto placed = [this] (int node, int ago)
    {
        const auto& at = trails[(size_t) node][(size_t) ((head - ago + trailLength) % trailLength)];
        return toScreen (at.x, at.y);
    };

    // The ribbon through them, in order.
    if (patch.nodeCount > 1 && filled > 0)
    {
        juce::Path ribbon;
        ribbon.startNewSubPath (placed (0, 0));
        for (int n = 1; n < patch.nodeCount; ++n)
            ribbon.lineTo (placed (n, 0));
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
    for (int i = 0; i < patch.wireCount; ++i)
        paintWire (g, p, patch.wires[(size_t) i], i);
    paintNodes (g, p, patch);
}

//== By hand

void Field::mouseMove (const juce::MouseEvent& e)
{
    const auto patch = processor.shownPatch();
    const auto at = toField (e.position);
    hovered = grabAt (patch, at.x, at.y, scaleX(), scaleY(), reach);
    nodeUnder = -1;
    for (int n = 0; n < patch.nodeCount; ++n)
    {
        const auto& t = trails[(size_t) n][(size_t) head];
        if (toScreen (t.x, t.y).getDistanceFrom (e.position) < 10.0f)
            nodeUnder = n;
    }
    setMouseCursor (hovered.part == WirePart::None ? juce::MouseCursor::NormalCursor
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
    held = grabAt (patch, at.x, at.y, scaleX(), scaleY(), reach);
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
        if (held.part == WirePart::Body) // from where it was picked up, so it comes back from the edge
        {
            w.softX = heldWire.softX;
            w.softY = heldWire.softY;
            w.loudX = heldWire.loudX;
            w.loudY = heldWire.loudY;
            moveBody (w, at.x - heldFrom.x, at.y - heldFrom.y);
        }
        else
            moveEnd (w, held.part, at.x, at.y);
    });
}

void Field::mouseUp (const juce::MouseEvent&) { held = {}; }

void Field::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto at = toField (e.position);
    if (grabAt (processor.shownPatch(), at.x, at.y, scaleX(), scaleY(), reach).wire >= 0)
        return;
    int added = -1;
    processor.edit ([&] (Patch& p) { added = addWire (p, at.x, at.y); });
    if (added >= 0)
        pick (added);
}

} // namespace fd17
