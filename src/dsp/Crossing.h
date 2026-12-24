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

// Whether a node moving from one point to another plucks a wire: crosses it, or for a rail
// with a width, enters it. A node that lands exactly on the line counts once, on one of the
// two moves either side.
inline Crossing crossing (Point from, Point to, const Wire& w)
{
    const auto dx = (double) w.loudX - w.softX, dy = (double) w.loudY - w.softY;
    const auto side = [&] (Point p) { return dx * (p.y - w.softY) - dy * (p.x - w.softX); };
    const auto start = side (from), end = side (to), edge = (double) w.half() * std::hypot (dx, dy);
    Crossing c;
    c.forward = end > start;
    const auto before = c.forward ? start + edge : start - edge, after = c.forward ? end + edge : end - edge; // from the edge on that side
    if ((before < 0.0) == (after < 0.0))
        return c;
    c.when = before / (before - after);
    const auto px = from.x + c.when * (to.x - from.x), py = from.y + c.when * (to.y - from.y);
    c.where = ((px - w.softX) * dx + (py - w.softY) * dy) / (dx * dx + dy * dy);
    c.hit = c.where >= 0.0 && c.where <= 1.0
         && (w.direction == Direction::Both || (w.direction == Direction::Forward) == c.forward);
    return c;
}

} // namespace fd17
