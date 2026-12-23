#pragma once

#include <cstdint>

namespace fd17
{

inline uint64_t mix64 (uint64_t v)
{
    v += 0x9e3779b97f4a7c15ull;
    v = (v ^ (v >> 30)) * 0xbf58476d1ce4e5b9ull;
    v = (v ^ (v >> 27)) * 0x94d049bb133111ebull;
    return v ^ (v >> 31);
}

inline uint64_t hashOf (uint64_t a, uint64_t b, uint64_t c)
{
    return mix64 (a ^ mix64 (b ^ mix64 (c)));
}

// Small deterministic generator (splitmix64). Every random choice in the engine
// comes from one of these, seeded from song position, so a render is repeatable.
class Rng
{
public:
    explicit Rng (uint64_t seed = 1) : state (seed) {}

    uint64_t next()
    {
        const auto out = mix64 (state);
        state += 0x9e3779b97f4a7c15ull;
        return out;
    }

    float uniform() { return (float) (next() >> 40) * (1.0f / 16777216.0f); } // [0, 1)
    float bipolar() { return uniform() * 2.0f - 1.0f; }

    int range (int lo, int hi) // inclusive
    {
        return lo + (int) (next() % (uint64_t) (hi - lo + 1));
    }

private:
    uint64_t state;
};

} // namespace fd17
