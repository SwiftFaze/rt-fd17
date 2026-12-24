// How the field is drawn. What happens in it is in Field.cpp.

#include "FieldLine.h"

namespace fd17
{

namespace
{
constexpr float nearZ = -Camera::halfDeep, farZ = Camera::halfDeep;
constexpr float dashLength = 22.0f, beatPixels = 12.0f, longestBar = 48.0f; // chance, and a note's length on a tag
constexpr float tagHeight = 18.0f;

float faded (float v) { return juce::jlimit (0.0f, 1.0f, v); }

// A cloud thicker towards its middle, the same every time.
struct Cloud
{
    static constexpr int size = 400;
    Cloud()
    {
        Rng rng (0xd07);
        for (auto& d : dots)
        {
            const auto turn = rng.uniform() * juce::MathConstants<float>::twoPi, out = rng.uniform();
            d = { std::cos (turn) * out * out, std::sin (turn) * out * out };
        }
    }
    std::array<juce::Point<float>, size> dots;
};
const Cloud cloud;

juce::Rectangle<float> square (juce::Point<float> middle, float half) { return juce::Rectangle<float> (2.0f * half, 2.0f * half).withCentre (middle); }

void drawPath (juce::Graphics& g, const std::vector<juce::Point<float>>& points, float thickness, juce::Colour colour)
{
    if (points.size() < 2)
        return;
    juce::Path p;
    p.startNewSubPath (points.front());
    for (size_t i = 1; i < points.size(); ++i)
        p.lineTo (points[i]);
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (thickness));
}

// How long a rail's notes ring, in beats.
double ringOf (const Patch& p, const Wire& w, const NoteControls& notes)
{
    if (w.part != Part::Melody)
        return strikeBeats (p.harmony, w.part) * strikeHold (p.harmony, w.part, w.stretch);
    return lengthBeats[(size_t) juce::jlimit (0, (int) lengthBeats.size() - 1, juce::roundToInt (notes[NoteControl::Length]))] * std::exp2 ((double) w.stretch);
}
}

// More and wider when louder. Over eight bars they fade, and thin out. draw takes each dot, along
// the rail and into the depth.
template <typename Draw>
void Field::eachDot (const Played& k, Draw&& draw)
{
    const auto wide = 26.0f + 64.0f * k.velocity;
    const auto count = juce::roundToInt ((20.0f + 50.0f * k.velocity) * (1.0f - 0.6f * k.age / dotsLast));
    for (int i = 0, from = k.serial * 37 % (Cloud::size - 70); i < count; ++i)
        draw (cloud.dots[(size_t) (from + i)] * wide);
}

float Field::dotStrength (const Played& k) { return (k.isSounding() ? 1.0f : 0.7f) * std::pow (juce::jmax (0.0f, 1.0f - k.age / dotsLast), 1.8f); }

template <typename Map>
void Field::paintDotsOf (juce::Graphics& g, const Played& k, juce::Colour colour, Map&& map)
{
    juce::RectangleList<float> dots;
    eachDot (k, [&] (Point2 dot) { dots.addWithoutMerging (square (map (dot), 0.85f)); });
    g.setColour (colour.withMultipliedAlpha (dotStrength (k)));
    g.fillRectList (dots);
}

// The box's far sides, with numbers that mean something: velocity up the side, notes along
// the depth.
void Field::paintBox (juce::Graphics& g, const Palette& p) const
{
    constexpr auto w = Camera::halfWide, h = Camera::halfHigh;
    const auto side = camera.farSide(), nearSide = -side, floor = camera.farFloor();
    Strokes grid, frame;
    const auto line = [this] (Strokes& s, Place a, Place b) { s.line (at (a), at (b)); };
    for (int i = 0; i <= 8; ++i)
    {
        const auto t = (float) i / 4.0f - 1.0f, x = w * t, y = h * t, z = farZ * t;
        line (grid, { x, -h, farZ }, { x, h, farZ });
        line (grid, { -w, y, farZ }, { w, y, farZ });
        line (grid, { x, floor, nearZ }, { x, floor, farZ });
        line (grid, { -w, floor, z }, { w, floor, z });
        line (grid, { side, -h, z }, { side, h, z });
        line (grid, { side, y, nearZ }, { side, y, farZ });
    }
    grid.draw (g, p.line.withMultipliedAlpha (0.9f * railsShown));
    line (frame, { -w, h, farZ }, { w, h, farZ });
    line (frame, { side, h, nearZ }, { side, h, farZ });
    line (frame, { side, floor, nearZ }, { side, floor, farZ });
    line (frame, { -w, floor, farZ }, { w, floor, farZ });
    line (frame, { -w, floor, nearZ }, { w, floor, nearZ });
    line (frame, { side, -h, farZ }, { side, h, farZ });
    line (frame, { nearSide, floor, nearZ }, { nearSide, floor, farZ });
    frame.draw (g, p.lineStrong.withMultipliedAlpha (railsShown));

    if (looksAt.depth < 0.3f) // seen from the front, there's no side to write on
        return;
    const auto colour = p.dim.withMultipliedAlpha (railsShown);
    const auto out = nearSide > 0.0f ? 1.0f : -1.0f;
    const auto label = [&] (const juce::String& text, Place where, float dx, float dy)
    {
        drawSmall (g, text, juce::Rectangle<float> (40.0f, 12.0f).withCentre (at (where) + Point2 (dx, dy)), colour, juce::Justification::centred, 9.0f);
    };
    for (int i = 0; i <= 4; ++i)
    {
        const auto t = (float) i / 4.0f;
        label (juce::String (juce::roundToInt (t * 127.0f)), { nearSide, h * (2.0f * t - 1.0f), farZ }, out * 16.0f, 0.0f);
        const auto highest = highestStep (drawn.scale);
        const auto note = foldToMidi (drawn.root + stepToSemitones (drawn.scale, juce::roundToInt ((1.0f - 2.0f * t) * (float) highest)));
        label (noteName (note), { nearSide, floor, farZ * (2.0f * t - 1.0f) }, out * 20.0f, 14.0f);
    }
}

// A rail is a slab through the whole depth: see-through, its front edges the strongest. Chance
// is how much of each dash on them is solid.
void Field::paintRail (juce::Graphics& g, const Palette& p, int index) const
{
    const auto& w = drawn.wires[(size_t) index];
    const auto isPicked = index == pickedWire, isUnder = under.kind == Kind::Rail && under.index == index;
    const auto flash = flashes[(size_t) index];
    const auto colour = (isPicked || isUnder ? p.text : p.mid).withMultipliedAlpha (railsShown);
    const Line line (w);
    Strokes edges, rest, ends, back;
    juce::Path faces;
    for (const auto side : { -line.half, line.half })
    {
        const Point2 q[] { at (line.at (side, 0.0f, nearZ)), at (line.at (side, grow, nearZ)), at (line.at (side, grow, farZ)), at (line.at (side, 0.0f, farZ)) };
        faces.addQuadrilateral (q[0].x, q[0].y, q[1].x, q[1].y, q[2].x, q[2].y, q[3].x, q[3].y);
        for (int i = 1; i < 4; ++i)
            rest.line (q[i], q[(i + 1) % 4]);
        edges.dashed (q[0], q[1], isPicked ? 2.5f : 1.6f, dashLength * w.chance, w.chance >= 1.0f ? 0.0f : dashLength);
        if (line.half <= 0.0f)
            break;
    }
    if (line.half > 0.0f)
        for (const auto up : { 0.0f, grow })
        {
            ends.line (at (line.at (-line.half, up, nearZ)), at (line.at (line.half, up, nearZ)));
            back.line (at (line.at (-line.half, up, farZ)), at (line.at (line.half, up, farZ)));
        }
    g.setColour ((flash > 0.02f ? p.red : p.text).withMultipliedAlpha (((isPicked ? 0.1f : 0.05f) + 0.09f * flash) * railsShown));
    g.fillPath (faces);
    rest.draw (g, colour.withMultipliedAlpha (0.5f));
    back.draw (g, colour.withMultipliedAlpha (0.35f));
    ends.draw (g, colour);
    edges.draw (g, colour);
}

// Thousands of dots, straight into an image of their own: Direct2D takes far longer over them one
// by one. Its pixels are the screen's.
void Field::paintDots (juce::Graphics& g, const Palette& p)
{
    constexpr auto w = Camera::halfWide, h = Camera::halfHigh;
    const auto scale = juce::jlimit (0.5f, 3.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const auto wide = (int) std::ceil ((float) getWidth() * scale), high = (int) std::ceil ((float) getHeight() * scale);
    if (dotLayer.getWidth() != wide || dotLayer.getHeight() != high)
        dotLayer = juce::Image (juce::Image::ARGB, wide, high, true, juce::SoftwareImageType());
    else
        dotLayer.clear (dotLayer.getBounds());
    {
        juce::Image::BitmapData pixels (dotLayer, juce::Image::BitmapData::readWrite);
        const auto size = 1.7f * scale;
        const auto cover = [size] (float from, int pixel) { return juce::jmax (0.0f, juce::jmin (from + size, (float) pixel + 1.0f) - juce::jmax (from, (float) pixel)); };
        for (const auto& k : played)
        {
            if (k.hit.node >= drawn.nodeCount)
                continue;
            const auto depth = depthOf (k.hit.node);
            const auto colour = p.node[(size_t) k.hit.node].withMultipliedAlpha (dotStrength (k));
            eachDot (k, [&] (Point2 dot)
            {
                const auto on = k.where + k.along * dot.x;
                const auto c = at ({ juce::jlimit (-w, w, on.x), juce::jlimit (-h, h, on.y), juce::jlimit (nearZ, farZ, depth + dot.y) }) * scale - Point2 (size, size) * 0.5f;
                for (int y = (int) std::floor (c.y); (float) y < c.y + size; ++y)
                    for (int x = (int) std::floor (c.x); (float) x < c.x + size; ++x)
                        if (x >= 0 && y >= 0 && x < wide && y < high)
                            reinterpret_cast<juce::PixelARGB*> (pixels.getPixelPointer (x, y))->blend (colour.withMultipliedAlpha (cover (c.x, x) * cover (c.y, y)).getPixelARGB());
            });
        }
    }
    g.setOpacity (1.0f);
    g.drawImageTransformed (dotLayer, juce::AffineTransform::scale (1.0f / scale));
}

// Where a node has just been, and its shadow on the floor and two walls, which goes with the box.
void Field::paintTrail (juce::Graphics& g, const Palette& p, int node) const
{
    const auto z = depthOf (node);
    const auto& mine = trails[(size_t) node];
    const auto colour = p.node[(size_t) node].withMultipliedAlpha (drawn.nodes[(size_t) node].muted ? 0.25f : 1.0f);
    constexpr int bands = 4;
    for (int b = 0; b < bands; ++b)
    {
        Strokes trail;
        for (int ago = b * trailLength / bands, last = juce::jmin (filled - 1, (b + 1) * trailLength / bands); ago < last; ++ago)
        {
            const auto from = mine[(size_t) ((head - ago + trailLength) % trailLength)], to = mine[(size_t) ((head - ago - 1 + trailLength) % trailLength)];
            if (from.getDistanceFrom (to) < 90.0f) // or it jumped
                trail.line (at ({ from.x, from.y, z }), at ({ to.x, to.y, z }));
        }
        trail.draw (g, colour.withMultipliedAlpha (0.55f * (1.0f - (float) b / bands)));
    }

    if (looksAt.depth < 0.3f || railsShown < 0.01f)
        return;
    const auto now = placeOf (node);
    const auto floor = camera.farFloor(), side = camera.farSide();
    Strokes threads, shadows;
    for (const auto to : { Place { now.x, floor, z }, Place { now.x, now.y, farZ }, Place { side, now.y, z } })
        threads.dashed (at (now), at (to), 1.0f, 1.0f, 5.0f);
    constexpr float u = 4.0f;
    const Place corners[3][4] { { { now.x - u, floor, z - u }, { now.x + u, floor, z - u }, { now.x + u, floor, z + u }, { now.x - u, floor, z + u } },
                                { { now.x - u, now.y - u, farZ }, { now.x + u, now.y - u, farZ }, { now.x + u, now.y + u, farZ }, { now.x - u, now.y + u, farZ } },
                                { { side, now.y - u, z - u }, { side, now.y + u, z - u }, { side, now.y + u, z + u }, { side, now.y - u, z + u } } };
    for (const auto& c : corners)
        for (int i = 0; i < 4; ++i)
            shadows.line (at (c[i]), at (c[(i + 1) % 4]));
    threads.draw (g, colour.withMultipliedAlpha (0.4f * railsShown));
    shadows.draw (g, colour.withMultipliedAlpha (0.6f * railsShown));
}

void Field::paintNotes (juce::Graphics& g, const Palette& p) const
{
    std::vector<Point2> line;
    for (const auto& k : played)
        if (k.isSounding() && k.hit.node < drawn.nodeCount)
        {
            const auto z = depthOf (k.hit.node);
            line.clear();
            for (const auto& q : k.path)
                line.push_back (at ({ q.x, q.y, z }));
            drawPath (g, line, 1.5f + 3.5f * k.velocity, p.node[(size_t) k.hit.node].withMultipliedAlpha (faded (k.left())));
        }
}

void Field::paintMisses (juce::Graphics& g, const Palette& p) const
{
    for (const auto& m : misses)
        if (m.node < drawn.nodeCount)
        {
            const auto c = at ({ m.where.x, m.where.y, depthOf (m.node) });
            Strokes cross;
            cross.line (c + Point2 (-4.0f, -4.0f), c + Point2 (4.0f, 4.0f));
            cross.line (c + Point2 (4.0f, -4.0f), c + Point2 (-4.0f, 4.0f));
            cross.draw (g, p.text.withMultipliedAlpha (railsShown * (1.0f - m.age / 8.0f)));
        }
}

float Field::sizeOf (int node) const { return (1.7f + 1.1f * (0.5f - depthOf (node) / (2.0f * Camera::halfDeep))) * (alone ? 1.35f : 1.0f); } // nearer is bigger

// An outlined square. It fills while its note sounds, and each hit throws off a bigger outline.
void Field::paintNode (juce::Graphics& g, const Palette& p, int node, Point2 where, float size, bool big) const
{
    const auto muted = drawn.nodes[(size_t) node].muted;
    const auto colour = p.node[(size_t) node].withMultipliedAlpha (muted ? 0.35f : 1.0f);
    const auto* last = muted ? nullptr : lastOn (node);
    const auto* sounding = soundingOn (node);
    const auto half = last != nullptr ? size * (1.0f + 0.5f * std::exp (-4.0f * last->age) * last->velocity) : size;
    g.setColour (p.sunk);
    g.fillRect (square (where, half));
    if (sounding != nullptr)
    {
        g.setColour (colour.withMultipliedAlpha (sounding->inside > 0.0f ? 1.0f : 0.25f + 0.75f * faded (sounding->left())));
        g.fillRect (square (where, half));
    }
    g.setColour (colour);
    g.drawRect (square (where, half + 0.55f), 1.1f);
    if (last != nullptr && last->age < 1.1f)
    {
        const auto left = 1.0f - last->age / 1.1f;
        g.setColour (colour.withMultipliedAlpha (left));
        g.drawRect (square (where, half + (6.0f + 12.0f * last->velocity) * (1.0f - left * left)), 1.2f);
    }
    if (node == litNode && ! big)
    {
        g.setColour (p.text);
        g.drawRect (square (where, half + 6.0f), 1.0f);
    }
    if (sounding != nullptr && sounding->age < 2.0f && ! big && node != lockedNode)
        drawSmall (g, sounding->name.upToFirstOccurrenceOf (" ", false, false), { where.x + half + 7.0f, where.y - half - 9.0f, 40.0f, 12.0f }, p.text, juce::Justification::centredLeft, 10.0f);
}

// What each rail plays, at its loud end, and how long its notes ring, as a bar. Those of rails
// that are close move apart.
void Field::placeTags()
{
    const auto text = font (Face::Mono, 11.0f);
    const auto notes = processor.shownNotes();
    std::array<int, maxWires> order;
    const auto right = juce::jmin ((float) getWidth(), shownWidth) - 4.0f; // short of the boxes at the side
    for (const auto isAcross : { false, true })
    {
        int count = 0;
        for (int i = 0; i < drawn.wireCount; ++i)
        {
            const auto& w = drawn.wires[(size_t) i];
            if (w.isLevel() != isAcross)
                continue;
            auto& tag = tags[(size_t) i];
            tag.name = juce::jmax (28.0f, juce::GlyphArrangement::getStringWidth (text, railName (w, false)) + 10.0f);
            tag.bar = juce::jlimit (2.0f, longestBar, beatPixels * (float) ringOf (drawn, w, notes));
            const auto wide = tag.name + tag.bar + 10.0f;
            const Line line (w);
            const auto fromLeft = ! w.isLevel() || looksAt.yaw >= -0.01f;
            const auto end = at (line.at (0.0f, fromLeft ? 1.0f : 0.0f, nearZ));
            const auto left = w.isLevel() ? (fromLeft ? -10.0f : 10.0f - wide) : -wide * 0.5f;
            tag.box = { juce::jlimit (4.0f, right - wide, end.x + left), juce::jlimit (4.0f, (float) getHeight() - 22.0f, end.y + (w.isLevel() ? -9.0f : -22.0f)), wide, tagHeight };
            order[(size_t) count++] = i;
        }
        const auto start = [&] (int i) { const auto& b = tags[(size_t) i].box; return isAcross ? b.getY() : b.getX(); };
        const auto size = [&] (int i) { const auto& b = tags[(size_t) i].box; return (isAcross ? b.getHeight() : b.getWidth()) + 2.0f; };
        const auto move = [&] (int i, float to) { auto& b = tags[(size_t) i].box; isAcross ? b.setY (to) : b.setX (to); };
        std::sort (order.begin(), order.begin() + count, [&] (int a, int b) { return start (a) < start (b); });
        for (int k = 1; k < count; ++k)
            move (order[(size_t) k], juce::jmax (start (order[(size_t) k]), start (order[(size_t) k - 1]) + size (order[(size_t) k - 1])));
        auto free = isAcross ? (float) getHeight() - 2.0f : right + 2.0f;
        for (int k = count; --k >= 0;)
        {
            move (order[(size_t) k], juce::jmin (start (order[(size_t) k]), free - size (order[(size_t) k])));
            free = start (order[(size_t) k]);
        }
    }
}

void Field::paintTag (juce::Graphics& g, const Palette& p, int index) const
{
    const auto& w = drawn.wires[(size_t) index];
    const auto& tag = tags[(size_t) index];
    const auto isPicked = index == pickedWire;
    const auto flash = flashes[(size_t) index];
    const Line line (w);
    const auto colour = (isPicked ? p.text : p.mid).withMultipliedAlpha (railsShown);

    // One arrow on a rail that only listens to one side, by the loud end.
    if (w.direction != Direction::Both)
    {
        const auto side = w.direction == Direction::Forward ? 1.0f : -1.0f, up = w.isLevel() ? 0.8f : 0.9f;
        const auto spot = [&] (float out, float along) { return at (line.at (side * (line.half + out), up + along / line.soft.getDistanceFrom (line.loud), nearZ)); };
        const auto tip = spot (5.0f, 0.0f), a = spot (20.0f, 10.0f), b = spot (20.0f, -10.0f);
        juce::Path arrow;
        arrow.addTriangle (tip, a, b);
        g.setColour (colour);
        g.fillPath (arrow);
    }

    g.setColour (p.sunk.withMultipliedAlpha (railsShown));
    g.fillRect (tag.box);
    const auto name = tag.box.withWidth (tag.name);
    if (isPicked || flash > 0.05f)
    {
        g.setColour (isPicked ? colour : p.red.withMultipliedAlpha (flash * railsShown));
        g.fillRect (name);
    }
    g.setColour (colour);
    g.drawRect (tag.box, 1.0f);
    drawSmall (g, railName (w, false), name, (isPicked ? p.on : p.text).withMultipliedAlpha (railsShown), juce::Justification::centred);
    g.setColour (p.red.withMultipliedAlpha (railsShown));
    g.fillRect (name.getRight() + 5.0f, tag.box.getY() + 8.0f, tag.bar, 2.0f);

    if (isPicked)
        for (const auto side : { -1, 1 })
        {
            const auto isUnder = (under.kind == Kind::Handle || under.kind == Kind::End) && under.side == side;
            const auto handle = square (handleOnScreen (index, side), 6.0f);
            g.setColour ((isUnder ? p.text : p.sunk).withMultipliedAlpha (railsShown));
            g.fillRect (handle);
            g.setColour (colour);
            g.drawRect (handle, 2.0f);
        }
}

//== Close-ups

void Field::paintGrid (juce::Graphics& g, const Palette& p, juce::Rectangle<float> r, Point2 middle, float scale) const
{
    const float apart = 18.0f;
    g.setColour (p.sunk);
    g.fillRect (r);
    const auto first = [apart] (float origin, float from) { return origin + std::ceil ((from - origin) / apart) * apart; };
    const Point2 origin { r.getCentreX() - middle.x * scale, r.getCentreY() + middle.y * scale };
    g.setColour (p.line);
    for (auto x = first (origin.x, r.getX()); x < r.getRight(); x += apart)
        g.fillRect (x, r.getY(), 1.0f, r.getHeight());
    for (auto y = first (origin.y, r.getY()); y < r.getBottom(); y += apart)
        g.fillRect (r.getX(), y, r.getWidth(), 1.0f);
}

// The last three notes, where they were played.
void Field::paintPlayed (juce::Graphics& g, const Palette& p) const
{
    constexpr float scale = 0.75f;
    for (int i = 0; i < juce::jmin ((int) mostRecent, (int) played.size()); ++i)
    {
        const auto& k = played[played.size() - 1 - (size_t) i];
        if (k.hit.node >= drawn.nodeCount || k.hit.wire >= drawn.wireCount)
            continue;
        const auto box = playedBox (i);
        const auto own = p.node[(size_t) k.hit.node], colour = k.isSounding() ? own : p.mid;
        const auto from = at ({ k.where.x, k.where.y, depthOf (k.hit.node) });
        Strokes lead;
        lead.line (from, { box.getX() - 22.0f, box.getCentreY() });
        lead.line ({ box.getX() - 22.0f, box.getCentreY() }, { box.getX(), box.getCentreY() });
        lead.draw (g, colour.withMultipliedAlpha (k.isSounding() ? 0.9f : 0.5f));
        {
            const juce::Graphics::ScopedSaveState saved (g);
            g.reduceClipRegion (box.toNearestInt());
            const auto on = [&] (Point2 q) { return Point2 (box.getCentreX() + (q.x - k.where.x) * scale, box.getCentreY() - (q.y - k.where.y) * scale); };
            paintGrid (g, p, box, k.where, scale);
            const Line line (drawn.wires[(size_t) k.hit.wire]);
            Strokes edges;
            for (const auto side : { -line.half, line.half })
                edges.line (on (line.at (side, 0.0f)), on (line.at (side, 1.0f)));
            edges.draw (g, p.text.withMultipliedAlpha (0.8f));
            std::vector<Point2> way;
            for (const auto& q : k.before)
                if (q.getDistanceFrom (k.where) < 90.0f)
                    way.push_back (on (q));
            way.push_back (on (k.where));
            drawPath (g, way, 1.0f, own.withMultipliedAlpha (0.6f));
            way.clear();
            for (const auto& q : k.path)
                way.push_back (on (q));
            drawPath (g, way, 1.5f + 4.0f * k.velocity, own.withMultipliedAlpha (k.isSounding() ? 1.0f : 0.35f));
            paintDotsOf (g, k, own, [&] (Point2 dot) { return on (k.where + dot * 0.35f); });
        }
        g.setColour (k.isSounding() ? own : p.lineStrong);
        g.drawRect (box, 1.0f);
        const auto label = juce::Rectangle<float> (box.getX(), box.getBottom() + 4.0f, box.getWidth(), 16.0f);
        drawSmall (g, k.name, label, p.text, juce::Justification::centredLeft);
        drawSmall (g, juce::String (k.hit.velocity), label, p.dim, juce::Justification::centredRight);
    }
}

void Field::paintTarget (juce::Graphics& g, juce::Rectangle<float> r) const
{
    if (lockedNode < 0)
        return;
    const auto& p = paletteOf (*this);
    const auto away = 1.0f - locking();
    const auto scale = 1.1f * (1.0f - 0.72f * away * away * away);
    const auto place = placeOf (lockedNode);
    const Point2 now { place.x, place.y }, middle = r.getCentre();
    const auto own = p.node[(size_t) lockedNode];
    const auto on = [&] (Point2 q) { return Point2 (middle.x + (q.x - now.x) * scale, middle.y - (q.y - now.y) * scale); };
    const juce::Graphics::ScopedSaveState saved (g);
    g.reduceClipRegion (r.toNearestInt());
    paintGrid (g, p, r, now, scale);
    Strokes edges, trail, sight;
    for (int i = 0; i < drawn.wireCount; ++i)
    {
        const Line line (drawn.wires[(size_t) i]);
        for (const auto side : { -line.half, line.half })
            edges.line (on (line.at (side, 0.0f)), on (line.at (side, 1.0f)));
    }
    edges.draw (g, p.text.withMultipliedAlpha (0.8f));
    const auto& mine = trails[(size_t) lockedNode];
    for (int ago = 0; ago < filled - 1; ++ago)
    {
        const auto from = mine[(size_t) ((head - ago + trailLength) % trailLength)], to = mine[(size_t) ((head - ago - 1 + trailLength) % trailLength)];
        if (from.getDistanceFrom (to) < 90.0f)
            trail.line (on (from), on (to));
    }
    trail.draw (g, own.withMultipliedAlpha (0.6f));
    std::vector<Point2> way;
    for (const auto& k : played)
        if (k.hit.node == lockedNode && k.age < 6.0f)
        {
            way.clear();
            for (const auto& q : k.path)
                way.push_back (on (q));
            drawPath (g, way, 1.5f + 4.0f * k.velocity, own.withMultipliedAlpha (k.isSounding() ? 1.0f : 0.35f));
            paintDotsOf (g, k, own, [&] (Point2 dot) { return on (k.where + dot * 0.35f); });
        }
    paintNode (g, p, lockedNode, middle, 4.5f, true);
    const auto half = 14.0f + 50.0f * away;
    sight.corners (square (middle, half), 9.0f, 1.0f);
    sight.draw (g, p.red);
    Strokes cross;
    cross.line ({ r.getX(), middle.y }, { middle.x - half - 6.0f, middle.y });
    cross.line ({ middle.x + half + 6.0f, middle.y }, { r.getRight(), middle.y });
    cross.line ({ middle.x, r.getY() }, { middle.x, middle.y - half - 6.0f });
    cross.line ({ middle.x, middle.y + half + 6.0f }, { middle.x, r.getBottom() });
    cross.draw (g, p.red.withAlpha (0.5f));
}

void Field::paintWall (juce::Graphics& g, juce::Rectangle<float> r) const
{
    const auto& p = paletteOf (*this);
    const juce::Graphics::ScopedSaveState saved (g);
    g.reduceClipRegion (r.toNearestInt());
    g.setColour (p.sunk);
    g.fillRect (r);
    g.setColour (p.line);
    for (int i = 1; i < 4; ++i)
    {
        g.fillRect (r.getX() + r.getWidth() * (float) i / 4.0f, r.getY(), 1.0f, r.getHeight());
        g.fillRect (r.getX(), r.getY() + r.getHeight() * (float) i / 4.0f, r.getWidth(), 1.0f);
    }
    for (const auto& k : played)
        if (k.hit.wire == pickedWire && k.hit.node < drawn.nodeCount)
        {
            const auto own = p.node[(size_t) k.hit.node];
            const Point2 c { r.getX() + r.getWidth() * (0.5f - depthOf (k.hit.node) / (2.0f * Camera::halfDeep)), r.getBottom() - r.getHeight() * k.hit.where };
            paintDotsOf (g, k, own, [&] (Point2 dot) { return c + Point2 (dot.y, dot.x) * 0.28f; });
            if (k.isSounding())
            {
                g.setColour (own);
                g.drawRect (square (c, 5.0f), 1.0f);
            }
        }
    const auto label = r.reduced (5.0f, 3.0f);
    drawSmall (g, "LOW", label, p.dim, juce::Justification::bottomLeft, 9.0f);
    drawSmall (g, "HIGH", label, p.dim, juce::Justification::bottomRight, 9.0f);
    drawSmall (g, "LOUD", label, p.dim, juce::Justification::topLeft, 9.0f);
}

//== The sight. It flies in from the last target, closes, blinks and then follows.

void Field::paintLock (juce::Graphics& g, const Palette& p) const
{
    const auto closed = locking(), away = std::pow (1.0f - closed, 3.0f);
    const auto since = (float) sinceLock;
    const auto target = nodeOnScreen (lockedNode), from = flownFrom ? lockFrom : target;
    const auto where = from + (target - from) * juce::jmin (1.0f, (1.0f - away) * 1.15f);
    const auto* sounding = soundingOn (lockedNode);
    const auto* last = drawn.nodes[(size_t) lockedNode].muted ? nullptr : lastOn (lockedNode);
    const auto kick = last != nullptr ? last->velocity * std::exp (-2.2f * last->age) : 0.0f;
    const auto half = sizeOf (lockedNode) + 9.0f + 150.0f * away + 7.0f * kick;
    const auto isLit = closed < 1.0f || still || since > 0.95f || (int) std::floor ((since - 0.62f) / 0.055f) % 2 == 0;
    const auto w = (float) getWidth(), h = (float) getHeight();

    Strokes hairs;
    hairs.line ({ 0.0f, where.y }, { where.x - half - 6.0f, where.y });
    hairs.line ({ where.x + half + 6.0f, where.y }, { w, where.y });
    hairs.line ({ where.x, 0.0f }, { where.x, where.y - half - 6.0f });
    hairs.line ({ where.x, where.y + half + 6.0f }, { where.x, h });
    hairs.draw (g, p.red.withAlpha (0.25f + 0.45f * away));

    if (isLit)
    {
        const auto turn = away * 1.4f;
        Strokes sight;
        sight.corners (square ({}, half), juce::jmin (half * 0.55f, 26.0f), 2.0f);
        for (auto& l : sight.lines)
            l.first.applyTransform (juce::AffineTransform::rotation (turn).translated (where));
        sight.draw (g, p.red);
        if (closed < 1.0f)
        {
            juce::Path outer;
            outer.addRectangle (square ({}, half * 1.5f));
            outer.applyTransform (juce::AffineTransform::rotation (-2.0f * turn).translated (where));
            g.setColour (p.red.withAlpha (0.6f * closed));
            g.strokePath (outer, juce::PathStrokeType (1.0f));
        }
        else
        {
            Strokes ticks;
            for (const auto way : { Point2 (1.0f, 0.0f), Point2 (-1.0f, 0.0f), Point2 (0.0f, 1.0f), Point2 (0.0f, -1.0f) })
                ticks.line (where + way * (half + 2.0f), where + way * (half + 9.0f), 1.5f);
            ticks.draw (g, p.red);
        }
    }

    const auto onRight = where.x < w - (alone ? 120.0f : (float) boxWidth + 130.0f);
    const auto side = onRight ? juce::Justification::centredLeft : juce::Justification::centredRight;
    const juce::Rectangle<float> plate (onRight ? where.x + half + 10.0f : where.x - half - 10.0f - 104.0f, where.y - half - 9.0f, 104.0f, 46.0f);
    const auto row = [&] (float y, float tall) { return juce::Rectangle<float> (plate.getX() + 4.0f, plate.getY() + y - tall * 0.5f, plate.getWidth() - 8.0f, tall); };
    if (closed < 1.0f)
        return drawSmall (g, "SEEKING", row (9.0f, 12.0f), p.red, side, 10.0f);
    if (! isLit)
        return;
    const auto& node = drawn.nodes[(size_t) lockedNode];
    const auto place = placeOf (lockedNode);
    const auto readout = [] (float v) { return juce::String (juce::roundToInt ((v + 1.0f) * 0.5f * 999.0f)).paddedLeft ('0', 3); };
    g.setColour (p.sunk.withAlpha (0.62f));
    g.fillRect (plate);
    drawSmall (g, "LOCKED " + juce::String (lockedNode + 1).paddedLeft ('0', 2), row (9.0f, 14.0f), p.red, side);
    const auto note = sounding != nullptr ? sounding->name.upToFirstOccurrenceOf (" ", false, false) : noteName (foldToMidi (drawn.root + stepToSemitones (drawn.scale, node.step)));
    drawSmall (g, note + (node.muted ? juce::String (" MUTED") : sounding != nullptr ? " " + juce::String (sounding->hit.velocity) : juce::String()), row (24.0f, 14.0f), p.text, side);
    drawSmall (g, "X" + readout (place.x / Camera::halfWide) + " Y" + readout (place.y / Camera::halfHigh), row (38.0f, 12.0f), p.dim, side, 9.0f);
}

//==============================================================================

void Field::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    const auto w = getWidth(), h = getHeight();
    g.fillAll (p.sunk);
    if (railsShown > 0.0f)
    {
        juce::RectangleList<float> crosses;
        for (int y = 36; y < h; y += 74)
            for (int x = 30; x < w; x += 87)
            {
                crosses.addWithoutMerging ({ (float) x - 2.0f, (float) y, 5.0f, 1.0f });
                crosses.addWithoutMerging ({ (float) x, (float) y - 2.0f, 1.0f, 5.0f });
            }
        g.setColour (p.red.withAlpha (0.3f * railsShown));
        g.fillRectList (crosses);
        paintBox (g, p);
        for (int i = 0; i < drawn.wireCount; ++i)
            if (i != pickedWire)
                paintRail (g, p, i);
        if (pickedWire >= 0 && pickedWire < drawn.wireCount)
            paintRail (g, p, pickedWire);
    }
    paintDots (g, p);
    if (filled > 0)
        for (int n = 0; n < drawn.nodeCount; ++n)
            paintTrail (g, p, n);
    paintNotes (g, p);
    if (railsShown > 0.0f)
        paintMisses (g, p);
    if (filled > 0)
        for (int n = 0; n < drawn.nodeCount; ++n)
            paintNode (g, p, n, nodeOnScreen (n), sizeOf (n), false);
    if (railsShown > 0.0f && grow >= 1.0f)
    {
        for (int i = 0; i < drawn.wireCount; ++i)
            if (i != pickedWire)
                paintTag (g, p, i);
        if (pickedWire >= 0 && pickedWire < drawn.wireCount)
            paintTag (g, p, pickedWire);
    }

    const auto isLocked = lockedNode >= 0 && filled > 0;
    if (isLocked)
        paintLock (g, p);
    if (alone)
        return;
    if (! isLocked && pickedWire < 0)
        paintPlayed (g, p);
    else if (! isLocked || locking() >= 1.0f)
    {
        // From the box back to what it's about.
        const auto isRail = pickedWire >= 0 && pickedWire < drawn.wireCount;
        const auto thing = isRail ? at (Line (drawn.wires[(size_t) pickedWire]).at (0.0f, drawn.wires[(size_t) pickedWire].isLevel() ? 0.5f : 0.7f, nearZ)) : isLocked ? nodeOnScreen (lockedNode) : Point2();
        const Point2 box { (float) (w - boxWidth - boxMargin), (float) boxMargin + 82.0f };
        if (isRail || isLocked)
        {
            Strokes lead;
            lead.line (thing, box - Point2 (18.0f, 0.0f), 1.2f);
            lead.line (box - Point2 (18.0f, 0.0f), box, 1.2f);
            if (isRail)
                for (int i = 0; i < 4; ++i)
                {
                    const auto r = square (thing, 4.0f);
                    const Point2 c[] { r.getTopLeft(), r.getTopRight(), r.getBottomRight(), r.getBottomLeft() };
                    lead.line (c[i], c[(i + 1) % 4]);
                }
            lead.draw (g, p.red.withMultipliedAlpha (isRail ? 1.0f : 0.6f));
        }
    }
    drawCorners (g, getLocalBounds(), p.mid, 14.0f);
}

} // namespace fd17
