#pragma once

// Moving rails and older wires by hand, in field units. No drawing, so it can be tested.

#include "Patch.h"

namespace fd17
{

enum class WirePart { None, Soft, Loud, Body, LowEdge, HighEdge }; // a rail has edges: left and right, or bottom and top

struct Grab
{
    int wire = -1;
    WirePart part = WirePart::None;
};

inline float distanceTo (const Wire& w, float x, float y, float scaleX, float scaleY)
{
    const auto dx = (w.loudX - w.softX) * scaleX, dy = (w.loudY - w.softY) * scaleY;
    const auto px = (x - w.softX) * scaleX, py = (y - w.softY) * scaleY;
    const auto along = std::clamp ((px * dx + py * dy) / std::max (1.0e-6f, dx * dx + dy * dy), 0.0f, 1.0f);
    return std::hypot (px - along * dx, py - along * dy);
}

inline constexpr float handlesAt = 0.24f, handleSize = 12.0f; // where along a rail its two handles are, from the soft end's -1 to 1, and pixels

// Pixels from a rail's middle to a handle's. On a plain line they stand clear of it.
inline float handleFrom (const Wire& w, float scaleX, float scaleY) { return w.width > 0.0f ? w.half() * (w.isUpright() ? scaleX : scaleY) : 10.0f; }

// What's under a point: the picked rail's handles, then the ends of wires, then bodies. Of
// two rails there, the narrower. scaleX and scaleY are pixels for a field unit, reach is in
// pixels.
inline Grab grabAt (const Patch& p, float x, float y, float scaleX, float scaleY, float reach, int picked = -1)
{
    const auto across = [&] (const Wire& w) { return w.isUpright() ? (x - w.softX) * scaleX : (y - w.softY) * scaleY; };
    if (picked >= 0 && picked < p.wireCount && p.wires[(size_t) picked].isRail())
    {
        const auto& w = p.wires[(size_t) picked];
        const auto from = handleFrom (w, scaleX, scaleY), a = across (w), side = a < 0.0f ? -1.0f : 1.0f;
        const auto along = w.isUpright() ? (y + handlesAt) * scaleY : (x - handlesAt) * scaleX; // past the middle, away from the loud end
        if (std::abs (along) <= handleSize && std::abs (a - side * from) <= (w.width > 0.0f ? handleSize : 8.0f))
            return { picked, a < 0.0f ? WirePart::LowEdge : WirePart::HighEdge };
    }
    Grab found;
    auto nearest = reach;
    for (int i = 0; i < p.wireCount; ++i)
    {
        const auto& w = p.wires[(size_t) i];
        if (w.isRail())
            continue;
        const auto soft = std::hypot ((x - w.softX) * scaleX, (y - w.softY) * scaleY);
        const auto loud = std::hypot ((x - w.loudX) * scaleX, (y - w.loudY) * scaleY);
        if (std::min (soft, loud) <= nearest)
        {
            nearest = std::min (soft, loud);
            found = { i, soft < loud ? WirePart::Soft : WirePart::Loud };
        }
    }
    if (found.wire >= 0)
        return found;
    auto best = 1.0e9f;
    for (int i = 0; i < p.wireCount; ++i)
    {
        const auto& w = p.wires[(size_t) i];
        const auto wide = w.half() * (w.isUpright() ? scaleX : scaleY);
        const auto away = w.isRail() ? std::max (0.0f, std::abs (across (w)) - wide) : distanceTo (w, x, y, scaleX, scaleY);
        if (away <= reach && away + wide * 0.2f < best)
        {
            best = away + wide * 0.2f;
            found = { i, WirePart::Body };
        }
    }
    return found;
}

// Moves one end, staying in the field and never closer than shortestWire to the other.
inline void moveEnd (Wire& w, WirePart part, float x, float y)
{
    auto& ex = part == WirePart::Soft ? w.softX : w.loudX;
    auto& ey = part == WirePart::Soft ? w.softY : w.loudY;
    const auto ox = part == WirePart::Soft ? w.loudX : w.softX, oy = part == WirePart::Soft ? w.loudY : w.softY;
    x = std::clamp (x, -1.0f, 1.0f);
    y = std::clamp (y, -1.0f, 1.0f);
    if (std::hypot (x - ox, y - oy) < shortestWire)
        return;
    ex = x;
    ey = y;
}

// Moves the whole wire, stopping at the edge of the field without changing shape. A rail only
// goes sideways, or up and down.
inline void moveBody (Wire& w, float dx, float dy)
{
    if (w.isRail())
        return placeRail (w, w.isUpright(), w.middle() + (w.isUpright() ? dx : dy));
    dx = std::clamp (dx, -1.0f - std::min (w.softX, w.loudX), 1.0f - std::max (w.softX, w.loudX));
    dy = std::clamp (dy, -1.0f - std::min (w.softY, w.loudY), 1.0f - std::max (w.softY, w.loudY));
    w.softX += dx;
    w.loudX += dx;
    w.softY += dy;
    w.loudY += dy;
}

// Both edges of a rail go in or out. Close to nothing is a plain line. Near the field's edge
// it makes room for itself.
inline void setWidth (Wire& w, float width)
{
    if (! w.isRail())
        return;
    w.width = width < 0.015f ? 0.0f : std::min (width, widestRail);
    placeRail (w, w.isUpright(), w.middle());
}

// An upright rail goes level and the other way round. An older wire becomes the rail that's
// most like it.
inline void turnWire (Wire& w)
{
    if (w.isRail())
        return placeRail (w, ! w.isUpright(), w.middle());
    const auto upright = std::abs (w.loudY - w.softY) >= std::abs (w.loudX - w.softX);
    w.width = 0.0f;
    placeRail (w, upright, 0.5f * (upright ? w.softX + w.loudX : w.softY + w.loudY));
}

// An upright rail through a point. Returns its index, or -1 when there's no room.
inline int addWire (Patch& p, float x)
{
    if (p.wireCount >= maxWires)
        return -1;
    Wire w;
    w.width = 0.12f;
    placeRail (w, true, x);
    p.wires[(size_t) p.wireCount] = w;
    return p.wireCount++;
}

// The middle of the widest stretch no upright rail is in.
inline float widestGap (const Patch& p)
{
    auto from = -1.0f, middle = 0.0f, widest = 0.0f;
    for (;;)
    {
        auto next = 1.0f, after = 1.0f;
        for (int i = 0; i < p.wireCount; ++i)
            if (const auto& w = p.wires[(size_t) i]; w.isUpright() && w.middle() + w.half() > from && w.middle() - w.half() < next)
            {
                next = w.middle() - w.half();
                after = w.middle() + w.half() + 0.001f;
            }
        if (next - from > widest)
        {
            widest = next - from;
            middle = 0.5f * (from + next);
        }
        if (next >= 1.0f)
            return middle;
        from = std::max (from + 0.001f, after);
    }
}

inline void removeWire (Patch& p, int index)
{
    if (index < 0 || index >= p.wireCount)
        return;
    for (int i = index; i + 1 < p.wireCount; ++i)
        p.wires[(size_t) i] = p.wires[(size_t) i + 1];
    --p.wireCount;
}

} // namespace fd17
