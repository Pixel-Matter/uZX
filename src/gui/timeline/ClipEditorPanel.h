#pragma once

#include <JuceHeader.h>

#include "InstrumentsPanel.h"
#include "KeyScrollBar.h"
#include "NoteEditorComponent.h"
#include "PlayheadComponent.h"
#include "PsgParamEditorComponent.h"
#include "Ruler.h"
#include "TimeScrollBar.h"
#include "TimelineGrid.h"
#include "VelocityLaneComponent.h"
#include "../common/LookAndFeel.h"
#include "../devices/DevicePanelItem.h"
#include "../../controllers/EditState.h"

namespace MoTool {

//==============================================================================
/** Studio's clip editor, between the tracks and Track Devices: a header with a close button and the open
    clip's name, and under it the content for the clip's type: a PSG clip's parameter curves
    (PsgParamEditorWrapper), or a MIDI clip's notes (NoteEditorComponent) with their velocities under them
    (VelocityLaneComponent), and beside them the keys' scroll bar (KeyScrollBar) and the project's instruments
    (InstrumentsPanel). See docs/design/midi-editor.md.

    It is a time view of its own over the edit, with a zoom saved apart from the arrangement's
    (EditViewState::getClipEditorZoomState), a grid, a ruler, a scroll bar and a frame clock. The playhead is the
    edit's one, and Follow is the arrangement's setting, copied. The playhead's line leaves every press in the
    note editor and the velocity lane to them.

    Its owner builds it while a clip is open (EditViewState::clipEditorClip) and tells it which: a clip is
    opened by ClipEditor::open, not here. The close button only clears that id: the owner hears of it and
    takes the panel away. */
class ClipEditorPanel : public Component,
                        private ZoomViewState::Listener  // of the arrangement's zoom, for Follow
{
public:
    explicit ClipEditorPanel(EditViewState&);
    ~ClipEditorPanel() override;

    /** Shows `clip`, one that ClipEditor::canEdit(). Set it again after an undo brings a deleted clip back: the clip is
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

    /** The notes' editor, for the Edit menu's commands: nullptr while the open clip is no MIDI clip. */
    NoteEditorComponent* getNoteEditor() const { return noteEditor.get(); }

    void paint(Graphics& g) override;
    void resized() override;
    /** Wheel and pinch over the time axis, wherever the content leaves them to the panel, act as on the
        ruler above: they scroll and zoom the editor's view. */
    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override;
    void mouseMagnify(const MouseEvent& e, float scale) override;
    /** The keys that the note editor leaves, which has the keyboard focus in the panel: they are the velocity
        lane's first, which has none and takes Esc while a button is down on it. */
    bool keyPressed(const KeyPress& key) override;

    static constexpr int headerHeight = Controls::height;
    /** What a fitted clip leaves free at each side of the view, in pixels: its neighbours show there. */
    static constexpr int fitMargin = 16;
    /** What a MIDI clip's notes keep, at the least, over the lane under them: six keys. Where the lane would
        leave them less, it is not shown. */
    static constexpr int minNotesHeight = 6 * MidiPitchAxis::defaultKeyHeight;
    /** What the notes keep of the time axis beside the instruments: where they would leave less, they are not shown. */
    static constexpr int minNotesWidth = 2 * InstrumentsPanel::width;

private:
    void viewRangeChanged() override {}  // the arrangement's range is nothing to the editor
    void followChanged() override;

    /** Makes the editor's zoom follow playback, or not, as the arrangement's is set to. */
    void copyFollow();
    void applyPendingFit();
    /** The panel's rows, from the top, each as wide as the panel but for the columns at its right: the one place
        that says how its room is shared. */
    struct Rows
    {
        Rectangle<int> header;     // the close button and the clip's name over the left column, then the ruler
        Rectangle<int> content;    // what the open clip's type shows
        Rectangle<int> lane;       // under a MIDI clip's notes, their velocities; empty when there is none
        Rectangle<int> scrollBar;  // the time scroll bar, right of the left column
        Rectangle<int> keyScrollBar;  // at the right of a MIDI clip's notes; the time axis ends where it starts
        Rectangle<int> instruments;  // at the right of them all, beside a MIDI clip's notes; empty when there are none
    };
    Rows getRows() const;
    Rectangle<int> getTimeAxisArea(Rectangle<int> row) const { return row.withTrimmedLeft(leftColumnWidth); }
    /** Makes the content for the type of `clip` the one shown, and gives it the clip. */
    void showContentFor(tracktion::Clip& clip);
    /** Puts a content made just now in its place, under the playhead's line. */
    void addContent(Component& content);
    /** The content shown, or nullptr before a clip is set. */
    Component* getContent() const;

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
    TimeScrollBar timeScrollBar {editViewState.edit, ruler};
    // The content: one of the two, for the open clip's type
    std::unique_ptr<PsgParamEditorWrapper> psgParameters;
    // The instruments beside the note editor, and the lane under it: there while the editor is, and declared before it, as the editor
    // tells of its notes for the lane until it goes
    std::unique_ptr<InstrumentsPanel> instruments;
    std::unique_ptr<VelocityLaneComponent> velocityLane;
    std::unique_ptr<NoteEditorComponent> noteEditor;
    std::unique_ptr<KeyScrollBar> keyScrollBar;  // the note editor's, there while it is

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
