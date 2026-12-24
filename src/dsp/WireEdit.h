#pragma once

// Moving rails and older wires by hand, in field units. No drawing, so it can be tested.

#include "Patch.h"

namespace fd17
{

enum class WirePart { Soft, Loud };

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
