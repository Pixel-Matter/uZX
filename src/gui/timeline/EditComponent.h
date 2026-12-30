#pragma once

#include <JuceHeader.h>

#include "TrackComponents.h"
#include "Ruler.h"
#include "PlayheadComponent.h"
#include "LoopLinesComponent.h"
#include "TimelineGrid.h"
#include "TimeScrollBar.h"

namespace MoTool {

class ClipEditorDivider;
class ClipEditorPanel;
class NoteEditorComponent;
class PsgLegendComponent;
class PsgSetInfoComponent;
class TrackDevicesPanel;

struct EditComponentOptions {
    /** Studio's panels under the tracks: Track Devices, and the clip editor while a clip is open. */
    bool showEditingPanels = true;
    bool autoFitTrackHeights = false;
    bool transparentClips = false;
    bool disableClipSelection = false;
};

//==============================================================================
/**
 * Main component for the timeline edit view, containing tracks, ruler, and playhead
 */
class EditComponent final : public Component,
                      private FlaggedAsyncUpdater,  // for marking and updating asynchronously
                      private ValueTree::Listener,
                      private ChangeListener
                    {
public:
    EditComponent(te::Edit&, EditViewState&, EditComponentOptions opts = {});
    ~EditComponent() override;

    /** The open MIDI clip's note editor (ClipEditorPanel::getNoteEditor); nullptr while there is none. */
    NoteEditorComponent* getNoteEditor() const;

private:
    void valueTreePropertyChanged(ValueTree&, const Identifier&) override;
    void valueTreeChildAdded(ValueTree&, ValueTree&) override;
    void valueTreeChildRemoved(ValueTree&, ValueTree&, int) override;
    void changeListenerCallback(ChangeBroadcaster*) override;

    void handleAsyncUpdate() override;
    void resized() override;
    // middle-button view navigation anywhere in the tracks, which the clips and track bodies leave alone
    void mouseDown(const MouseEvent&) override;
    void mouseDrag(const MouseEvent&) override;
    void mouseUp(const MouseEvent&) override;
    /** A double-click anywhere in the tracks: on a clip's body or header, it opens the clip in the clip editor. */
    void mouseDoubleClick(const MouseEvent&) override;
    void paint(Graphics& g) override;

    /** Opens the clip whose body or header `c` is, or is part of, with all of it in the editor's view
        (ClipEditor::openFitted). */
    void openClipOf(Component* c);
    /** Builds the clip editor and its divider for the open clip, or removes them when none is open. True if
        they came or went. Fits the editor's view to the clip where that was asked for
        (EditViewState::clipEditorFitRequested). */
    bool updateClipEditor();
    /** Track Devices follow the selection: the selected track, else the selected clip's, which an opened
        clip is. With neither they keep the track they showed last. */
    void showDevicesOfSelection();

    EditComponentOptions options;
    te::Edit& edit;
    EditViewState& editViewState;
    TimelineGrid grid {editViewState};

    class ZoomableViewport : public Viewport {
    public:
        ZoomableViewport(EditViewState& evs) : editViewState(evs) {
            setWantsKeyboardFocus(false);  // the arrows step the playhead, not scroll
        }
        void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override;
        void mouseMagnify(const MouseEvent& e, float scale) override;
        bool fittedTracks = false;  // the tracks fit the height, and scroll only when they can't
    private:
        EditViewState& editViewState;
    };

    PlayheadComponent playhead {edit, editViewState, grid};
    LoopLinesComponent loopLines {edit, editViewState};
    RulerComponent ruler {edit, editViewState, grid};
    TracksContainerComponent tracksContainer {edit, editViewState, grid};
    ZoomableViewport trackViewport {editViewState};
    // Only with options.showEditingPanels; the clip editor and the divider above it only while a clip is open
    std::unique_ptr<TrackDevicesPanel> devicesPanel;
    std::unique_ptr<ClipEditorPanel> clipEditor;
    std::unique_ptr<ClipEditorDivider> clipEditorDivider;

    TimeScrollBar timeScrollBar {edit, ruler};

    // Without clip headers (the Player): the legend once over the tracks
    std::unique_ptr<PsgLegendComponent> legend;
    /** The Player with nothing to play: how to open a tune, in place of the legend. */
    std::unique_ptr<Label> emptyHint;
    void updateEmptyHint();

    bool updateSizes = false, updateEmpty = false, updateOpenClip = false;
    bool middleDragging = false;

    // The display's frame clock: the playhead, the view and everything drawn from them move once per frame
    VBlankAttachment frameClock {this, [this](double timestampSec) { editViewState.zoom.advanceFrame(timestampSec); }};
};

}
