#include "Style.h"

#include "BinaryData.h"

namespace fd17
{

Palette Palette::dark()
{
    using C = juce::Colour;
    return { C (0xff111412), C (0xff191d1a), C (0xff0c0e0d), C (0xff262b27), C (0xff4c544e), C (0xff8a928b), C (0xffeceee9),
             C (0xffa0a7a0), C (0xffff3b2f), C (0xff0c0e0d),
             { C (0xffedbba0), C (0xff74a6c3), C (0xffd5c895), C (0xffab93bf), C (0xffacd4ad), C (0xffc18da0),
               C (0xff92d5dc), C (0xffba9770), C (0xffbac5f4), C (0xff99a575), C (0xffe1b8dd), C (0xffc58e8d) } };
}

Palette Palette::light()
{
    using C = juce::Colour;
    return { C (0xffe7e9e3), C (0xfff1f2ee), C (0xffdee1da), C (0xffc8ccc4), C (0xff8c938b), C (0xff646b64), C (0xff111412),
             C (0xff4a514b), C (0xffe0301f), C (0xffe7e9e3),
             { C (0xff86563b), C (0xff134e6a), C (0xff71632d), C (0xff543c66), C (0xff476f48), C (0xff67354a),
               C (0xff206f78), C (0xff614013), C (0xff57608e), C (0xff434d1a), C (0xff7c5378), C (0xff6a3637) } };
}

juce::Font font (Face face, float height, float spacing)
{
    static const auto load = [] (const char* data, int size) { return juce::Typeface::createSystemTypefaceFor (data, (size_t) size); };
    static const auto display = load (fonts::ArchivoExpandedExtraBold_ttf, fonts::ArchivoExpandedExtraBold_ttfSize);
    static const auto text = load (fonts::ArchivoMedium_ttf, fonts::ArchivoMedium_ttfSize);
    static const auto mono = load (fonts::MartianMonoMedium_ttf, fonts::MartianMonoMedium_ttfSize);
    const auto typeface = face == Face::Display ? display : face == Face::Text ? text : mono;
    return juce::Font (juce::FontOptions (typeface).withPointHeight (height).withKerningFactor (spacing));
}

void drawIcon (juce::Graphics& g, Icon icon, juce::Rectangle<float> area, juce::Colour colour)
{
    const auto s = juce::jmin (area.getWidth(), area.getHeight());
    const auto r = area.withSizeKeepingCentre (s, s);
    const auto at = [&] (float x, float y) { return juce::Point<float> { r.getX() + x * s, r.getY() + y * s }; };
    const auto box = [&] (float x, float y, float w, float h) { return juce::Rectangle<float> (at (x, y), at (x + w, y + h)); };
    const auto line = juce::jmax (1.0f, s * 0.1f);
    g.setColour (colour);
    juce::Path p;

    switch (icon)
    {
        case Icon::Dice:
            g.drawRect (r, line);
            for (const auto d : { 0.3f, 0.5f, 0.7f })
                g.fillRect (box (d - 0.07f, d - 0.07f, 0.14f, 0.14f));
            break;
        case Icon::Locked:
        case Icon::Unlocked:
            g.fillRect (box (0.12f, 0.45f, 0.76f, 0.5f));
            p.startNewSubPath (at (0.28f, 0.45f));
            p.lineTo (at (0.28f, 0.1f));
            p.lineTo (at (0.72f, 0.1f));
            p.lineTo (at (0.72f, icon == Icon::Locked ? 0.45f : 0.25f));
            g.strokePath (p, juce::PathStrokeType (line));
            break;
        case Icon::Back:
            p.addTriangle (at (0.8f, 0.1f), at (0.8f, 0.9f), at (0.15f, 0.5f));
            g.fillPath (p);
            break;
        case Icon::Forward:
            p.addTriangle (at (0.2f, 0.1f), at (0.2f, 0.9f), at (0.85f, 0.5f));
            g.fillPath (p);
            break;
        case Icon::Star:
        case Icon::StarFilled:
            p.addStar (at (0.5f, 0.53f), 5, s * 0.22f, s * 0.5f);
            if (icon == Icon::StarFilled)
                g.fillPath (p);
            g.strokePath (p, juce::PathStrokeType (line * 0.8f));
            break;
        case Icon::List:
            for (const auto y : { 0.2f, 0.5f, 0.8f })
                g.fillRect (box (0.1f, y - 0.05f, 0.8f, 0.1f));
            break;
        case Icon::Plus:
            g.fillRect (box (0.44f, 0.1f, 0.12f, 0.8f));
            [[fallthrough]];
        case Icon::Minus:
            g.fillRect (box (0.1f, 0.44f, 0.8f, 0.12f));
            break;
        case Icon::Turn: // from upright to level
            g.fillRect (box (0.08f, 0.0f, 0.2f, 0.92f));
            g.drawRect (box (0.38f, 0.66f, 0.62f, 0.26f), line * 0.7f);
            break;
        case Icon::Gear:
        {
            // A ring with eight square teeth.
            const auto centre = at (0.5f, 0.5f);
            g.drawEllipse (juce::Rectangle<float> (s * 0.5f, s * 0.5f).withCentre (centre), line);
            for (int t = 0; t < 8; ++t)
            {
                juce::Path tooth;
                tooth.addRectangle (-s * 0.07f, -s * 0.44f, s * 0.14f, s * 0.16f);
                tooth.applyTransform (juce::AffineTransform::rotation ((float) t * juce::MathConstants<float>::twoPi / 8.0f).translated (centre));
                g.fillPath (tooth);
            }
            break;
        }
        case Icon::Cross:
        {
            juce::Path cross;
            cross.startNewSubPath (at (0.2f, 0.2f));
            cross.lineTo (at (0.8f, 0.8f));
            cross.startNewSubPath (at (0.8f, 0.2f));
            cross.lineTo (at (0.2f, 0.8f));
            g.strokePath (cross, juce::PathStrokeType (line));
            break;
        }
        case Icon::Reset:
        {
            // An arrow most of the way round a circle, back to the start.
            const auto centre = at (0.5f, 0.5f);
            p.addCentredArc (centre.x, centre.y, s * 0.36f, s * 0.36f, 0.0f, 0.5f, 5.4f, true);
            g.strokePath (p, juce::PathStrokeType (line));
            juce::Path head;
            const auto tip = centre + juce::Point<float> (std::sin (0.5f), -std::cos (0.5f)) * (s * 0.36f);
            head.addTriangle (tip + juce::Point<float> (-0.2f, -0.18f) * s, tip + juce::Point<float> (0.2f, -0.02f) * s,
                              tip + juce::Point<float> (-0.08f, 0.2f) * s);
            g.fillPath (head);
            break;
        }
    }
}

void Look::setPalette (const Palette& p)
{
    current = p;
    setColour (juce::PopupMenu::backgroundColourId, p.raised);
    setColour (juce::PopupMenu::textColourId, p.text);
    setColour (juce::PopupMenu::headerTextColourId, p.dim);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, p.text);
    setColour (juce::PopupMenu::highlightedTextColourId, p.ground);
    setColour (juce::ScrollBar::thumbColourId, p.lineStrong);
    setColour (juce::ScrollBar::trackColourId, p.line.withAlpha (0.0f));
}

void Look::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (current.raised);
    g.setColour (current.lineStrong);
    g.drawRect (0, 0, width, height);
}

juce::Rectangle<int> Look::getTooltipBounds (const juce::String& tip, juce::Point<int> mouse, juce::Rectangle<int> parent)
{
    const auto width = juce::roundToInt (juce::GlyphArrangement::getStringWidth (font (Face::Text, 14.0f), tip)) + 20;
    return juce::Rectangle<int> (mouse.x + 12, mouse.y + 16, width, 28).constrainedWithin (parent);
}

void Look::drawTooltip (juce::Graphics& g, const juce::String& tip, int width, int height)
{
    g.fillAll (current.text);
    g.setColour (current.ground);
    g.setFont (font (Face::Text, 14.0f));
    g.drawText (tip, 0, 0, width, height, juce::Justification::centred);
}

const Palette& paletteOf (const juce::Component& component)
{
    if (const auto* look = dynamic_cast<const Look*> (&component.getLookAndFeel()))
        return look->palette();
    static const auto fallback = Palette::dark();
    return fallback;
}

void Strokes::line (juce::Point<float> a, juce::Point<float> b, float thickness) { lines.push_back ({ { a, b }, thickness }); }

void Strokes::dashed (juce::Point<float> a, juce::Point<float> b, float thickness, float solid, float every)
{
    if (solid >= every)
        return line (a, b, thickness);
    const auto length = a.getDistanceFrom (b);
    const auto along = (b - a) / juce::jmax (0.001f, length);
    for (auto u = 0.0f; u < length && solid > 0.0f; u += every)
        line (a + along * u, a + along * juce::jmin (length, u + solid), thickness);
}

void Strokes::corners (juce::Rectangle<float> r, float size, float thickness)
{
    const auto h = thickness * 0.5f;
    r = r.reduced (h);
    for (const auto right : { false, true })
        for (const auto low : { false, true })
        {
            const juce::Point<float> at { right ? r.getRight() : r.getX(), low ? r.getBottom() : r.getY() };
            const auto in = right ? -1.0f : 1.0f, down = low ? -1.0f : 1.0f;
            line (at - juce::Point<float> (in * h, 0.0f), at + juce::Point<float> (in * size, 0.0f), thickness);
            line (at, at + juce::Point<float> (0.0f, down * size), thickness);
        }
}

void Strokes::draw (juce::Graphics& g, juce::Colour colour) const
{
    g.setColour (colour);
    for (const auto& [line, thickness] : lines)
        g.drawLine (line, thickness);
}

void drawCorners (juce::Graphics& g, juce::Rectangle<int> r, juce::Colour colour, float size)
{
    Strokes s;
    s.corners (r.toFloat(), size, 1.0f);
    s.draw (g, colour);
}

void drawSmall (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, juce::Colour colour, juce::Justification where, float size)
{
    g.setColour (colour);
    g.setFont (font (Face::Mono, size));
    g.drawText (text, area, where, false);
}

void drawShelf (juce::Graphics& g, const Palette& p, juce::Rectangle<int> r, const juce::String& name)
{
    g.setColour (p.line);
    g.drawRect (r);
    drawCorners (g, r, p.mid);
    const juce::Graphics::ScopedSaveState saved (g);
    g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi)
                        .translated ((float) r.getX(), (float) r.getBottom()));
    g.setColour (p.dim);
    g.setFont (labelFont());
    g.drawText (name, 0, 0, r.getHeight(), shelfLabelWidth, juce::Justification::centred, false);
}

} // namespace fd17
