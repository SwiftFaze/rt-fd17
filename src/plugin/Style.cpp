#include "Style.h"

#include "BinaryData.h"

namespace fd17
{

Palette Palette::dark()
{
    using C = juce::Colour;
    return { C (0xff0c0c12), C (0xff14141c), C (0xff08080c), C (0xff2a2a36), C (0xff454556), C (0xfff0ece4),
             C (0xffa3a2b3), C (0xff85849a), C (0xffff3b2f), C (0xff2fd2c4), C (0xff0c0c12),
             { C (0xffff5a3c), C (0xff4aa8ff), C (0xffffc23d), C (0xffc48bff),
               C (0xff7ddc5a), C (0xffff4f9a), C (0xff9ef0ff), C (0xffc08a5a),
               C (0xff7b86ff), C (0xffd7f25a), C (0xfff06bff), C (0xffffc8ec) } };
}

Palette Palette::light()
{
    using C = juce::Colour;
    return { C (0xffebe8e0), C (0xfff5f3ee), C (0xffdedad0), C (0xffcdc8bc), C (0xffa39d90), C (0xff0c0c12),
             C (0xff4c4b5a), C (0xff5e5c6a), C (0xffef3326), C (0xff0a6f67), C (0xffebe8e0),
             { C (0xffd9361c), C (0xff1f62c4), C (0xffb07800), C (0xff7d42c9),
               C (0xff2f8a1e), C (0xffd1246f), C (0xff13788c), C (0xff8a5a2e),
               C (0xff3b45c4), C (0xff6a7f00), C (0xffa12bb8), C (0xffb0407e) } };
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

void drawRail (juce::Graphics& g, const Palette& p, juce::Rectangle<int> r, const juce::String& name)
{
    g.setColour (p.raised);
    g.fillRect (r);
    g.setColour (p.lineStrong);
    g.fillRect (r.getX(), r.getY(), r.getWidth(), 1);
    const juce::Graphics::ScopedSaveState saved (g);
    g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi)
                        .translated ((float) r.getX(), (float) r.getBottom()));
    g.setColour (p.dim);
    g.setFont (labelFont());
    g.drawText (name, 0, 0, r.getHeight(), railLabelWidth, juce::Justification::centred, false);
}

} // namespace fd17
