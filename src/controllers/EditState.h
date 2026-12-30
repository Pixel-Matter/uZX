#pragma once

#include <JuceHeader.h>

#include <common/Utilities.h>  // from Tracktion, for FlaggedAsyncUpdater

#include "PlayheadClock.h"
#include "../models/NoteEdits.h"
#include "../models/PsgParameter.h"

namespace MoTool {

namespace IDs
{
    #define DECLARE_ID(name)  const Identifier name(#name);
    DECLARE_ID(EDITVIEWSTATE)
    DECLARE_ID(headersWidth)
    DECLARE_ID(vizScopesWidth)
    DECLARE_ID(vizScopesShare)
    DECLARE_ID(footersWidth)
    DECLARE_ID(clipEditorClip)
    DECLARE_ID(clipEditorHeight)
    DECLARE_ID(preservePsgTimingOnTempoChange)
    DECLARE_ID(snapPlayheadToGrid)

    DECLARE_ID(ZOOMVIEWSTATE)
    DECLARE_ID(CLIPEDITORZOOM)
    DECLARE_ID(viewStartTime)
    DECLARE_ID(viewTimePerPixel)
    DECLARE_ID(viewY)
    DECLARE_ID(viewUnitHeight)
    DECLARE_ID(followPlayback)

    DECLARE_ID(VIEWSTATE)
    DECLARE_ID(height)
    #undef DECLARE_ID
}

namespace te = tracktion;

//==============================================================================
/**
 * ZoomViewState manages the zoom and pan state for the timeline view
 */
class ZoomViewState :
        private FlaggedAsyncUpdater,
        private ValueTree::Listener,
        private te::TransportControl::Listener {
public:

    // Actually we do not need to use listeners in every ValueTree state wrapper,
    // IDs and ValueTree::Listener are enough.
    // But with Listener we can achieve encapsulation of the state properties
    class Listener {
    public:
        virtual ~Listener() = default;
        virtual void viewRangeChanged() = 0;
        virtual void playheadMoved() {}
        /** Follow turned on or off, suspended or resumed. */
        virtual void followChanged() {}
    };

    /** Scrolls and zooms by `state`: the edit's ZOOMVIEWSTATE or a copy of it, or the tree of another time
        view of the edit, such as EditViewState::getClipEditorZoomState(). A scale in it that can show
        nothing, as a damaged file may hold, is dropped. */
    ZoomViewState(te::Edit& e, ValueTree state);
    ~ZoomViewState() override;

    void addListener(Listener* l);
    void removeListener(Listener* l);

    void zoomHorizontally(double factor);
    enum class ZoomLevel
    {
        frames,
        rows,
        beats,
        bars
    };
    /** Fits one musical interval at the playhead into 16 pixels, a row into 32, in every timecode format.
        Rows use the average groove row, or a quarter beat when there is no subdivision. */
    void zoomToLevel(ZoomLevel level);
    /** Fits a user-selected range and remembers the previous view. */
    void zoomToRange(te::TimeRange range);
    bool canZoomBack() const noexcept { return !zoomHistory_.empty(); }
    /** Restores position and scale, without seeking the transport or changing edit undo. */
    void zoomBack();
    /** Zooms by a wheel delta around anchorX, or around the playhead while the view follows it. */
    void zoomAroundX(double factor, int anchorX);
    /** The same for a pinch, where scale > 1 zooms in. */
    void magnifyAroundX(float scale, int anchorX);
    /** Scrolls by pixels, positive towards later times. */
    void scrollBy(double pixels);
    /** Scrolls by a wheel or swipe, along its dominant axis, and suspends following. */
    void scrollByWheel(const MouseWheelDetails& wheel);
    /** How many pixels a view scrolls for a wheel's delta of 1: along time here, and along whatever is
        stacked in a view that scrolls its other axis by the wheel. */
    static constexpr double wheelPixels = 200.0;
    /** How many times a wheel's delta of 1 doubles what a view zooms by it, as wheelPixels is for its scroll. */
    static constexpr double wheelDoublings = 5.0;

    static constexpr auto MinTimePerPixel = te::TimeDuration::fromSeconds(1.0/200.0/32.0);  // 1/200 is min frame
    static constexpr auto MaxTimePerPixel = te::TimeDuration::fromSeconds(2.0);

    inline int getViewWidthPx() const noexcept { return viewWidthPx.load(); }
    void setViewWidthPx(int w) noexcept;

    /** Whether the view's tree holds a scale, as one that was saved with the edit does. A tree made new has
        none: the view then shows a minute, until its owner gives it a range. */
    bool hasSavedView() const;

    te::TimeDuration getViewSpan() const;
    te::TimeRange getRange() const;
    /** Sets up a view without adding to zoom history. */
    void setRange(te::TimeRange range);
    te::TimePosition getStart() const noexcept;
    void setStart(te::TimePosition start);

    float timeToX(te::TimePosition time) const;
    te::TimePosition xToTime(int x) const;

    te::TimeDuration getTimePerPixel() const;
    float durationToPixels(te::TimeDuration duration) const;

    /** Where the view stands on its other axis, in the unit of what it is the view of. The arrangement's is
        the y of its first track row in px, which nothing sets. The clip editor's is the pitch scroll of its
        notes: the key at their bottom edge (MidiPitchAxis). 0 until set. Saved with the edit as the range
        is, and no edit to undo. Setting it tells no listener: whoever scrolls draws what it set. */
    double getViewY() const;
    void setViewY(double y);
    /** Whether one was set, or saved with the edit: a view's tree made new has none. */
    bool hasViewY() const;
    /** How tall a unit of that axis is drawn, in px, before it is rounded to what can be: a key's lane in the
        clip editor. 0 until set, for the view's own default. Saved as the place on the axis is. */
    double getUnitHeight() const;
    void setUnitHeight(double height);

    /** Where the playhead is drawn and the view follows while playing: the transport position,
        minus the audio device's output latency while playing, so it matches what is heard.
        While display frames run, this is the position latched for the current frame. */
    te::TimePosition getPlayheadPosition() const;

    /** Called once per display frame (see VBlankAttachment) with its timestamp in seconds.
        While playing, latches a steady playhead for the moment the frame is seen, follows it
        and tells the listeners at once, so everything they repaint lands in this frame. */
    void advanceFrame(double timestampSec);

    /** How many display frames ahead of the vblank the playhead is drawn, for the frame to be
        on screen by then. */
    static constexpr double frameLead = 1.0;

    /** For a video rendered offline: from now on the playhead is `pos`, whatever the transport does,
        and the view follows it as it does in playback. Tells the listeners at once. */
    void showOfflineFrame(te::TimePosition pos);

    /** While playing with Follow on and not suspended, or forced, unless the user holds the view, and in
        offline frames: the view keeps the playhead in its left third, scrolling by whole pixels. */
    bool isFollowingPlayhead() const;

    /** Follow: whether playback scrolls the view. Saved with the edit; on by default. Setting it resumes. */
    bool followsPlayback() const { return followPlayback.get(); }
    void setFollowsPlayback(bool shouldFollow);
    /** Viz mode: playback scrolls the view whatever Follow says, suspended or not. Not saved. */
    void setFollowForced(bool forced) { followForced = forced; }

    /** Scrolling the view by hand during playback suspends following, with Follow still on, until playback
        starts, stops or jumps (a seek or a loop wrap), or resumeFollow(). */
    void suspendFollow();
    void resumeFollow();
    bool isFollowSuspended() const { return followPlayback.get() && followSuspended; }

    /** By page, the view stays still until the playhead passes its edge, then starts at the playhead; by
        scroll, the default, the playhead stays in its left third. An app setting; Viz mode and videos scroll. */
    bool followsByPage() const;
    void setFollowsByPage(bool byPage);

    /** Dragging the view by hand. Until endDrag(), playback does not scroll the view. */
    void beginDrag();
    /** Sideways scrolls, vertically zooms around anchorX (down zooms out); deltas are from the drag start.
        The drag locks to the axis it starts along, once it has moved dragLockDistancePx: mostly sideways
        only scrolls, mostly up or down only zooms, diagonally does both. Suspends following. */
    void dragBy(int anchorX, int deltaX, int deltaY);
    void endDrag();

    /** Turns the view by whole pages, as Follow by Page does, until it shows `pos`: for a playhead stepped past
        an edge. A time on the view's right border counts as past it, since the playhead isn't drawn there. */
    void pageToPosition(te::TimePosition pos);

    /** Whether the view, while nothing plays, goes to a playhead moved out of it, unless the user holds the
        view or drags the playhead. On by default, and not saved. Off for a second view of the edit, which
        would otherwise scroll at every seek made in the first; playback scrolls it as Follow says all the same. */
    void setJumpsToStoppedPlayhead(bool shouldJump) { jumpToStoppedPlayhead = shouldJump; }

private:
    te::Edit& edit;
    ValueTree state;
    CachedValue<te::TimePosition> viewStartTime;
    CachedValue<te::TimeDuration> viewTimePerPixel;
    CachedValue<double> viewY;
    CachedValue<double> viewUnitHeight;
    CachedValue<bool> followPlayback;
    ListenerList<Listener> listeners;

    // transient state
    std::atomic<int> viewWidthPx = 1024;  // not stored in ValueTree

    bool updateViewRange = false, updatePlayhead = false, updateFollow = false;
    bool userDraggingView = false;
    bool followForced = false, followSuspended = false;
    bool jumpToStoppedPlayhead = true;
    te::TimePosition dragStartViewStart;
    te::TimeDuration dragStartTimePerPixel;
    struct ZoomSnapshot
    {
        te::TimePosition start;
        te::TimeDuration timePerPixel;
    };
    std::vector<ZoomSnapshot> zoomHistory_;
    bool continuousZoom_ = false, dragZoomRecorded_ = false;
    bool dragScrolls_ = false, dragZooms_ = false;  // both false until the drag picks its axes
    static constexpr int dragLockDistancePx = 8;     // how far a drag goes before its direction is read
    static constexpr int dragLockRatio = 2;          // one axis 2x the other locks to it, ~27° either side
    uint32 lastZoomGestureMs_ = 0;
    static constexpr uint32 zoomGestureGapMs = 500;
    static constexpr size_t maxZoomHistory = 64;

    // Where playback last started, was moved to or looped back to, and the last transport position seen
    te::TimePosition lastJumpPosition, lastTransportPosition;

    // Display frames: the playhead latched for the current one, and when frames last ran while playing
    PlayheadClock playheadClock;
    te::TimePosition framePlayhead;
    bool framePlayheadValid = false;
    bool offlineFrames = false;  // showOfflineFrame() drives the playhead
    double lastFrameMs = -1.0e9;
    DisplayFrames displayFrames;
    static constexpr double framesStopAfterMs = 100.0;

    void valueTreePropertyChanged(ValueTree&, const Identifier& prop) override;
    // Tracktion's synchronous play/stop notifications
    void startVideo() override;
    void stopVideo() override;
    void handleAsyncUpdate() override;
    static bool isZoomProperty(const juce::Identifier& id);
    void handlePlaybackScrolling();
    /** Keeps pos in the view's left third, scrolling by whole pixels. */
    void followPlayhead(te::TimePosition pos);
    void zoomAroundXByScale(double timePerPixelScale, int anchorX);
    void applyView(te::TimePosition start, te::TimeDuration timePerPixel);
    void applyZoom(te::TimePosition start, te::TimeDuration timePerPixel, bool continuous = false);
    void rememberZoom(ZoomSnapshot snapshot);
    void zoomToTimePerPixel(te::TimeDuration timePerPixel, bool continuous = false);
    bool jumpToPosition(te::TimePosition pos);
    bool jumpToCurrentPosition();
    /** The transport position minus the output latency, held at the last jump until that is heard. */
    te::TimePosition getHeardPosition() const;
    void reportHeardPosition();
    bool areFramesRunning() const;
};


//==============================================================================
/** What the Player's Viz mode shows, and so a rendered video, and in which colours. App settings rather
    than the edit's: the Player opens every file into a fresh edit. */
struct VizOptions
{
    enum class Layout { notesAndScopes, notes, scopes };
    enum class Colours { slate, classic };
    /** A chip's A, B and C: stacked, in a column beside its notes; or side by side, in a band under them. */
    enum class Scopes { stacked, sideBySide };
    /** The notes' noise band, envelope stripes and low-envelope markers: once a frame is wide enough to
        show them, as on the timeline, or at any zoom. */
    enum class Decorations { automatic, always };

    Layout layout = Layout::notesAndScopes;
    Colours colours = Colours::slate;
    Scopes scopes = Scopes::stacked;
    Decorations decorations = Decorations::automatic;

    /** As the menus and the Render Video dialog name them, in enum order. */
    static inline const StringArray layoutNames {"Notes and Scopes", "Notes", "Scopes"};
    static inline const StringArray colourNames {"Slate", "Classic Black and White"};
    static inline const StringArray scopesNames {"Stacked", "Side by Side"};
    static inline const StringArray decorationsNames {"Auto", "Always"};

    bool showsNotes() const { return layout != Layout::scopes; }
    bool showsScopes() const { return layout != Layout::notes; }
    bool areScopesSideBySide() const { return scopes == Scopes::sideBySide; }
    /** The layout after this one, and the first after the last. */
    Layout nextLayout() const { return (Layout) (((int) layout + 1) % layoutNames.size()); }
    Scopes otherScopes() const { return areScopesSideBySide() ? Scopes::stacked : Scopes::sideBySide; }

    bool operator==(const VizOptions&) const = default;

    /** Anything missing or out of range keeps its default. */
    static VizOptions load(PropertiesFile&);
    void save(PropertiesFile&) const;
};


class EditViewState {
public:
    /** A detached view starts from copies of the edit's view settings and keeps its scrolling and widths
        to itself: the off-screen view that renders a video moves without the one on screen. */
    EditViewState(te::Edit& e, te::SelectionManager& s, bool detached = false);

    // Saved with the edit, but not undoable: these are view settings, not edits
    CachedValue<bool> preservePsgTimingOnTempoChange, snapPlayheadToGrid;
    CachedValue<int> headersWidth;  // Studio's; written only while headers are shown
    CachedValue<int> vizScopesWidth;  // written only in Viz mode
    CachedValue<int> vizScopesShare;  // in Viz mode, the percent of a row's height the scopes take under its notes
    CachedValue<int> footersWidth;  // the Player's track devices; written only outside Viz mode
    /** The clip open in Studio's clip editor. The editor shows while the id finds a clip it has an editor
        for (ClipEditor::canEdit): an invalid id, the default, is a closed editor, and so is the id of
        any other clip. The id of a deleted clip stays, for the undo, until the edit is opened again
        (forgetMissingOpenClip). */
    CachedValue<tracktion::EditItemID> clipEditorClip;
    CachedValue<int> clipEditorHeight;  // as the user wants it; a short window has room for less
    /** Where the clip editor's own time view is kept, for the ZoomViewState the editor builds on it: a
        CLIPEDITORZOOM child of this view's settings, saved with the edit and not undoable, as the
        arrangement's ZOOMVIEWSTATE is. The pitch scroll of a MIDI clip's notes is kept there too
        (ZoomViewState::getViewY). Made when first asked for, so an edit that never had a clip editor, as
        one only ever opened in the Player, has none. */
    ValueTree getClipEditorZoomState();
    static constexpr int minVizScopesWidth = 120;
    static constexpr int minVizScopesShare = 15, maxVizScopesShare = 70;
    static constexpr int minHeadersWidth = 110, maxHeadersWidth = 300;

    ValueTree state;
    ZoomViewState zoom;
    te::SelectionManager& selectionManager;
    te::Edit& edit;

    void setPreservePsgTimingOnTempoChange(bool shouldPreserve);
    bool shouldPreservePsgTimingOnTempoChange() const;
    void setSnapPlayheadToGrid(bool shouldSnap);
    bool shouldSnapPlayheadToGrid() const;

    int getTrackHeaderWidth() const;
    /** Width of the column between the track headers and the timeline where each row has its keys. 0 unless
        something stands there: the view shows notes, View > Keys is not Hidden, and a track showing its PSG
        clips as notes has one. */
    int getTrackKeysWidth() const;
    /** Where the timeline starts in the view, after the track headers and the keys: x = 0 of the ruler, the
        playhead, the clips and everything else placed in time. */
    int getTimelineLeft() const { return getTrackHeaderWidth() + getTrackKeysWidth(); }
    /** Width of the track devices at the right of each track row, or in Viz mode of the scopes;
        0 when footers are hidden. */
    int getTrackFooterWidth() const {
        if (! showFooters || areVizScopesUnderNotes())
            return 0;
        return vizMode ? jmax(minVizScopesWidth, vizScopesWidth.get()) : jmax(footerWidth, footersWidth.get());
    }

    static constexpr int footerWidth = 264;  // the narrowest: an AY chip and a level meter, 8 apart and from each side
    /** The keys column's width: a piano key long enough for a note's name right of the black keys. */
    static constexpr int pianoKeysWidth = 40;

    /** For an edit opened from a file: clears clipEditorClip when its id finds no clip. That clip was
        deleted before the save and no undo brings it back, while the engine gives the ids after the last
        one in the file to what is made next: a new clip with the id would open by itself. */
    static void forgetMissingOpenClip(te::Edit&);

    /** The parameter Studio's clip editor shows of a PSG clip, the row chosen in its list. Not saved: the
        choice lasts while the edit is open, with the editor open or closed. */
    PsgParamType clipEditorPsgParameter {PsgParamType::NoiseIsOnA};
    /** Whether the clip editor is to show all of its open clip, once: ClipEditor::openFitted() asks, and the
        view's owner fits the editor at its next update and clears this. Not saved. */
    bool clipEditorFitRequested = false;
    /** The velocity of a note added in Studio's clip editor: NoteEdits::defaultVelocity until another is set,
        which the editor's velocity lane does with the velocity of a bar that is dragged and let go.
        Not saved: it lasts while the edit is open, with the editor open or closed. */
    int clipEditorNewNoteVelocity = NoteEdits::defaultVelocity;

    bool showHeaders = true;  // per app, not saved: the Player hides them
    bool showFooters = false;  // per app, not saved: the Player shows them
    bool showClipHeaders = true;  // per app, not saved: the Player draws warnings and the legend over the notes
    bool vizMode = false;  // the Player's Viz mode, not saved: notes and each chip's scopes, no ruler or controls
    VizOptions vizOptions;  // what Viz mode shows
    /** How many times thicker than on screen the lines are: the grid, lanes, keys, playhead, scope traces and
        rules. 1, or more in a video's frames, which are mostly watched scaled down (see VideoRenderJob). */
    float lineScale = 1.0f;
    /** A hairline's width in whole pixels, so it stays sharp: lineScale rounded, at least 1. */
    int getLineWidth() const { return jmax(1, roundToInt(lineScale)); }
    bool transparentClips = false;
    bool disableClipSelection = false;

    /** The Player's view: no headers or clip headers, and at the right of each track its devices, or
        in Viz mode its chip's scopes unless the Viz options leave them out. Components read these as
        they are built. */
    void showAsPlayer(bool viz, VizOptions options);
    /** False only in Viz mode showing the scopes alone. */
    bool showsNotes() const { return ! vizMode || vizOptions.showsNotes(); }
    /** Viz mode with notes and scopes side by side: the scopes in a band under each row's notes. */
    bool areVizScopesUnderNotes() const {
        return vizMode && vizOptions.layout == VizOptions::Layout::notesAndScopes && vizOptions.areScopesSideBySide();
    }
    /** The scopes' height under a row's notes that `rowHeight` tall, as the share dragged sets it. */
    int getVizScopesHeight(int rowHeight) const {
        return rowHeight * jlimit(minVizScopesShare, maxVizScopesShare, vizScopesShare.get()) / 100;
    }
    /** Viz mode in Classic colours: black, with white scopes. */
    bool isVizClassic() const { return vizMode && vizOptions.colours == VizOptions::Colours::classic; }
    /** Viz mode drawing the notes' decorations at any zoom. */
    bool areVizDecorationsAlways() const {
        return vizMode && vizOptions.decorations == VizOptions::Decorations::always;
    }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EditViewState)
};


//==============================================================================
/**
 * Wrapper for storing the view state of a single track,
 * similar to EditViewState, but tied to a specific track's ValueTree.
 */
class TrackViewState : private ValueTree::Listener {
public:
    /**
        @param trackState  ValueTree with type TRACK, inside which VIEWSTATE is created or extracted
        */
    explicit TrackViewState(ValueTree trackState);
    ~TrackViewState() override;

    int getHeight() const noexcept;
    void setTrackHeight(int h);

    /** What the track's PSG clips show: their notes on the row's pitch axis, or the chip's registers. One
        view for the row, as one piano keyboard stands beside it. On the track's VIEWSTATE as IDs::paintMode,
        notes when absent; saved with the edit, not undoable. */
    enum class PsgView { notes, registers };
    static PsgView getPsgView(const ValueTree& trackState);
    static void setPsgView(ValueTree trackState, PsgView view);

    class Listener {
        public: virtual ~Listener() = default;
        virtual void trackViewStateChanged() = 0;
    };

    void addListener(Listener* l);
    void removeListener(Listener* l);

    ComponentBoundsConstrainer& getConstrainer();

private:
    ValueTree state;
    CachedValue<int> height;
    ComponentBoundsConstrainer constrainer;
    ListenerList<Listener> listeners;

    static ValueTree ensure(ValueTree trackState);

    void valueTreePropertyChanged(ValueTree& v, const Identifier& id) override;
};

//==============================================================================
/** What notes views draw behind the notes of PSG clips (View > Note Lanes): a row for each lane, dark for a
    black key or for a pitch out of the clip's key, the key's root lighter either way; a line between every two
    lanes alone; or nothing. An app setting rather than an edit property: the Player opens every file into a
    fresh edit, where an edit property would reset. The settings file broadcasts a change. */
enum class NoteLanes
{
    piano,
    scale,
    grid,
    hidden
};

NoteLanes getNoteLanes(tracktion::Engine&);
void setNoteLanes(tracktion::Engine&, NoteLanes);
/** The note lanes `view` draws: as chosen, but in Viz mode Grid Only for Piano Pattern and Scale, whose
    dark rows barely show on Viz's lanes while the root's row stands out. */
NoteLanes getNoteLanes(const EditViewState& view);

/** What the column beside the track rows shows of a row's notes (View > Keys): a piano keyboard, a block
    for each lane as at the edge of a piano roll, or nothing. An app setting, like getNoteLanes(), and
    apart from it: the keys stand beside the notes with the lanes shown or hidden. */
enum class NoteKeys
{
    piano,
    blocks,
    hidden
};

NoteKeys getNoteKeys(tracktion::Engine&);
void setNoteKeys(tracktion::Engine&, NoteKeys);

/** The width of the keys, piano keys and blocks alike: 0 when they are hidden. */
int getNoteKeysWidth(tracktion::Engine&);

}  // namespace MoTool
