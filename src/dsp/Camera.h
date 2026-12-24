#pragma once

// How the field is seen: a box, with the field as its front. Across is x, loudness is up, and
// pitch runs from the back to the front. No drawing, so it can be tested.

#include <algorithm>
#include <cmath>

namespace fd17
{

struct Spot { float x = 0.0f, y = 0.0f; };             // on screen, y down
struct Place { float x = 0.0f, y = 0.0f, z = 0.0f; };  // in the box, from its middle, y up and z away from you

class Camera
{
public:
    static constexpr float halfWide = 374.0f, halfHigh = 295.0f, halfDeep = 280.0f; // the box
    static constexpr float usualYaw = -0.68f, usualPitch = -0.36f, mostYaw = 1.35f, mostPitch = 1.3f;

    struct Angle
    {
        float yaw = usualYaw, pitch = usualPitch, depth = 1.0f; // depth: how much further things shrink, 0 for not at all
        static Angle front() { return { 0.0f, 0.0f, 0.0f }; }
    };

    void aim (Angle a)
    {
        angle = a;
        sinYaw = std::sin (a.yaw);
        cosYaw = std::cos (a.yaw);
        sinPitch = std::sin (a.pitch);
        cosPitch = std::cos (a.pitch);
    }
    const Angle& aimed() const { return angle; }

    // Which of the walls and of the floor and ceiling are behind everything.
    float farSide() const { return angle.yaw >= 0.0f ? -halfWide : halfWide; }
    float farFloor() const { return angle.pitch <= 0.0f ? -halfHigh : halfHigh; }

    // As big as fits in part of the screen, and in its middle.
    void fit (float left, float width, float height)
    {
        zoom = 1.0f;
        atX = atY = 0.0f;
        auto low = Spot { 1.0e9f, 1.0e9f }, high = Spot { -1.0e9f, -1.0e9f };
        for (int i = 0; i < 8; ++i)
        {
            const auto s = see ({ i & 1 ? halfWide : -halfWide, i & 2 ? halfHigh : -halfHigh, i & 4 ? halfDeep : -halfDeep });
            low = { std::min (low.x, s.x), std::min (low.y, s.y) };
            high = { std::max (high.x, s.x), std::max (high.y, s.y) };
        }
        zoom = std::max (0.05f, std::min ((width - 60.0f) / (high.x - low.x), (height - 76.0f) / (high.y - low.y)));
        atX = left + width * 0.5f - (low.x + high.x) * 0.5f * zoom + 4.0f;
        atY = height * 0.5f - (low.y + high.y) * 0.5f * zoom + 6.0f;
    }

    Spot see (Place p) const
    {
        const auto x = p.x * cosYaw + p.z * sinYaw, away = p.z * cosYaw - p.x * sinYaw;
        const auto y = p.y * cosPitch - away * sinPitch, further = p.y * sinPitch + away * cosPitch;
        const auto size = eye / (eye + further * angle.depth) * zoom;
        return { atX + x * size, atY - y * size };
    }

    // The place on the front of the box that's seen there. see() the other way round.
    Place onFront (Spot s) const
    {
        const auto u = (s.x - atX) / zoom, v = (atY - s.y) / zoom, z = -halfDeep, d = angle.depth;
        const auto a = eye * cosYaw + u * d * cosPitch * sinYaw, b = -u * d * sinPitch;
        const auto c = (eye * sinPitch + v * d * cosPitch) * sinYaw, e = eye * cosPitch - v * d * sinPitch;
        const auto far = eye + d * cosPitch * cosYaw * z;
        const auto f = u * far - eye * sinYaw * z, h = v * far + eye * sinPitch * cosYaw * z;
        const auto whole = a * e - b * c;
        if (std::abs (whole) < 1.0f)
            return { 0.0f, 0.0f, z };
        return { (f * e - b * h) / whole, (a * h - f * c) / whole, z };
    }

private:
    static constexpr float eye = 1500.0f; // how far away it's seen from
    Angle angle;
    float sinYaw = 0.0f, cosYaw = 1.0f, sinPitch = 0.0f, cosPitch = 1.0f;
    float zoom = 1.0f, atX = 0.0f, atY = 0.0f;
};

} // namespace fd17
