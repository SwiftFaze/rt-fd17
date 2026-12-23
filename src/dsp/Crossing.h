#pragma once

#include "Motion.h"

namespace fd17
{

struct Crossing
{
    bool hit = false;
    double when = 0.0;  // 0 to 1 along the node's move
    double where = 0.0; // 0 at the wire's soft end, 1 at its loud end
    bool forward = false;
};

// Whether a node moving from one point to another plucks a wire. A node that lands exactly
// on it counts once, on one of the two moves either side.
inline Crossing crossing (Point from, Point to, const Wire& w)
{
    const auto dx = (double) w.loudX - w.softX, dy = (double) w.loudY - w.softY;
    const auto side = [&] (Point p) { return dx * (p.y - w.softY) - dy * (p.x - w.softX); };
    const auto before = side (from), after = side (to);
    Crossing c;
    if ((before < 0.0) == (after < 0.0))
        return c;
    c.when = before / (before - after);
    const auto px = from.x + c.when * (to.x - from.x), py = from.y + c.when * (to.y - from.y);
    c.where = ((px - w.softX) * dx + (py - w.softY) * dy) / (dx * dx + dy * dy);
    c.forward = before < 0.0;
    c.hit = c.where >= 0.0 && c.where <= 1.0
         && (w.direction == Direction::Both || (w.direction == Direction::Forward) == c.forward);
    return c;
}

} // namespace fd17
