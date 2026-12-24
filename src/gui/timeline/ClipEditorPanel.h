#pragma once

#include <JuceHeader.h>

#include "PsgParamEditorComponent.h"
#include "TimelineGrid.h"
#include "../common/LookAndFeel.h"
#include "../devices/DevicePanelItem.h"
#include "../../controllers/EditState.h"

namespace MoTool {

//==============================================================================
/** Studio's clip editor, between the tracks and Track Devices: a header with a close button and the open
    clip's name, and under it the editor for the clip's type, a PSG clip's parameter curves.

    Its owner builds it while a clip is open (EditViewState::clipEditorClip) and tells it which. The close
    button only clears that id: the owner hears of it and takes the panel away. */
class ClipEditorPanel : public Component
{
public:
    ClipEditorPanel(EditViewState&, TimelineGrid&);

    /** Whether the panel has an editor for the clip. A clip it can't edit is not opened. */
    static bool canEdit(const tracktion::Clip&);

    /** Shows `clip`, one that canEdit(). Set it again after an undo brings a deleted clip back: the clip is
        another object then. */
    void setClip(tracktion::Clip& clip);

    /** The width of the column left of the editor's time axis. The owner gives the timeline's left edge
        (EditViewState::getTimelineLeft), so the two axes start at the same x. 0 until set. */
    void setLeftColumnWidth(int width);

    void paint(Graphics& g) override;
    void resized() override;

    static constexpr int headerHeight = Controls::height;

private:
    EditViewState& editViewState;
    BackgroundlessIconButton closeButton {"Close Clip Editor", Icons::close()};
    String clipName;
    PsgParamEditorWrapper psgParameters;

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
