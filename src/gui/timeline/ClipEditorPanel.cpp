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
    // Every press in the note editor is the editor's, also under the playhead's line: a click on a lane puts
    // the line under the pointer, where the next press is a note's, a rectangle's or a double-click's. Over
    // the notes the line is grabbed in the ruler. The velocity lane under the notes has its presses likewise
    playhead.givesWayAt = [this](Point<int> position) {
        const auto inPanel = getLocalPoint(&playhead, position);
        return (noteEditor != nullptr && noteEditor->getBounds().contains(inPanel))
            || (velocityLane != nullptr && velocityLane->getBounds().contains(inPanel));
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
        keyScrollBar.reset();  // it scrolls the editor
        noteEditor.reset();
        velocityLane.reset();  // it draws the editor's notes
        instruments.reset();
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
            noteEditor->setLeftColumnWidth(leftColumnWidth);
            velocityLane = std::make_unique<VelocityLaneComponent>(editViewState, grid);
            velocityLane->setLabelWidth(leftColumnWidth);
            // The lane draws the editor's notes: it is drawn again when the editor is for a change in them
            instruments = std::make_unique<InstrumentsPanel>(editViewState.edit);
            noteEditor->onNotesChange = [this] {
                velocityLane->repaint();
                instruments->selectionChanged();
            };
            // A button down on a bar has the selected notes, as one down on a note: the arrow keys wait
            noteEditor->isPressedBeside = [this] { return velocityLane != nullptr && velocityLane->isPressed(); };
            // A press on the lane is no click of a double-click in the editor, however soon the two follow
            velocityLane->onPress = [this] {
                if (noteEditor != nullptr)
                    noteEditor->endClickPair();
            };
            // And lets a note be heard as the editor does: one note at a time for the two
            velocityLane->soundNote = [this](const TrackNotes::Note& note) {
                if (noteEditor != nullptr)
                    noteEditor->soundForAMoment(note);
            };
            addAndMakeVisible(*velocityLane);
            keyScrollBar = std::make_unique<KeyScrollBar>(*noteEditor);
            addAndMakeVisible(*instruments);
            addAndMakeVisible(*keyScrollBar);
            addContent(*noteEditor);
        }
        noteEditor->setClip(midi);
        // The editor's notes are those of the clip's track, made anew for a clip of another track
        velocityLane->setNotes(noteEditor->getTrackNotes(), midi);
        instruments->setClip(midi, noteEditor->getTrackNotes());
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
        noteEditor->setLeftColumnWidth(width);
    if (velocityLane != nullptr)
        velocityLane->setLabelWidth(width);
    resized();
    repaint();
}

void ClipEditorPanel::paint(Graphics& g) {
    g.fillAll(Colors::Theme::background);

    // The header's left part, over the left column: the ruler has the rest
    const auto header = getRows().header.withWidth(leftColumnWidth);
    g.setColour(Colors::Theme::backgroundAlt);
    g.fillRect(header);
    g.setColour(Colors::Theme::textPrimary);
    g.setFont(Fonts::ui(Fonts::body));
    g.drawText(clipName, header.withLeft(closeButton.getRight() + Space::tight).withTrimmedRight(Space::margin),
               Justification::centredLeft, true);
}

ClipEditorPanel::Rows ClipEditorPanel::getRows() const {
    Rows rows;
    auto r = getLocalBounds();
    const int barWidth = getLookAndFeel().getDefaultScrollbarWidth();
    if (instruments != nullptr && r.getWidth() >= leftColumnWidth + minNotesWidth + barWidth + InstrumentsPanel::width)
        rows.instruments = r.removeFromRight(InstrumentsPanel::width);
    if (keyScrollBar != nullptr)
        rows.keyScrollBar = r.removeFromRight(barWidth);
    rows.header = r.removeFromTop(headerHeight);
    rows.scrollBar = r.removeFromBottom(barWidth);
    // The lane under the notes, where it leaves them enough of the room between the two
    if (velocityLane != nullptr && r.getHeight() >= minNotesHeight + VelocityLaneComponent::height)
        rows.lane = r.removeFromBottom(VelocityLaneComponent::height);
    rows.content = r;  // what is left between them
    rows.keyScrollBar = rows.keyScrollBar.withY(r.getY()).withHeight(r.getHeight());
    return rows;
}

void ClipEditorPanel::resized() {
    const auto rows = getRows();
    closeButton.setBounds(rows.header.withWidth(headerHeight).reduced(Space::inset));
    ruler.setBounds(getTimeAxisArea(rows.header));
    if (auto* content = getContent())
        content->setBounds(rows.content);
    if (velocityLane != nullptr)
        velocityLane->setBounds(rows.lane);
    if (instruments != nullptr)
        instruments->setBounds(rows.instruments);
    if (keyScrollBar != nullptr)
        keyScrollBar->setBounds(rows.keyScrollBar);
    timeScrollBar.setBounds(getTimeAxisArea(rows.scrollBar));
    // The line runs down the ruler, the content and the lane under it, and is grabbed anywhere but on the
    // loop strip
    playhead.setBounds(getTimeAxisArea(rows.header.getUnion(rows.content).getUnion(rows.lane)));
    playhead.noGrabArea = playhead.getLocalArea(&ruler, ruler.getLoopStripBounds());

    zoom.setViewWidthPx(ruler.getWidth());
    applyPendingFit();
}

void ClipEditorPanel::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) {
    // The left column's list or keys, and the instruments, scroll by themselves, and nothing else
    if (getTimeAxisArea(getLocalBounds()).withRight(ruler.getRight()).contains(e.getPosition()))
        ruler.mouseWheelMove(e.getEventRelativeTo(&ruler), wheel);
}

void ClipEditorPanel::mouseMagnify(const MouseEvent& e, float scale) {
    if (getTimeAxisArea(getLocalBounds()).withRight(ruler.getRight()).contains(e.getPosition()))
        ruler.mouseMagnify(e.getEventRelativeTo(&ruler), scale);
}

bool ClipEditorPanel::keyPressed(const KeyPress& key) {
    return velocityLane != nullptr && velocityLane->keyPressed(key);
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
