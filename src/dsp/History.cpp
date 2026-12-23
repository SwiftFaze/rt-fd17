#include "History.h"

#include <algorithm>
#include <cmath>

namespace fd17
{

void History::add (const HistoryItem& item)
{
    switch (item.kind)
    {
        case HistoryItem::Kind::NoteOn:
            played.push_back ({ item.at, item.length, item.pitch, item.velocity, item.node });
            if (played.size() > mostNotes)
                played.pop_front();
            break;
        case HistoryItem::Kind::NoteOff:
            for (auto n = played.rbegin(); n != played.rend() && n->start > item.at - longestNote; ++n)
                if (n->pitch == item.pitch)
                {
                    n->length = std::min (n->length, (float) std::max (0.0, item.at - n->start));
                    break;
                }
            break;
        case HistoryItem::Kind::Bar:
            if (barLines.empty() || item.at > barLines.back() + 1.0e-3)
                barLines.push_back (item.at);
            break;
        case HistoryItem::Kind::Roll:
            if (! marks.empty() && item.at < marks.back().at + 1.0e-3) // nothing played between them
                marks.back().number = item.number;
            else
                marks.push_back ({ item.at, item.number });
            break;
    }
    clock = std::max (clock, item.at);
}

void History::moveTo (double now, double bpm)
{
    clock = std::max (clock, now);
    const auto from = clock - minutes * bpm;
    while (! played.empty() && played.front().start < from)
        played.pop_front();
    while (barLines.size() > 1 && barLines[1] <= from)
        barLines.pop_front();
    while (marks.size() > 1 && marks[1].at <= from) // the one playing at the start stays
        marks.pop_front();
}

double History::oldest() const
{
    auto from = clock;
    if (! played.empty())
        from = std::min (from, played.front().start);
    if (! barLines.empty())
        from = std::min (from, std::max (barLines.front(), 0.0));
    return from;
}

Span History::snapped (Span s) const
{
    if (barLines.empty())
        return { std::floor (s.start / 4.0) * 4.0, std::ceil (s.end / 4.0) * 4.0 };
    constexpr double near = 1.0e-3;
    auto after = std::upper_bound (barLines.begin(), barLines.end(), s.start + near);
    const auto start = after == barLines.begin() ? barLines.front() : *(after - 1);
    auto end = std::lower_bound (barLines.begin(), barLines.end(), s.end - near);
    if (end != barLines.end() && *end > start + near)
        return { start, *end };
    // Past the last line: the bar still being played, as long as the one before it.
    const auto last = barLines.back();
    const auto bar = barLines.size() > 1 ? last - barLines[barLines.size() - 2] : 4.0;
    return { start, last + std::max (1.0, std::ceil ((s.end - last) / bar - near)) * bar };
}

Span History::lastBars (int count) const
{
    if (barLines.size() < 2)
        return snapped ({ oldest(), std::max (clock, oldest() + 0.1) });
    const auto last = barLines.size() - 1;
    return { barLines[last - std::min (last, (size_t) count)], barLines[last] };
}

size_t History::firstNoteFrom (double beat) const
{
    return (size_t) (std::lower_bound (played.begin(), played.end(), beat, [] (const Played& n, double b) { return n.start < b; }) - played.begin());
}

std::vector<Played> History::notesIn (Span s) const
{
    std::vector<Played> found;
    constexpr double near = 1.0e-4; // a note on the line belongs to the bar it starts
    for (auto i = firstNoteFrom (s.start - near); i < played.size() && played[i].start < s.end - near; ++i)
    {
        auto n = played[i];
        n.start = std::max (0.0, n.start - s.start);
        n.length = std::min (n.length, (float) (s.length() - n.start));
        found.push_back (n);
    }
    return found;
}

int History::numberAt (double beat) const
{
    int number = -1;
    for (const auto& m : marks)
        if (m.at <= beat + 1.0e-3)
            number = m.number;
    return number;
}

//== Saving: whole numbers of 1/960 beat, each start as the step from the one before.

namespace
{
constexpr double ticks = 960.0;
constexpr uint8_t format = 1;

void put (std::vector<uint8_t>& out, uint64_t v)
{
    for (; v >= 128; v >>= 7)
        out.push_back ((uint8_t) (v | 128));
    out.push_back ((uint8_t) v);
}

struct Reader
{
    const uint8_t* at;
    const uint8_t* end;
    bool ok = true;
    uint64_t next()
    {
        uint64_t v = 0;
        for (int shift = 0; at < end && shift < 63; shift += 7)
        {
            const auto b = *at++;
            v |= (uint64_t) (b & 127) << shift;
            if (b < 128)
                return v;
        }
        ok = false;
        return 0;
    }
};
}

std::vector<uint8_t> History::save() const
{
    std::vector<uint8_t> out { format };
    out.reserve (played.size() * 8 + 64);
    const auto origin = oldest(); // saved from zero
    const auto tick = [origin] (double beat) { return (int64_t) std::llround (std::max (0.0, beat - origin) * ticks); };
    put (out, (uint64_t) tick (clock));
    int64_t before = 0;
    const auto step = [&] (double beat)
    {
        const auto t = std::max (before, tick (beat));
        put (out, (uint64_t) (t - before));
        before = t;
    };
    put (out, played.size());
    for (const auto& n : played)
    {
        step (n.start);
        put (out, (uint64_t) std::llround (std::max (0.0f, n.length) * ticks));
        out.push_back (n.pitch);
        out.push_back (n.velocity);
        out.push_back (n.node);
    }
    before = 0;
    put (out, barLines.size());
    for (const auto b : barLines)
        step (b);
    before = 0;
    put (out, marks.size());
    for (const auto& m : marks)
    {
        step (m.at);
        put (out, (uint64_t) (m.number + 1));
    }
    return out;
}

bool History::load (const uint8_t* data, size_t size)
{
    *this = {};
    if (size == 0 || data[0] != format)
        return false;
    Reader r { data + 1, data + size };
    const auto end = (double) r.next() / ticks;
    double at = 0.0;
    const auto step = [&] { return at += (double) r.next() / ticks; };
    for (auto n = std::min<uint64_t> (r.next(), mostNotes); n > 0 && r.ok; --n)
    {
        Played p;
        p.start = step();
        p.length = (float) ((double) r.next() / ticks);
        if (r.end - r.at < 3)
            r.ok = false;
        else
        {
            p.pitch = (uint8_t) (*r.at++ & 127);
            p.velocity = (uint8_t) std::max (1, *r.at++ & 127);
            p.node = (uint8_t) (*r.at++ % 12);
            played.push_back (p);
        }
    }
    at = 0.0;
    for (auto n = std::min<uint64_t> (r.next(), 100000); n > 0 && r.ok; --n)
        barLines.push_back (step());
    at = 0.0;
    for (auto n = std::min<uint64_t> (r.next(), 100000); n > 0 && r.ok; --n)
    {
        const auto when = step();
        marks.push_back ({ when, (int) std::min<uint64_t> (r.next(), 10000) - 1 });
    }
    clock = end;
    if (! r.ok || ! std::isfinite (end))
    {
        *this = {};
        return false;
    }
    return true;
}

} // namespace fd17
