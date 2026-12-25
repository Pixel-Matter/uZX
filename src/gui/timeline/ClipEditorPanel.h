#pragma once

#include <JuceHeader.h>

#include "PlayheadComponent.h"
#include "PsgParamEditorComponent.h"
#include "Ruler.h"
#include "TimeScrollBar.h"
#include "TimelineGrid.h"
#include "../common/LookAndFeel.h"
#include "../devices/DevicePanelItem.h"
#include "../../controllers/EditState.h"

namespace MoTool {

//==============================================================================
/** Marks the extent of every clip of `track` on the time axis of `zoom`, which starts at the left edge of
    `area`: a band and its two edges in the clip's colour, lit for `openClip` and dim for the others. A clip
    that `isDrawn` says the caller draws nothing in is named in its band.

    The clip editor's contents draw this under what they show of the track, so a clip they cannot show is
    still there, at its time. */
void paintTrackClipFrames(Graphics& g, Rectangle<int> area, const ZoomViewState& zoom,
                          const tracktion::ClipTrack& track, const tracktion::Clip* openClip,
                          const std::function<bool(const tracktion::Clip&)>& isDrawn);

//==============================================================================
/** Studio's clip editor, between the tracks and Track Devices: a header with a close button and the open
    clip's name, and under it the editor for the clip's type, a PSG clip's parameter curves. The editor shows
    the open clip's whole track: every clip at its time in the project (paintTrackClipFrames).

    It is a time view of its own over the edit. Its zoom is saved with the edit, apart from the arrangement's
    (EditViewState::getClipEditorZoomState), and stands under a grid, a ruler right of the clip's name, the
    playhead's line, a time scroll bar below the content and the frame clock that moves them in playback.
    Scrolling or zooming either view leaves the other alone. The playhead is the edit's one: this ruler seeks
    it and this line scrubs it, as the arrangement's do. Follow is the arrangement's setting, copied; a view
    scrolled by hand in playback is held alone, and the editor follows again when the arrangement is let go.
    All of it comes and goes with the panel: with no clip open the edit has one zoom, one grid and one frame
    clock.

    Its owner builds it while a clip is open (EditViewState::clipEditorClip) and tells it which. The close
    button only clears that id: the owner hears of it and takes the panel away. */
class ClipEditorPanel : public Component,
                        private ZoomViewState::Listener  // of the arrangement's zoom, for Follow
{
public:
    explicit ClipEditorPanel(EditViewState&);
    ~ClipEditorPanel() override;

    /** Whether the panel has an editor for the clip. A clip it can't edit is not opened. */
    static bool canEdit(const tracktion::Clip&);
    /** Whether a click or a double-click with these buttons opens the clip it is on: the left one, unless it
        is the menu's click, which is the right button and, on a Mac, the left one with Ctrl. */
    static bool opensClip(const ModifierKeys& mods);
    /** Makes `clip` the view's open clip, if the panel canEdit() it, and selects it, as a click on its header
        does, so Track Devices show its track. The one place that opens a clip: the view's owner hears of the
        id and builds the panel. False, and nothing changes, for a clip that can't be edited. */
    static bool open(EditViewState& view, tracktion::Clip& clip);

    /** Shows `clip`, one that canEdit(). Set it again after an undo brings a deleted clip back: the clip is
        another object then. The view stays where it is. */
    void setClip(tracktion::Clip& clip);

    /** Scrolls and zooms the editor's view to the clip it shows: its whole length across the width, less
        fitMargin at each side. Now, or as soon as the panel has a clip and a width. A panel whose edit has
        no view saved for it starts with this. */
    void fitClip();

    /** The width of the column left of the editor's time axis. The owner gives the timeline's left edge
        (EditViewState::getTimelineLeft), so the two axes start at the same x. 0 until set. */
    void setLeftColumnWidth(int width);

    /** The editor's own time axis, to read: where its ruler, grid, playhead and scroll bar place time. */
    const ZoomViewState& getZoom() const noexcept { return zoom; }

    void paint(Graphics& g) override;
    void resized() override;
    /** Wheel and pinch over the time axis, wherever the content leaves them to the panel, act as on the
        ruler above: they scroll and zoom the editor's view. */
    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override;
    void mouseMagnify(const MouseEvent& e, float scale) override;

    static constexpr int headerHeight = Controls::height;
    /** What a fitted clip leaves free at each side of the view, in pixels: its neighbours show there. */
    static constexpr int fitMargin = 16;

private:
    void viewRangeChanged() override {}  // the arrangement's range is nothing to the editor
    void followChanged() override;

    /** Makes the editor's zoom follow playback, or not, as the arrangement's is set to. */
    void copyFollow();
    void applyPendingFit();
    Rectangle<int> getTimeAxisArea(Rectangle<int> row) const { return row.withTrimmedLeft(leftColumnWidth); }

    EditViewState& editViewState;
    ZoomViewState zoom;  // the editor's own time axis
    TimelineGrid grid {editViewState, zoom};

    BackgroundlessIconButton closeButton {"Close Clip Editor", Icons::close()};
    tracktion::SafeSelectable<tracktion::Clip> openClip;
    String clipName;
    int leftColumnWidth = 0;
    bool fitPending = false;
    bool arrangementHeld = false;  // the arrangement was scrolled by hand in playback, and does not follow

    RulerComponent ruler {editViewState.edit, editViewState, grid};
    PlayheadComponent playhead {editViewState.edit, editViewState, grid};
    TimeScrollBar timeScrollBar {editViewState.edit, zoom, ruler};
    PsgParamEditorWrapper psgParameters {editViewState, grid};

    // The display's frame clock for this view: in playback its playhead and its scrolling move once per frame
    VBlankAttachment frameClock {this, [this](double timestampSec) { zoom.advanceFrame(timestampSec); }};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ClipEditorPanel)
};

//==============================================================================
/** The strip between the tracks and the clip editor: drag it to give the editor more or less of the height
    above Track Devices. The owner of the three zones lays it on the editor's top edge.

    A drag writes EditViewState::clipEditorHeight, cut to what the owner's height has room for
    (computeEditStack); the owner hears the change and lays out again. */
class ClipEditorDivider : public Component
{
public:
    explicit ClipEditorDivider(EditViewState&);

    void paint(Graphics& g) override;
    void mouseDown(const MouseEvent& e) override;
    void mouseDrag(const MouseEvent& e) override;

private:
    EditViewState& editViewState;
    /** Where in the strip the press was. A drag's events can't say: the strip moves under them, and each
        gives the press from where the strip is by then. */
    int grabbedY = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ClipEditorDivider)
};

}  // namespace MoTool
