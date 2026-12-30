#pragma once

#include <JuceHeader.h>

#include "../common/LookAndFeel.h"

#include "ClipComponents.h"
#include "TimelineGrid.h"

#include "../../controllers/EditState.h"
#include "../../viewmodels/timeline/TrackPitchAxis.h"

#include <common/Utilities.h>  // from Tracktion, for FlaggedAsyncUpdater

namespace MoTool {

class TrackDevicesPanel;

//==============================================================================
/**
 * Component for track header containing track name and controls
 */
class TrackHeaderComponent : public Component,
                             private ValueTree::Listener {
public:
    TrackHeaderComponent(EditViewState&, te::Track::Ptr);
    ~TrackHeaderComponent() override;

    void paint(Graphics& g) override;
    void mouseDown(const MouseEvent& e) override;
    void resized() override;

private:
    void valueTreePropertyChanged(ValueTree&, const Identifier&) override;
    void valueTreeChildAdded(ValueTree&, ValueTree&) override;
    void valueTreeChildRemoved(ValueTree&, ValueTree&, int) override;

    EditViewState& editViewState;
    te::Track::Ptr track;

    ValueTree inputsState;
    Label trackName;
    TextButton armButton {"R"}, muteButton {"M"}, soloButton {"S"}, inputButton {"I"};
};

//==============================================================================
/**
 * Component for track body containing clips and timeline content
 */
class TrackBodyComponent : public Component,
                       private ValueTree::Listener,
                       private FlaggedAsyncUpdater,
                       private ZoomViewState::Listener,
                       private ChangeListener,
                       private TimelineGrid::Listener {
public:
    /** The row's pitch axis is for its PSG clips. */
    TrackBodyComponent(EditViewState&, TimelineGrid& g, te::Track::Ptr, TrackPitchAxis&);
    ~TrackBodyComponent() override;

    void paint(Graphics& g) override;
    void paintOverChildren(Graphics& g) override;
    void mouseDown(const MouseEvent& e) override;
    void resized() override;

    /** The rows of a body `height` tall that its clips' bodies take: under the clip headers, inset for
        the ring around a selected clip. The row's keys stand beside them. */
    static Range<int> getClipBodyRows(const EditViewState&, int height);

private:
    void changeListenerCallback(ChangeBroadcaster*) override;

    void valueTreePropertyChanged(ValueTree&, const Identifier&) override;
    void valueTreeChildAdded(ValueTree&, ValueTree&) override;
    void valueTreeChildRemoved(ValueTree&, ValueTree&, int) override;
    void valueTreeChildOrderChanged(ValueTree&, int, int) override;
    void viewRangeChanged() override;
    void gridChanged() override;

    void handleAsyncUpdate() override;

    void buildClips();
    void buildRecordClips();
    /** Has the row's MIDI clips draw their notes, all on one scale that has every note of them in view. */
    void updateMidiClips();

    EditViewState& editViewState;
    te::Track::Ptr track;
    TimelineGrid& grid;
    TrackPitchAxis& pitchAxis;

    OwnedArray<ClipComponent> clips;
    OwnedArray<ClipHeader> clipHeaders;
    std::unique_ptr<RecordingClipComponent> recordingClip;

    bool updateClips = false, updatePositions = false, updateRecordClips = false, updateSelection = false,
         updateNotes = false;
};


//==============================================================================
/** What stands beside a track row's notes, between its header and its body: the keys, as a piano's or as
    blocks (View > Keys), with the white keys named on them. Level with the bodies of the row's clips, so
    each stands beside its lane, and drawn from the row's pitch axis as the lanes are. The lane's colour
    alone when the row has none to show. Clicks go through to the row, which selects its track, or on a
    right click opens the keys' menu. */
class TrackKeysComponent : public Component,
                           private ChangeListener {
public:
    TrackKeysComponent(EditViewState&, te::Track::Ptr, TrackPitchAxis&);
    ~TrackKeysComponent() override;

    void paint(Graphics& g) override;

private:
    /** The track was selected or not, or the keys' mode changed. */
    void changeListenerCallback(ChangeBroadcaster*) override { repaint(); }

    EditViewState& editViewState;
    te::Track::Ptr track;
    TrackPitchAxis& pitchAxis;
};

//==============================================================================
/** In Viz mode with the scopes side by side under the notes, the gap between them: drag it to give the
    scopes more or less of every row. In Classic colours it is drawn as a rule. */
class VizScopesGap : public Component {
public:
    explicit VizScopesGap(EditViewState& evs);
    void paint(Graphics& g) override;
    void mouseDrag(const MouseEvent& e) override;

private:
    EditViewState& editViewState;
};

//==============================================================================
/**
 * Container component for track row, handling resizing and height synchronization
 * Its function is to only resize the track row as a whole
 * and to sync track height with a view state
 */
class TrackRowComponent : public Component,
                          private TrackViewState::Listener {
public:
    TrackRowComponent(EditViewState&, TimelineGrid& g, te::Track::Ptr);
    ~TrackRowComponent() override;

    void mouseDown(const MouseEvent& e) override;
    void paint(Graphics& g) override;
    void resized() override;

    void trackViewStateChanged() override;

    int getTrackHeight() const noexcept;
    /** Height the row needs for its devices; 0 without them. */
    int getMinimumHeight() const;
    /** The divider under the row, which drags its height: 0 for none. */
    void setDividerHeight(int height);

    static constexpr int resizerHeight = 2;        // Studio's divider
    static constexpr int playerDividerHeight = Space::margin;  // the Player's and Viz mode's, between panels

    /** What the row's PSG clips place their notes and lanes on. */
    TrackPitchAxis pitchAxis;
    TrackHeaderComponent header;
    TrackKeysComponent keys;
    TrackBodyComponent body;
    /** The track's devices, fixed, when the view shows footers; in Viz mode its chip's scopes. */
    std::unique_ptr<Component> footer;
    /** The track's full height, as its notes, apart from them and from the window edge. */
    static inline const BorderSize<int> footerPadding {0, Space::margin, 0, Space::margin};
    /** Scopes under the notes: below the gap to drag, to the row's bottom, apart from the window edge. */
    static inline const BorderSize<int> scopesBandPadding {Space::margin, 0, 0, Space::margin};

private:
    /** Takes the footer's area from the row's: the devices, or Viz mode's scopes beside, under or
        instead of the notes. */
    Rectangle<int> takeFooterArea(Rectangle<int>& r);

    EditViewState& editViewState;
    te::Track::Ptr track;
    TrackViewState trackViewState;
    ResizableEdgeComponent resizer;
    int dividerHeight_ = resizerHeight;

    /** A drag can't make the row shorter than its devices need. */
    void updateMinimumHeight();
    VizScopesGap scopesGap {editViewState};
};


class TrackHeaderOverlayComponent : public Component, private te::ValueTreeAllEventListener {
public:
    TrackHeaderOverlayComponent(EditViewState& evs);
    ~TrackHeaderOverlayComponent() override;
    void paint(Graphics& g) override;
    void resized() override;
    void valueTreeChanged() override {}
    void valueTreePropertyChanged(ValueTree&, const Identifier&) override;


private:
    EditViewState& editViewState;
    ComponentBoundsConstrainer constrainer;
    ResizableEdgeComponent resizer {this, &constrainer, ResizableEdgeComponent::Edge::rightEdge};
};

//==============================================================================
/** The column at the right of the track rows when the view shows footers: the devices, or in
    Viz mode the scopes. Drag the gap at its left edge, before the devices or scopes, to resize it. */
class TrackFooterOverlayComponent : public Component, private te::ValueTreeAllEventListener {
public:
    TrackFooterOverlayComponent(EditViewState& evs);
    ~TrackFooterOverlayComponent() override;
    void paint(Graphics& g) override;
    void resized() override;
    void setMaximumWidth(int width) { constrainer.setMaximumWidth(width); }
    void valueTreeChanged() override {}
    void valueTreePropertyChanged(ValueTree&, const Identifier&) override;

private:
    EditViewState& editViewState;
    ComponentBoundsConstrainer constrainer;
    ResizableEdgeComponent resizer {this, &constrainer, ResizableEdgeComponent::Edge::leftEdge};
};

//==============================================================================
/**
 * Container component that holds all track rows and manages track layout
 */
class TracksContainerComponent : public Component,
                                 private FlaggedAsyncUpdater,
                                 private ChangeListener,
                                 private ComponentListener,
                                 private ValueTree::Listener,
                                 private ZoomViewState::Listener,
                                 private TimelineGrid::Listener
{
public:
    TracksContainerComponent(te::Edit& e, EditViewState& evs, TimelineGrid& g);

    ~TracksContainerComponent() override;

    void mouseDown(const MouseEvent& e) override;
    void resized() override;
    void paint(Graphics& g) override;
    int getIdealHeight() const;
    /** Height the rows need when they fit the view. */
    int getMinimumHeight() const;
    void setAutoFitTrackHeights(bool enabled);

    /** Shares `total` among rows in proportion to their current heights; a row that would get
        less than its minimum keeps the minimum and the others share the rest. */
    static Array<int> fitHeights(const Array<int>& current, const Array<int>& minimum, int total);

    std::function<void()> onRowsChanged;  // the rows were rebuilt, so their minimum height may differ

    /** In Viz mode with the scopes under the notes, each row's from the gap above them to the row's
        bottom, in this component's coordinates: no timeline there. */
    Array<Rectangle<int>> getScopesBands() const;

private:
    te::Edit& edit;
    EditViewState& editViewState;
    OwnedArray<TrackRowComponent> trackRows;
    TrackHeaderOverlayComponent trackHeaderOverlay {editViewState};
    TrackFooterOverlayComponent trackFooterOverlay {editViewState};
    bool updateTracks = false;
    bool needsRepaint = false;
    bool needsResize = false;
    bool autoFitTrackHeights_ = false;
    int lastFitHeight_ = 0;
    Rectangle<int> gridRect;
    TimelineGrid& grid;

    void valueTreeChildAdded(juce::ValueTree&, juce::ValueTree& c) override;
    void valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree& c, int) override;
    void valueTreeChildOrderChanged(juce::ValueTree& v, int a, int b) override;

    void viewRangeChanged() override;
    void gridChanged() override;
    void changeListenerCallback(ChangeBroadcaster*) override;
    void componentMovedOrResized(Component& /*component*/, bool /*wasMoved*/, bool /*wasResized*/) override;

    void handleAsyncUpdate() override;
    void buildTracks();
    /** The devices or scopes have a column of their own at the right, after a gap to drag. */
    bool hasFooterGap() const {
        return editViewState.showFooters && editViewState.showsNotes() && ! editViewState.areVizScopesUnderNotes();
    }
};


}  // namespace MoTool
