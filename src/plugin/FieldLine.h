#pragma once

#include "Field.h"

namespace fd17
{

// A rail, or an older wire, on the front of the box. Along it is 0 at the soft end and 1 at the
// loud one. Across it is from its middle, to the right of the way from soft to loud: where a
// Forward hit comes from.
struct Field::Line
{
    explicit Line (const Wire& w)
        : soft (w.softX * Camera::halfWide, w.softY * Camera::halfHigh), loud (w.loudX * Camera::halfWide, w.loudY * Camera::halfHigh),
          along ((loud - soft) / juce::jmax (0.001f, soft.getDistanceFrom (loud))), right (along.y, -along.x),
          half (w.half() * (w.isUpright() ? Camera::halfWide : Camera::halfHigh)) {}

    Point2 at (float across, float up) const { return soft + (loud - soft) * up + right * across; }
    Place at (float across, float up, float depth) const { const auto p = at (across, up); return { p.x, p.y, depth }; }

    Point2 soft, loud, along, right;
    float half;
};

} // namespace fd17
