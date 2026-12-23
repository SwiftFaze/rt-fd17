#pragma once

// Everything played in the last ten minutes, on a clock of its own that only runs while
// notes can come. Beats throughout. The audio thread sends items, the message thread keeps
// them.

#include <cstdint>
#include <deque>
#include <vector>

namespace fd17
{

struct HistoryItem
{
    enum class Kind : uint8_t { NoteOn, NoteOff, Bar, Roll };
    Kind kind = Kind::NoteOn;
    uint8_t pitch = 0, velocity = 0, node = 0;
    int number = 0;     // of a roll
    double at = 0.0;
    float length = 0.0f; // what a note is meant to last. A NoteOff can cut it short
};

struct Played
{
    double start = 0.0;
    float length = 0.0f;
    uint8_t pitch = 0, velocity = 0, node = 0;
    bool operator== (const Played& o) const { return start == o.start && length == o.length && pitch == o.pitch && velocity == o.velocity && node == o.node; }
};

struct RollMark { double at = 0.0; int number = 0; };
struct Span
{
    double start = 0.0, end = 0.0;
    double length() const { return end - start; }
};

class History
{
public:
    static constexpr size_t mostNotes = 60000;
    static constexpr double minutes = 10.0;
    static constexpr double longestNote = 64.0; // how far before a view a note in it can start

    void add (const HistoryItem&);
    void moveTo (double now, double bpm); // the clock, and forgets what's too old

    const std::deque<Played>& notes() const { return played; }
    const std::deque<double>& bars() const { return barLines; }
    const std::deque<RollMark>& rolls() const { return marks; }
    double now() const { return clock; }
    double oldest() const; // where there's something to see from
    bool isEmpty() const { return played.empty(); }

    // Out to the bar lines on both sides.
    Span snapped (Span) const;
    // The last bars that are over, or what there is.
    Span lastBars (int count) const;
    // What starts inside, counted from its start and cut at its end.
    std::vector<Played> notesIn (Span) const;
    size_t firstNoteFrom (double beat) const;
    int numberAt (double beat) const; // of the roll playing then, or -1

    std::vector<uint8_t> save() const;
    bool load (const uint8_t* data, size_t size); // false, and empty, when it makes no sense

private:
    std::deque<Played> played; // by start
    std::deque<double> barLines;
    std::deque<RollMark> marks;
    double clock = 0.0;
};

} // namespace fd17
