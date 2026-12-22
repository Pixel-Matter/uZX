#pragma once

#include <JuceHeader.h>

#include <memory>
#include <optional>

#include "../../controllers/EditState.h"
#include "../../formats/video/Scenario.h"
#include "VideoRenderJob.h"

namespace MoTool {

class PlayerDocumentComponent;
namespace uZX {
class AYChipPlugin;
}

//==============================================================================
/**
    The frames of a scenario's video (Scenario::Scenario): the Player's window, its document drawn off screen
    at the scenario's size and scale, as the scenario's events change it frame by frame. Events act as the
    Player's commands do, on a view of its own: Viz mode rebuilds the document, as PlayerController does; a
    solo or mute changes the chip's or the track's switch, which the sound renders with from that frame on.

    Nothing runs on the wall clock: the playhead is the frame's, and the level meters read once per
    LedMeter::levelRefreshHz of the video's time, the master meter the frame's own sound. The CPU meter
    shows no load, and the Play button the edit playing.
*/
class ScenarioScene : public VideoScene
{
public:
    ScenarioScene(tracktion::Edit&, const Scenario::Scenario&);
    ~ScenarioScene() override;

    /** Why the scenario can't play on the edit, such as a solo of a chip it doesn't have; empty if it can. */
    juce::String check() const;

    void startFrame(int frame) override;
    void drawFrame(juce::Image&, int frame, tracktion::TimePosition playhead, std::array<float, 2> peak) override;

private:
    /** A change of the view that takes a while: from one zoom or start to another. */
    struct Animation
    {
        int startFrame = 0, frames = 1;
        Scenario::Ease ease = Scenario::Ease::linear;
        double fromTimePerPixel = 0.0, toTimePerPixel = 0.0;  // 0: the zoom stays
        std::optional<double> fromStart, toStart;             // the view's start, when it moves to one
        /** Where it is at `frame`, 0 to 1. */
        double progress(int frame) const;
    };

    tracktion::TimePosition playheadAt(int frame) const;
    void apply(const Scenario::Event&, int frame);
    void zoom(const Scenario::Event&, int frame);
    void soloOrMute(const Scenario::Event&);
    /** Moves the view on by the animations at `frame`, ending those done. */
    void animate(int frame);
    /** As PlayerController::showView: the view rebuilt for Viz mode or out of it, or for new Viz options. */
    void showView();
    bool followsPlayhead() const { return vizMode || follow; }
    /** The chips, in the order of their tracks. */
    juce::Array<uZX::AYChipPlugin*> getChips() const;

    tracktion::Edit& edit;
    const Scenario::Scenario scenario;
    const juce::Array<juce::Range<double>> sections;
    tracktion::SelectionManager selection;
    EditViewState view;
    std::unique_ptr<PlayerDocumentComponent> document;

    bool vizMode = false, follow = true;
    VizOptions options;
    size_t nextEvent = 0;
    std::optional<Animation> zoomAnimation, scrollAnimation;
    int meterReads = 0;                // how many times the level meters have read their levels
    std::array<float, 2> meterPeak{};  // the loudest sound since the master meter last read it

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ScenarioScene)
};

}  // namespace MoTool
