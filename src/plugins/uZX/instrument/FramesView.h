#pragma once

#include <JuceHeader.h>
#include <array>
#include <functional>
#include <optional>

#include "InstrumentSteps.h"

namespace MoTool::uZX {

//==============================================================================
/**
    A layer of an instrument frame by frame, a lane for each parameter steps can move, one under another on one
    ruler. What the chip gets is found by playing the instrument on a test note, so envelopes, LFOs and steps all
    show. The steps are drawn over it, where they are played, and with the pointer. From the frame the test note's
    key is let go in, they are those of the release.
    See docs/design/instruments.md.
*/
class FramesView : public Component,
                   public TooltipClient,
                   private ValueTree::Listener,
                   private AsyncUpdater
{
public:
    static constexpr int numFrames = 64;

    explicit FramesView(UndoManager&);
    ~FramesView() override;

    /** Shows a layer by its number (InstrumentLayers::getLayer). */
    void show(const ValueTree& instrument, size_t layerNumber);

    static constexpr int getNeededWidth() { return labelWidth + numFrames * frameWidth; }
    static int getNeededHeight();

    /** Where a frame of a lane is, by the lane's place in stepLanes. */
    Rectangle<int> getCell(size_t lane, int frame) const;
    /** What the chip gets in a frame, in the unit of the lane's steps; nothing once the layer has ended. */
    std::optional<float> getPlayed(size_t lane, int frame) const;
    /** The frame the test note's key is let go in. */
    int getKeyUp() const { return keyUp_; }
    void setKeyUp(int frame);

    void paint(Graphics&) override;
    void resized() override;
    void mouseMove(const MouseEvent&) override;
    void mouseExit(const MouseEvent&) override;
    void mouseDown(const MouseEvent&) override;
    void mouseDrag(const MouseEvent&) override;
    void mouseUp(const MouseEvent&) override;
    String getTooltip() override;

    /** Shows a lane's menu: a test chooses from it instead. */
    std::function<void(PopupMenu)> showMenu = [](PopupMenu menu) { menu.showMenuAsync({}); };

private:
    static constexpr int labelWidth = 46, frameWidth = 6, rulerHeight = 14, laneGap = 3;

    /** A frame as the chip gets it. */
    struct Frame
    {
        bool sounds = false;
        std::array<float, stepLanes.size()> values {};
        std::array<bool, stepLanes.size()> heard {};  // whether the value is of something that is on
    };

    /** A press that draws, in one lane. */
    struct Stroke
    {
        size_t lane;
        Point<float> last;           // where the pointer was
        std::optional<int> painted;  // what every frame gets, wherever the pointer is
    };

    ValueTree getLayer() const;
    LaneSteps getSteps(size_t lane) const;
    /** The value of a lane that has no steps. */
    int getValueWithout(size_t lane) const;
    /** Draws from where the pointer was to where it is. */
    void drawTo(Point<float>);
    PopupMenu makeMenu(size_t lane, int frame);

    void play();

    Rectangle<int> getLaneArea(size_t lane) const { return lanes_[lane]; }
    std::optional<size_t> laneAt(float y) const;
    static int frameAt(float x);
    float yOf(size_t lane, float value) const;
    int valueAt(size_t lane, float y) const;
    static String describe(size_t lane, float value);

    void paintLane(Graphics&, size_t lane) const;
    void paintSteps(Graphics&, size_t lane, const LaneSteps&) const;
    void paintShapes(Graphics&, size_t lane, const LaneSteps&) const;
    void paintRuler(Graphics&) const;
    void setHover(std::optional<Point<int>>);

    void valueTreePropertyChanged(ValueTree&, const Identifier&) override { triggerAsyncUpdate(); }
    void valueTreeChildAdded(ValueTree&, ValueTree&) override { triggerAsyncUpdate(); }
    void valueTreeChildRemoved(ValueTree&, ValueTree&, int) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override { play(); }

    UndoManager& undo_;
    ValueTree instrument_;
    size_t layerNumber_ = 0;
    int keyUp_ = numFrames * 3 / 4;

    ChipLayer layer_;  // as its knobs set it
    std::array<Frame, numFrames> frames_ {};
    std::array<int, stepLanes.size()> ranges_ {};  // the value at the top edge of a lane that goes both ways: enough for what it shows
    std::array<Rectangle<int>, stepLanes.size()> lanes_ {};
    std::optional<Stroke> stroke_;
    std::optional<Point<int>> hover_;  // a frame, and a lane by its place

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FramesView)
};

}  // namespace MoTool::uZX
