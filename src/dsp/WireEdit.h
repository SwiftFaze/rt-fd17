#pragma once

// Moving wires by hand, in field units. No drawing, so it can be tested.

#include "Patch.h"

namespace fd17
{

enum class WirePart { None, Soft, Loud, Body };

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

// What's under a point: ends before bodies, the nearest first. scaleX and scaleY are pixels
// for a field unit, reach is in pixels.
inline Grab grabAt (const Patch& p, float x, float y, float scaleX, float scaleY, float reach)
{
    Grab found;
    auto nearest = reach;
    for (int i = 0; i < p.wireCount; ++i)
    {
        const auto& w = p.wires[(size_t) i];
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
    for (int i = 0; i < p.wireCount; ++i)
        if (const auto d = distanceTo (p.wires[(size_t) i], x, y, scaleX, scaleY); d <= nearest)
        {
            nearest = d;
            found = { i, WirePart::Body };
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

// Moves the whole wire, stopping at the edge of the field without changing shape.
inline void moveBody (Wire& w, float dx, float dy)
{
    dx = std::clamp (dx, -1.0f - std::min (w.softX, w.loudX), 1.0f - std::max (w.softX, w.loudX));
    dy = std::clamp (dy, -1.0f - std::min (w.softY, w.loudY), 1.0f - std::max (w.softY, w.loudY));
    w.softX += dx;
    w.loudX += dx;
    w.softY += dy;
    w.loudY += dy;
}

// An upright wire around a point. Returns its index, or -1 when there's no room.
inline int addWire (Patch& p, float x, float y)
{
    if (p.wireCount >= maxWires)
        return -1;
    Wire w;
    w.softX = w.loudX = 0.0f;
    w.softY = -0.35f;
    w.loudY = 0.35f;
    moveBody (w, x, y);
    p.wires[(size_t) p.wireCount] = w;
    return p.wireCount++;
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
