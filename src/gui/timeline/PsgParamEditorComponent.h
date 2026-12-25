#pragma once

#include <JuceHeader.h>

#include "TimelineGrid.h"
#include "../../controllers/EditState.h"
#include "../../models/PsgClip.h"


namespace MoTool {


class PsgParamList {
public:
    PsgParamList(const PsgClip& c, PsgParamType type);
    ~PsgParamList();

    int size() const;
    ParameterScale getScale() const;
    int findIndex(te::TimePosition pos) const;
    int findPrevActiveIndex(int idx) const;
    bool isActive(int idx) const;
    /** Whether any frame sets the parameter. One that none sets has no line. */
    bool isSetAnywhere() const;
    te::TimePosition getTime(int idx) const;
    float getValue(int idx) const;
    /** What the parameter holds at `time`: the value of the last frame at or before it, else the first's. */
    float getValueAt(te::TimePosition time) const;

private:
    const PsgClip& clip;
    const PsgParamType paramType;
    const Array<PsgParamFrame*>& frames;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PsgParamList)
};


/** Shows one parameter of the PSG clips of a track as stepped lines, on the time axis of the grid it is
    given (TimelineGrid::getZoom), as wide as that zoom's view. The track is the one of the clip it is given,
    the open clip: that clip's line is lit, with its points, the same whatever is selected, and the lines of
    the track's other PSG clips are dim. A line steps at each frame that sets the parameter and holds the last
    value to the clip's end, as the register does; a parameter the clip never sets has no line. Each line is
    drawn within its clip's extent, which ClipEditor::paintTrackClipFrames() marks for every clip of the
    track. Display only: a click on the open clip's line selects the clip, and a click in another PSG clip's
    extent opens that clip (ClipEditor::open). */
class PsgParamEditorComponent: public Component,
                               private ZoomViewState::Listener,
                               private TimelineGrid::Listener,
                               private ValueTree::Listener  // of the open clip's track
{
public:
    PsgParamEditorComponent(EditViewState& evs, TimelineGrid& g);
    ~PsgParamEditorComponent() override;

    /** Shows `clip` as the open one, with its track's other clips, until another is set, whatever is
        selected; nullptr shows none. */
    void setClip(PsgClip* clip);
    void setCurrentParam(PsgParamType param);
    PsgParamType getCurrentParam() const { return currentParam; }
    /** False before a clip is set, and once the shown clip is deleted. */
    bool hasClip() const { return currentClip.get() != nullptr; }

    void paint(Graphics& g) override;
    bool hitTest(int x, int y) override;
    void mouseDown(const MouseEvent& e) override;

private:
    void viewRangeChanged() override { repaint(); }
    void gridChanged() override { repaint(); }
    // A clip of the track that moved, changed or came or went is drawn again
    void valueTreePropertyChanged(ValueTree& tree, const Identifier&) override;
    void valueTreeChildAdded(ValueTree& parent, ValueTree& child) override;
    void valueTreeChildRemoved(ValueTree& parent, ValueTree& child, int) override;
    void valueTreeChildOrderChanged(ValueTree& parent, int, int) override;

    /** The line of `clip`'s parameter within the clip's extent: lit and with its points for the open clip. */
    void paintCurve(Graphics& g, const PsgClip& clip, bool isOpen);
    /** The PSG clip of the track that a click at `x` opens: one whose extent `x` is in, where the open clip
        is not. nullptr if none. */
    PsgClip* getClipToOpenAt(int x) const;

    float timeToX(te::TimePosition t) const;
    float valueToY(float value) const;
    Point<float> getPosition(const PsgParamList& params, int idx) const;
    void paintGrid(Graphics& g);

    static constexpr float pointRadius = 5.0f;
    static constexpr float dimAlpha = 0.4f;  // of the line of a clip that is not the open one

    EditViewState& editViewState;  // for the selection
    TimelineGrid& grid;
    ZoomViewState& zoom;  // the grid's
    // Frames are read through the clip at each use, so a deleted clip leaves nothing dangling
    tracktion::SafeSelectable<PsgClip> currentClip;
    ValueTree trackState;  // of the open clip's track, to hear of its clips
    PsgParamType currentParam;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PsgParamEditorComponent)
};


/** Wrapper component that adds parameter type selector in the left padding. It starts on the parameter
    chosen last in this view (EditViewState::clipEditorPsgParameter), and a click on a row is the next choice. */
class PsgParamEditorWrapper : public Component,
                               private ListBoxModel {
public:
    PsgParamEditorWrapper(EditViewState& evs, TimelineGrid& g);
    ~PsgParamEditorWrapper() override;
    /** The clip whose parameters are shown: see PsgParamEditorComponent::setClip(). */
    void setClip(PsgClip* clip);
    /** The width of the parameter list. The editor takes the rest, so the owner gives the width that starts
        the editor at the timeline's left edge (EditViewState::getTimelineLeft). 0 until set. */
    void setListWidth(int width);
    void resized() override;
    void paint(Graphics& g) override;

    // ListBoxModel overrides
    int getNumRows() override;
    void paintListBoxItem(int rowNumber, Graphics& g, int width, int height, bool rowIsSelected) override;
    void listBoxItemClicked(int row, const MouseEvent&) override;

private:
    EditViewState& editViewState_;  // keeps the chosen parameter (clipEditorPsgParameter)
    PsgParamEditorComponent editor_;
    ListBox paramList_;
    int listWidth_ = 0;

    std::vector<PsgParamType::Enum> paramTypes_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PsgParamEditorWrapper)
};


}  // namespace MoTool