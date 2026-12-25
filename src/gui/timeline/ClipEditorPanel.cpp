#include "ClipEditorPanel.h"

#include "ClipEditorContent.h"
#include "EditStackLayout.h"
#include "../../models/PsgClip.h"

namespace MoTool {

ClipEditorPanel::ClipEditorPanel(EditViewState& evs)
    : editViewState(evs)
    , zoom(evs.edit, evs.getClipEditorZoomState())
{
    // A seek made in the arrangement while nothing plays leaves this view where it is
    zoom.setJumpsToStoppedPlayhead(false);
    // An edit that never had a clip editor has no view saved for it: the first clip it shows is fitted
    fitPending = ! zoom.hasSavedView();
    copyFollow();
    arrangementHeld = editViewState.zoom.isFollowSuspended();
    editViewState.zoom.addListener(this);

    closeButton.setTooltip("Close the clip editor");
    closeButton.setColour(TextButton::textColourOffId, Colors::Theme::textSecondary);
    // Its owner hears the change and takes the panel away, after this click has returned
    closeButton.onClick = [this] { editViewState.clipEditorClip = tracktion::EditItemID(); };
    ruler.setMenuEnabled(false);  // its commands act on the arrangement
    playhead.setAlwaysOnTop(true);
    // A note under the playhead's line is pressed as any other note: the line is grabbed beside the notes,
    // on an empty lane and in the ruler
    playhead.givesWayAt = [this](Point<int> position) {
        return noteEditor != nullptr
               && noteEditor->hasNoteAt(noteEditor->getLocalPoint(&playhead, position).toFloat());
    };

    addAndMakeVisible(closeButton);
    addAndMakeVisible(ruler);
    addAndMakeVisible(timeScrollBar);
    addAndMakeVisible(playhead);
}

ClipEditorPanel::~ClipEditorPanel() {
    editViewState.zoom.removeListener(this);
}

void ClipEditorPanel::setClip(tracktion::Clip& clip) {
    jassert(ClipEditor::canEdit(clip));
    openClip = &clip;
    clipName = clip.getName();
    showContentFor(clip);
    applyPendingFit();
    repaint();
}

void ClipEditorPanel::showContentFor(tracktion::Clip& clip) {
    // A PSG clip is a tracktion::MidiClip too: it is asked for first
    auto* psg = dynamic_cast<PsgClip*>(&clip);
    auto* midi = psg == nullptr ? dynamic_cast<tracktion::MidiClip*>(&clip) : nullptr;
    if (psg == nullptr)
        psgParameters.reset();
    if (midi == nullptr) {
        noteEditor.reset();
        playhead.onDoubleClick = nullptr;  // every press on the line scrubs again
    }

    if (psg != nullptr) {
        if (psgParameters == nullptr) {
            psgParameters = std::make_unique<PsgParamEditorWrapper>(editViewState, grid);
            psgParameters->setListWidth(leftColumnWidth);
            addContent(*psgParameters);
        }
        psgParameters->setClip(psg);
    } else if (midi != nullptr) {
        if (noteEditor == nullptr) {
            noteEditor = std::make_unique<NoteEditorComponent>(editViewState, grid);
            noteEditor->setKeysWidth(leftColumnWidth);
            addContent(*noteEditor);
            // The first click of a double-click on an empty lane moves the playhead there, and its line
            // takes the second: the lane is what is under the line
            playhead.onDoubleClick = [this](const MouseEvent& e) {
                noteEditor->mouseDoubleClick(e.getEventRelativeTo(noteEditor.get()));
            };
        }
        noteEditor->setClip(midi);
    }
}

void ClipEditorPanel::addContent(Component& content) {
    addAndMakeVisible(content);  // under the playhead's line, which stays on top
    resized();
}

Component* ClipEditorPanel::getContent() const {
    if (psgParameters != nullptr)
        return psgParameters.get();
    return noteEditor.get();
}

void ClipEditorPanel::fitClip() {
    fitPending = true;
    applyPendingFit();
}

void ClipEditorPanel::applyPendingFit() {
    const auto* clip = openClip.get();
    const int width = ruler.getWidth();
    if (! fitPending || clip == nullptr || width <= 2 * fitMargin)
        return;
    fitPending = false;
    const auto extent = clip->getEditTimeRange();
    const auto timePerPixel = jlimit(ZoomViewState::MinTimePerPixel, ZoomViewState::MaxTimePerPixel,
                                     extent.getLength() / (double) (width - 2 * fitMargin));
    zoom.setRange({jmax(tracktion::TimePosition(), extent.getStart() - timePerPixel * (double) fitMargin),
                   timePerPixel * (double) zoom.getViewWidthPx()});
}

void ClipEditorPanel::followChanged() {
    copyFollow();
    // The Follow command lets an arrangement scrolled by hand follow again: this view with it
    const bool held = editViewState.zoom.isFollowSuspended();
    if (arrangementHeld && ! held)
        zoom.resumeFollow();
    arrangementHeld = held;
}

void ClipEditorPanel::copyFollow() {
    // Only when it differs: setting Follow also lets a view scrolled by hand follow again, and the
    // arrangement tells of its own holds here too
    if (const bool follows = editViewState.zoom.followsPlayback(); zoom.followsPlayback() != follows)
        zoom.setFollowsPlayback(follows);
}

void ClipEditorPanel::setLeftColumnWidth(int width) {
    if (leftColumnWidth == width)
        return;
    leftColumnWidth = width;
    if (psgParameters != nullptr)
        psgParameters->setListWidth(width);
    if (noteEditor != nullptr)
        noteEditor->setKeysWidth(width);
    resized();
    repaint();
}

void ClipEditorPanel::paint(Graphics& g) {
    g.fillAll(Colors::Theme::background);

    // The header's left part, over the left column: the ruler has the rest
    const auto header = getLocalBounds().removeFromTop(headerHeight).withWidth(leftColumnWidth);
    g.setColour(Colors::Theme::backgroundAlt);
    g.fillRect(header);
    g.setColour(Colors::Theme::textPrimary);
    g.setFont(Fonts::ui(Fonts::body));
    g.drawText(clipName, header.withLeft(closeButton.getRight() + Space::tight).withTrimmedRight(Space::margin),
               Justification::centredLeft, true);
}

void ClipEditorPanel::resized() {
    auto r = getLocalBounds();
    const auto header = r.removeFromTop(headerHeight);
    const auto scrollBarRow = r.removeFromBottom(getLookAndFeel().getDefaultScrollbarWidth());

    closeButton.setBounds(header.withWidth(headerHeight).reduced(Space::inset));
    ruler.setBounds(getTimeAxisArea(header));
    if (auto* content = getContent())
        content->setBounds(r);
    timeScrollBar.setBounds(getTimeAxisArea(scrollBarRow));
    // The line runs down the ruler and the content, and is grabbed anywhere but on the loop strip
    playhead.setBounds(getTimeAxisArea(header.getUnion(r)));
    playhead.noGrabArea = playhead.getLocalArea(&ruler, ruler.getLoopStripBounds());

    zoom.setViewWidthPx(ruler.getWidth());
    applyPendingFit();
}

void ClipEditorPanel::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) {
    if (e.x >= leftColumnWidth)  // the left column's list or keys scroll by themselves, and nothing else
        ruler.mouseWheelMove(e.getEventRelativeTo(&ruler), wheel);
}

void ClipEditorPanel::mouseMagnify(const MouseEvent& e, float scale) {
    if (e.x >= leftColumnWidth)
        ruler.mouseMagnify(e.getEventRelativeTo(&ruler), scale);
}

//==============================================================================
ClipEditorDivider::ClipEditorDivider(EditViewState& evs) : editViewState(evs) {
    setMouseCursor(MouseCursor::UpDownResizeCursor);
    setRepaintsOnMouseActivity(true);
}

void ClipEditorDivider::paint(Graphics& g) {
    // A grip in the middle of the strip, lighter under the pointer
    constexpr float gripWidth = 32.0f, gripHeight = 2.0f;
    g.setColour(isMouseOverOrDragging() ? Colors::Theme::borderLight : Colors::Theme::border);
    g.fillRoundedRectangle(getLocalBounds().toFloat().withSizeKeepingCentre(gripWidth, gripHeight), gripHeight / 2.0f);
}

void ClipEditorDivider::mouseDown(const MouseEvent& e) {
    grabbedY = e.y;
}

void ClipEditorDivider::mouseDrag(const MouseEvent& e) {
    // The editor takes what is between the strip and Track Devices; the owner lays the zones out again
    if (auto* owner = getParentComponent()) {
        const int total = owner->getHeight();
        // The strip stays under the pointer where it was grabbed; its bottom edge is the editor's top
        const int editorTop = e.getEventRelativeTo(owner).y - grabbedY + getHeight();
        const int devices = computeEditStack(total, true, false, 0).devices;
        const int height = computeEditStack(total, true, true, total - devices - editorTop).editor;
        if (height > 0)  // 0: the owner has no room for an editor, and shows none
            editViewState.clipEditorHeight = height;
    }
}

}  // namespace MoTool
