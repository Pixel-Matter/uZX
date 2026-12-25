#pragma once

#include <JuceHeader.h>

namespace MoTool {

/** Playback covers the whole edit: it stops once the end has been heard, unless recording
    or looping with the loop end still ahead. An empty loop range becomes the whole edit, and a loop range that is the whole
    edit follows its end as clips change; any other loop range stays where it was set.
    Rides on the transport's periodic position updates; create one per edit. */
class PlayWholeEdit : private juce::ValueTree::Listener,
                      private juce::AsyncUpdater
{
public:
    explicit PlayWholeEdit(tracktion::Edit& e) : edit_{e}, end_{getEnd(e)} {
        edit_.state.addListener(this);
        handleAsyncUpdate();
    }

    ~PlayWholeEdit() override {
        edit_.state.removeListener(this);
    }

    /** Moves the transport back to the start when it is parked at or past the end,
        so Play after an automatic stop replays the edit instead of stopping at once. */
    static void rewindIfAtEnd(tracktion::Edit& edit) {
        auto& transport = edit.getTransport();
        if (transport.getPosition() >= getEnd(edit))
            transport.setPosition({});
    }

    /** Where the edit ends, and a loop range over the whole of it with it. */
    static tracktion::TimePosition getEnd(tracktion::Edit& edit) {
        return tracktion::toPosition(edit.getLength());
    }

    /** Times within a microsecond are one time, in seconds: a saved edit reads its times back from text. */
    static constexpr double tolerance = 1.0e-6;

    /** Whether `loop` is the whole of an edit that ends at `end`: the range an edit has until another is set. */
    static bool isWholeEdit(tracktion::TimeRange loop, tracktion::TimePosition end) {
        return loop.getStart().inSeconds() < tolerance && std::abs((loop.getEnd() - end).inSeconds()) < tolerance;
    }

private:
    tracktion::Edit& edit_;
    tracktion::TimePosition end_;  // the edit's end when the loop range was last checked

    // Async: the edit's cached length is invalidated by its own listener, which may run after this one.
    void handleAsyncUpdate() override {
        auto& transport = edit_.getTransport();
        const auto loop = transport.getLoopRange();
        const auto end = getEnd(edit_);
        if (loop.getLength().inSeconds() < tolerance || isWholeEdit(loop, end_))
            transport.setLoopRange({tracktion::TimePosition(), end});
        end_ = end;
    }

    void valueTreeChildAdded(juce::ValueTree&, juce::ValueTree& child) override {
        if (tracktion::Clip::isClipState(child) || tracktion::TrackList::isTrack(child))
            triggerAsyncUpdate();
    }

    void valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree& child, int) override {
        valueTreeChildAdded(child, child);
    }

    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& prop) override {
        if (tracktion::Clip::isClipState(tree) && (prop == tracktion::IDs::start || prop == tracktion::IDs::length)) {
            triggerAsyncUpdate();
            return;
        }

        auto& transport = edit_.getTransport();
        if (tree != transport.state || prop != tracktion::IDs::position
            || !transport.isPlaying() || transport.isRecording())
            return;

        const auto end = getEnd(edit_);
        const auto position = tracktion::TimePosition::fromSeconds(static_cast<double>(tree[tracktion::IDs::position]));
        if (transport.looping && position < transport.getLoopRange().getEnd())
            return;  // the loop end takes it back; past it, playback plays on to the end
        auto* context = transport.getCurrentPlaybackContext();
        if (position < end || (context != nullptr && context->getAudibleTimelineTime() < end))
            return;

        transport.stop(false, false);
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PlayWholeEdit)
};

}  // namespace MoTool
