#pragma once

#include "Controls.h"
#include "Processor.h"
#include "dsp/Camera.h"
#include "dsp/WireEdit.h"

namespace fd17
{

// The field, seen as a box: rails are walls through it, and a node flies at the depth of its
// pitch, high notes in front. Every hit leaves its dots on the rail. Clicking a node locks on
// to it, clicking a rail picks it, dragging a rail moves it, or widens it by its handles, and
// dragging anywhere else turns the box. Wires from older projects are thin walls.
class Field : public juce::Component,
              public juce::SettableTooltipClient
{
public:
    static constexpr int boxWidth = 248, boxHeight = 304, boxMargin = 10; // the picked thing's box, docked at the right

    explicit Field (Processor&);

    int picked() const { return pickedWire; } // or -1
    int target() const { return lockedNode; } // the node that's locked on to, or -1
    void pick (int wire);
    void lockOn (int node);
    void letGo();
    void removePicked();
    void addRail(); // in the widest gap
    void refreshButtons() { rails.refresh(); }
    void setLitNode (int); // its line is under the mouse; -1 for none
    int hoveredNode() const { return under.kind == Kind::Node ? under.index : -1; }
    bool isSounding (int node) const { return soundingOn (node) != nullptr; }
    float locking() const; // 0 to 1, as the sight closes in

    void advance (double seconds);       // one frame: takes the nodes' places and the hits
    void setGrow (float g) { grow = g; } // after a roll, rails draw in from their quiet ends, 0 to 1
    void setAlone (bool);                // nothing else is on screen: it turns by itself, and its buttons go away
    bool isAlone() const { return alone; }
    void setFront (bool);
    bool isFront() const { return front; }
    void setOpacity (float); // of the box and the rails
    float opacity() const { return railsShown; }
    std::function<void()> onPick, onShowUi;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    // The close-ups in the boxes: the node as it flies, and the picked rail seen straight on,
    // pitch across and loudness up.
    void paintTarget (juce::Graphics&, juce::Rectangle<float>) const;
    void paintWall (juce::Graphics&, juce::Rectangle<float>) const;

    enum class Kind { Nothing, Node, Rail, Handle, End, Played };
    struct Under
    {
        Kind kind = Kind::Nothing;
        int index = -1; // of the node, or the rail
        int side = 0;   // -1 or 1: which handle, or a wire's soft or loud end
        int maker = -1; // the node whose dots are there
    };
    Under whatIsAt (juce::Point<float>) const;
    juce::Point<float> nodeOnScreen (int node) const { return at (placeOf (node)); }
    juce::Point<float> handleOnScreen (int wire, int side) const;

private:
    using Point2 = juce::Point<float>;
    static constexpr int trailLength = 40, longestPath = 400;
    static constexpr size_t mostPlayed = 160, mostRecent = 3;
    static constexpr float trailStep = 0.025f, dotsLast = 32.0f; // seconds, beats

    // A hit that made a note, for as long as its dots stay.
    struct Played
    {
        Hit hit;
        Point2 where;      // on the front of the box, from its middle
        Point2 along;      // the way its rail lies
        float velocity = 0.0f, age = 0.0f, inside = 0.0f, rings = 0.0f, ringsFor = 0.0f; // beats
        int serial = 0;
        juce::String name;
        std::vector<Point2> before, path; // how the node came, and its way since
        bool isSounding() const { return inside > 0.0f || rings > 0.0f; }
        float left() const { return inside > 0.0f ? 1.0f : rings / juce::jmax (0.001f, ringsFor); }
    };
    struct Missed { int node; Point2 where; float age = 0.0f; }; // Chance skipped it
    struct Line; // where a rail is on the front of the box

    void takeHits (float beats);
    void take (const Hit&);
    Point2 at (Place p) const { const auto s = camera.see (p); return { s.x, s.y }; }
    float depthOf (int node) const;
    Place placeOf (int node) const { const auto& p = trails[(size_t) node][(size_t) head]; return { p.x, p.y, depthOf (node) }; }
    float sizeOf (int node) const;
    const Played* lastOn (int node) const;
    const Played* soundingOn (int node) const;
    juce::Rectangle<float> playedBox (int index) const { return { (float) getWidth() - 112.0f, 24.0f + (float) index * 138.0f, 100.0f, 88.0f }; }
    void showChrome();
    void setCursorFor (const Under&);

    void paintBox (juce::Graphics&, const Palette&) const;
    void paintRail (juce::Graphics&, const Palette&, int index) const;
    void paintDots (juce::Graphics&, const Palette&);
    void paintTrail (juce::Graphics&, const Palette&, int node) const;
    void paintNotes (juce::Graphics&, const Palette&) const;
    void paintMisses (juce::Graphics&, const Palette&) const;
    void paintNode (juce::Graphics&, const Palette&, int node, Point2 where, float size, bool big) const;
    void placeTags();
    void paintTag (juce::Graphics&, const Palette&, int index) const;
    void paintPlayed (juce::Graphics&, const Palette&) const;
    void paintLock (juce::Graphics&, const Palette&) const;
    void paintGrid (juce::Graphics&, const Palette&, juce::Rectangle<float>, Point2 middle, float scale) const;
    static float dotStrength (const Played&);
    template <typename Draw>
    static void eachDot (const Played&, Draw&&);
    template <typename Map>
    static void paintDotsOf (juce::Graphics&, const Played&, juce::Colour, Map&&);

    Processor& processor;
    Patch drawn; // what's on screen: a roll shows when it lands
    Camera camera;
    Camera::Angle looksAt, wanted;
    bool front = false, alone = false, still = prefersReducedMotion();
    float shownWidth = 0.0f; // of the part the box is fitted in
    float grow = 1.0f, railsShown = 1.0f;

    int pickedWire = -1, lockedNode = -1, litNode = -1;
    double sinceLock = 10.0, clock = 0.0, idle = 0.0; // seconds
    bool flownFrom = false;
    Point2 lockFrom, lastMouse;

    Under under, held;
    bool isTurning = false, hasMoved = false;
    Point2 heldAt, heldFrom; // on screen, and on the front of the box in field units
    Camera::Angle heldAngle;
    Wire heldWire; // as it was when picked up

    std::array<std::array<Point2, trailLength>, maxNodes> trails; // on the front of the box, newest at head
    int head = 0, filled = 0, serial = 0;
    float sinceStep = 0.0f;
    std::vector<Played> played; // oldest first
    std::vector<Missed> misses;
    juce::Image dotLayer;
    std::array<float, maxWires> flashes {};
    struct Tag { juce::Rectangle<float> box; float name = 0.0f, bar = 0.0f; };
    std::array<Tag, maxWires> tags;

    Segments view;
    OutlineButton add, showUi;
    SectionButtons rails; // Random for the rails alone
    Dial opacityDial;
    juce::VBlankAttachment frames;
    double lastFrame = 0.0;
};

} // namespace fd17
