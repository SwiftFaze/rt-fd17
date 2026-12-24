#include "HistoryStrip.h"

namespace fd17
{

HistoryStrip::HistoryStrip (Processor& p) : processor (p)
{
    setTitle ("History");
    setTooltip ("Drag to select, then drag out");
    setOpaque (true);
}

void HistoryStrip::follow()
{
    following = true;
    viewStart = processor.withHistory ([] (const History& h) { return h.now(); }) - viewLength;
}

void HistoryStrip::refresh()
{
    processor.collectHistory();
    const auto [now, count, oldest] = processor.withHistory ([] (const History& h) { return std::make_tuple (h.now(), h.notes().size(), h.oldest()); });
    if (hasSelection() && selection.start < oldest - 1.0e-3 && ! selecting) // it's been forgotten
        selection = {};
    if (now == shownNow && count == shownNotes)
        return;
    shownNow = now;
    shownNotes = count;
    if (following)
        viewStart = now - viewLength;
    repaint();
}

Span HistoryStrip::toDrag() const
{
    return hasSelection() ? selection : processor.withHistory ([] (const History& h) { return h.lastBars (4); });
}

void HistoryStrip::select (Span s)
{
    selection = processor.withHistory ([&] (const History& h) { return h.snapped (s); });
    following = false;
    repaint();
}

void HistoryStrip::dragOut()
{
    processor.collectHistory();
    if (const auto file = processor.writeClip (toDrag()); file.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
}

void HistoryStrip::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.fillAll (p.sunk);
    const auto high = (float) getHeight(), wide = (float) getWidth();
    constexpr float top = 16.0f, foot = 6.0f; // the rolls' numbers go above the notes
    const auto viewEnd = viewStart + viewLength;

    processor.withHistory ([&] (const History& h)
    {
        if (h.isEmpty())
        {
            g.setColour (p.mid);
            g.setFont (labelFont());
            g.drawText ("NO NOTES", getLocalBounds(), juce::Justification::centred, false);
            return 0;
        }
        g.setColour (p.line);
        auto drawnTo = -100.0f;
        for (const auto b : h.bars())
            if (const auto x = xOf (b); b >= viewStart && b <= viewEnd && x - drawnTo >= 4.0f)
            {
                g.fillRect (juce::Rectangle<float> (x, 0.0f, 1.0f, high));
                drawnTo = x;
            }

        const auto first = h.firstNoteFrom (viewStart - History::longestNote), end = h.firstNoteFrom (viewEnd);
        int low = 127, highest = 0;
        const auto inView = [&] (const Played& n) { return n.start + n.length >= viewStart; };
        for (auto i = first; i < end; ++i)
            if (const auto& n = h.notes()[i]; inView (n))
            {
                low = juce::jmin (low, (int) n.pitch);
                highest = juce::jmax (highest, (int) n.pitch);
            }
        const auto spare = juce::jmax (0, 24 - (highest - low)); // never fewer than two octaves high
        low -= spare / 2;
        highest = low + juce::jmax (24, highest - low + spare / 2);
        const auto row = (high - top - foot) / (float) (highest - low + 1);
        for (auto i = first; i < end; ++i)
        {
            const auto& n = h.notes()[i];
            if (! inView (n))
                continue;
            const auto x = xOf (n.start), w = juce::jmax (2.0f, (float) (n.length / viewLength) * wide - 1.0f);
            const auto y = top + (float) (highest - n.pitch) * row, tall = juce::jmax (2.0f, row - 0.5f);
            g.setColour (p.node[n.node % maxNodes].withMultipliedAlpha (0.45f + 0.55f * (float) n.velocity / 127.0f));
            g.fillRect (x, y, w, tall);
        }

        g.setFont (font (Face::Mono, 11.0f));
        auto writtenTo = -100.0f;
        for (const auto& m : h.rolls())
            if (m.at >= viewStart && m.at <= viewEnd)
            {
                const auto x = xOf (m.at);
                g.setColour (p.lineStrong);
                g.fillRect (x, 0.0f, 1.0f, high);
                if (x < writtenTo + 4.0f)
                    continue;
                g.setColour (p.dim);
                g.drawText (juce::String (m.number).paddedLeft ('0', 4), juce::Rectangle<float> (x + 4.0f, 1.0f, 36.0f, 13.0f), juce::Justification::centredLeft, false);
                writtenTo = x + 40.0f;
            }
        return 0;
    });

    if (hasSelection())
    {
        const auto area = juce::Rectangle<float>::leftTopRightBottom (xOf (selection.start), 0.0f, xOf (selection.end), high);
        g.setColour (p.text.withAlpha (0.14f));
        g.fillRect (area);
        g.setColour (p.text);
        g.drawRect (area, 1.5f);
    }
    g.setColour (p.line);
    g.drawRect (getLocalBounds());
    drawCorners (g, getLocalBounds(), p.mid);
}

void HistoryStrip::mouseMove (const juce::MouseEvent& e)
{
    const auto beat = beatAt (e.position.x);
    const auto over = hasSelection() && beat >= selection.start && beat <= selection.end;
    setMouseCursor (over ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::IBeamCursor);
    setTooltip (over ? "Drag into Live" : "Drag to select, then drag out");
}

void HistoryStrip::mouseDown (const juce::MouseEvent& e)
{
    grabbed = beatAt (e.position.x);
    onSelection = hasSelection() && grabbed >= selection.start && grabbed <= selection.end;
    selecting = draggingOut = false;
    following = false; // hold still under the mouse
}

void HistoryStrip::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() < 4 && ! selecting)
        return;
    if (onSelection)
    {
        if (! std::exchange (draggingOut, true))
            dragOut();
        return;
    }
    selecting = true;
    const auto to = juce::jlimit (viewStart, viewStart + viewLength, beatAt (e.position.x));
    const Span wanted { juce::jmin (grabbed, to), juce::jmax (grabbed, to) };
    selection = e.mods.isShiftDown() ? wanted : processor.withHistory ([&] (const History& h) { return h.snapped (wanted); });
    repaint();
}

void HistoryStrip::mouseUp (const juce::MouseEvent&)
{
    if (! selecting && ! draggingOut && ! onSelection) // a click clears
    {
        selection = {};
        follow();
        repaint();
    }
    selecting = false;
}

void HistoryStrip::mouseDoubleClick (const juce::MouseEvent&)
{
    selection = {};
    follow();
    repaint();
}

void HistoryStrip::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const auto [now, oldest] = processor.withHistory ([] (const History& h) { return std::make_pair (h.now(), h.oldest()); });
    const auto sideways = std::abs (wheel.deltaX) > std::abs (wheel.deltaY) || e.mods.isShiftDown();
    if (sideways)
        viewStart -= (std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? wheel.deltaX : wheel.deltaY) * viewLength * 0.6;
    else
    {
        const auto at = beatAt (e.position.x);
        const auto length = juce::jlimit (4.0, juce::jmax (32.0, now - oldest), viewLength * std::exp2 (-2.0 * wheel.deltaY));
        viewStart = at - (at - viewStart) * length / viewLength;
        viewLength = length;
    }
    viewStart = juce::jlimit (juce::jmin (oldest, now - viewLength), now - viewLength, viewStart);
    following = ! hasSelection() && viewStart >= now - viewLength - 1.0e-6;
    repaint();
}

//==============================================================================

DragTile::DragTile (HistoryStrip& s) : strip (s)
{
    setTitle ("Drag MIDI");
    setTooltip ("Drag into Live as a clip");
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void DragTile::refresh()
{
    const auto bars = strip.toDrag().length() / 4.0;
    const auto whole = std::abs (bars - std::round (bars)) < 0.01;
    const auto now = juce::String (bars, whole ? 0 : 1) + (std::abs (bars - 1.0) < 0.01 ? " BAR" : " BARS");
    if (now == text)
        return;
    text = now;
    repaint();
}

void DragTile::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    const auto over = isMouseOverOrDragging();
    if (over)
        g.fillAll (p.text);
    g.setColour (over ? p.text : p.line);
    g.drawRect (getLocalBounds());
    drawCorners (g, getLocalBounds(), over ? p.text : p.mid);
    g.setFont (labelFont());
    auto area = getLocalBounds().withSizeKeepingCentre (getWidth(), 40);
    g.setColour (over ? p.on : p.text);
    g.drawText ("DRAG MIDI", area.removeFromTop (20), juce::Justification::centred, false);
    g.setColour (over ? p.on : p.dim);
    g.drawText (text, area, juce::Justification::centred, false);
}

void DragTile::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() >= 4 && ! std::exchange (started, true))
        strip.dragOut();
}

} // namespace fd17
