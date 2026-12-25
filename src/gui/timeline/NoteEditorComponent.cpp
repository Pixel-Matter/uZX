#include "NoteEditorComponent.h"

#include "ClipEditorContent.h"
#include "NoteLanes.h"
#include "SelectionRectangle.h"
#include "../common/LookAndFeel.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace MoTool {

namespace {

// Of a note in a clip that is not the open one: as the line of such a clip in the PSG parameters
constexpr float dimAlpha = 0.4f;
// A note narrower than this has no edge drawn: it would be all edge
constexpr float minEdgedWidth = 3.0f;

/** Behind the keys' lanes: a track's lane, as in the tracks, where the lanes' dark rows show. */
Colour getBackground() {
    return Colors::Timeline::lane(false);
}

/** Whether a press with these buttons is for the notes: the left one, unless it is the menu's click, which
    is the right button and, on a Mac, the left one with Ctrl. */
bool pressesNotes(const ModifierKeys& mods) {
    return mods.isLeftButtonDown() && ! mods.isPopupMenu();
}

/** Whether a press with these keys adds to the selected notes, and leaves those selected already. */
bool addsToSelection(const ModifierKeys& mods) {
    return mods.isShiftDown() || mods.isCommandDown();
}

/** Whether what JUCE tells of as a double-click is the second click of a pair. It tells of every click of
    a run from the second on: the third is a click made soon after a double-click, near where that was, and
    is no double-click. */
bool isSecondClickOfPair(const MouseEvent& e) {
    return e.getNumberOfClicks() % 2 == 0;
}

}  // namespace

NoteEditorComponent::NoteEditorComponent(EditViewState& evs, TimelineGrid& g)
    : editViewState(evs)
    , grid(g)
    , zoom(g.getZoom())
{
    // Pressed, it gets the keys: Esc gives a drag up, and the rest go on to the app's commands
    setWantsKeyboardFocus(true);
    press.onEnd = [this](DragGesture::End how) { pressEnded(how); };
    zoom.addListener(this);
    grid.addListener(this);
    trackState.addListener(this);
}

NoteEditorComponent::~NoteEditorComponent() {
    press.cancel();  // a button that is down: the view is let go
    trackState.removeListener(this);
    grid.removeListener(this);
    zoom.removeListener(this);
}

void NoteEditorComponent::setClip(tracktion::MidiClip* clip) {
    openClip = clip;
    const tracktion::AudioTrack::Ptr clipTrack = clip != nullptr ? clip->getAudioTrack() : nullptr;
    if (clipTrack != track) {
        press.cancel();  // it is on the notes that go
        notes.reset();   // before the track it reads
        track = clipTrack;
        trackState = track != nullptr ? track->state : ValueTree();  // the listener goes with it
        if (track != nullptr) {
            notes = std::make_unique<TrackNotes>(*track, editViewState.selectionManager);
            notes->onChange = [this] { repaint(); };
        }
    }
    centreUnscrolledPitch();
    repaint();
}

void NoteEditorComponent::setKeysWidth(int width) {
    const int newWidth = jmax(0, width);
    if (keysWidth == newWidth)
        return;
    keysWidth = newWidth;
    repaint();
}

void NoteEditorComponent::resized() {
    centreUnscrolledPitch();
}

//==============================================================================
/** Pitch */

MidiPitchAxis NoteEditorComponent::getPitchAxis() const {
    return {getNotesArea().getHeight(), zoom.getViewY()};
}

void NoteEditorComponent::centreUnscrolledPitch() {
    const auto* open = openClip.get();
    const int height = getNotesArea().getHeight();
    if (zoom.hasViewY() || open == nullptr || notes == nullptr || height <= 0)
        return;

    std::optional<Range<int>> keys;
    for (const auto& note : notes->getNotes())
        if (note.clip.get() == open)
            keys = keys.value_or(Range<int>(note.key, note.key)).getUnionWith(note.key);
    const auto shown = keys.value_or(Range<int>(MidiPitchAxis::middleC, MidiPitchAxis::middleC));
    zoom.setViewY(MidiPitchAxis::centredOn(height, shown.getStart(), shown.getEnd()).getBottomKey());
    repaint();
}

void NoteEditorComponent::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) {
    // Up and down scrolls what is stacked here, the keys, as it scrolls the rows over the tracks. Sideways,
    // or with Shift or Cmd, a wheel is the time axis's there and here: the panel has it
    if (e.mods.isCommandDown() || e.mods.isShiftDown() || std::abs(wheel.deltaX) > std::abs(wheel.deltaY)) {
        Component::mouseWheelMove(e, wheel);
        return;
    }
    zoom.setViewY(getPitchAxis().scrolledBy(wheel.deltaY * wheelPixels).getBottomKey());
    repaint();
}

//==============================================================================
/** Presses */

Rectangle<int> NoteEditorComponent::getLanesArea() const {
    return getNotesArea().withTop(jmax(0, roundToInt(getPitchAxis().yOfKey(NoteEdits::highestKey))));
}

std::optional<TrackNotes::Note> NoteEditorComponent::noteAt(Point<float> position) const {
    if (notes == nullptr || ! getLanesArea().toFloat().contains(position))
        return std::nullopt;
    const auto key = getPitchAxis().keyAtY(position.y);
    if (! key)
        return std::nullopt;
    // The pixel the point is in: a note is drawn from the pixel of its start to the one before its end's
    const int x = static_cast<int>(std::floor(position.x)) - getNotesArea().getX();
    return notes->noteAt(zoom.xToTime(x), *key);
}

Rectangle<float> NoteEditorComponent::getDraggedRectangle() const {
    return getSelectionRectangle(press.getPressPosition(), press.getPosition(), getLanesArea().toFloat());
}

NoteEditorComponent::NoteRange NoteEditorComponent::getNoteRange(Rectangle<float> rectangle) const {
    const auto area = getLanesArea();
    const auto axis = getPitchAxis();
    const auto timeAt = [&](float x) { return zoom.xToTime(roundToInt(x) - area.getX()); };
    // A lane has its top edge and not its bottom one: a rectangle down to the area's bottom edge ends in the
    // last lane that shows, and not in the one under it
    const float bottom = jmin(rectangle.getBottom(), static_cast<float>(area.getBottom() - 1));
    return {{timeAt(rectangle.getX()), timeAt(rectangle.getRight())},
            axis.keyAtY(bottom).value_or(NoteEdits::lowestKey),
            axis.keyAtY(rectangle.getY()).value_or(NoteEdits::highestKey)};
}

void NoteEditorComponent::mouseDown(const MouseEvent& e) {
    press.cancel();  // one whose release never came
    // The notes' area has the presses so far: the keys have none
    if (notes == nullptr || ! pressesNotes(e.mods) || ! getLanesArea().toFloat().contains(e.position))
        return;

    press.mouseDown(e);
    pressMods = e.mods;
    zoom.beginDrag();  // playback does not scroll the notes away under the pointer
    const auto note = noteAt(e.position);
    pressedOn = note ? PressedOn::note : PressedOn::lane;
    if (! note)
        return;  // an empty lane's press does nothing until it ends: see pressEnded()

    // The open clip follows the work. The notes stay selected: ClipEditor::open would select the clip
    if (note->clip != nullptr && note->clip.get() != openClip.get())
        ClipEditor::show(editViewState, *note->clip);
    if (pressMods.isCommandDown()) {
        notes->toggle(note->state);
    } else if (pressMods.isShiftDown()) {
        if (! note->selected)
            notes->toggle(note->state);
    } else if (note->selected) {
        clickedSelectedNote = note->state;  // the others stay selected with it, unless this is a click
    } else {
        notes->selectOnly(note->state);
    }
}

void NoteEditorComponent::mouseDrag(const MouseEvent& e) {
    if (press.mouseDrag(e) && pressedOn == PressedOn::lane)
        repaint();  // the rectangle, and the notes it would select
}

void NoteEditorComponent::mouseUp(const MouseEvent& e) {
    press.mouseUp(e);
}

void NoteEditorComponent::pressEnded(DragGesture::End how) {
    const auto on = std::exchange(pressedOn, PressedOn::nothing);
    const auto clicked = std::exchange(clickedSelectedNote, ValueTree());
    zoom.endDrag();
    repaint();  // a rectangle goes
    if (notes == nullptr || how == DragGesture::End::cancel)
        return;  // given up: the selection is as it was

    if (on == PressedOn::note) {
        if (how == DragGesture::End::click && clicked.isValid())
            notes->selectOnly(clicked);
    } else if (on == PressedOn::lane && how == DragGesture::End::commit) {
        const auto range = getNoteRange(getDraggedRectangle());
        notes->selectInRect(range.time, range.lowestKey, range.highestKey, addsToSelection(pressMods));
    } else if (on == PressedOn::lane) {
        // A click on an empty lane, as one on the tracks. Here at the release: at the press it would jump
        // the tune under a rectangle that is dragged in playback
        const int x = roundToInt(press.getPressPosition().x) - getNotesArea().getX();
        editViewState.edit.getTransport().setPosition(grid.playheadTimeAtX(x, pressMods));
        if (! addsToSelection(pressMods))
            notes->deselectAll();
    }
}

void NoteEditorComponent::mouseDoubleClick(const MouseEvent& e) {
    // With Shift or Cmd its two clicks changed what is selected, and that is all they do
    if (notes == nullptr || ! isSecondClickOfPair(e) || ! pressesNotes(e.mods) || addsToSelection(e.mods))
        return;
    if (const auto note = noteAt(e.position)) {
        // As Delete deletes a note that is selected alone: one step, named there
        notes->selectOnly(note->state);
        editViewState.selectionManager.deleteSelected();
    }
}

bool NoteEditorComponent::keyPressed(const KeyPress& key) {
    // Esc with a button down gives the press up. Every other key is the app's
    return press.keyPressed(key);
}

//==============================================================================
/** What the track's tree tells: TrackNotes tells of its MIDI clips, and here of every clip's extent */

void NoteEditorComponent::valueTreePropertyChanged(ValueTree& tree, const Identifier&) {
    if (tree.getParent() == trackState && tracktion::Clip::isClipState(tree))
        repaint();
}

void NoteEditorComponent::valueTreeChildAdded(ValueTree& parent, ValueTree& child) {
    if (parent == trackState && tracktion::Clip::isClipState(child))
        repaint();
}

void NoteEditorComponent::valueTreeChildRemoved(ValueTree& parent, ValueTree& child, int) {
    if (parent == trackState && tracktion::Clip::isClipState(child))
        repaint();
}

//==============================================================================
/** Painting */

Rectangle<float> NoteEditorComponent::getNoteBounds(const TrackNotes::Note& note) const {
    const auto left = static_cast<float>(getNotesArea().getX());
    return Rectangle<float>::leftTopRightBottom(left + zoom.timeToX(note.time.getStart()), 0.0f,
                                                left + zoom.timeToX(note.time.getEnd()), 0.0f)
        .withY(getPitchAxis().yOfKey(note.key))
        .withHeight(static_cast<float>(MidiPitchAxis::keyHeight));
}

void NoteEditorComponent::paintNote(Graphics& g, const TrackNotes::Note& note, bool isInOpenClip) const {
    // On whole pixels, as the grid's lines are, and at least one wide. Under its lane's top row, where the
    // line between two lanes is: notes on neighbouring keys stay two
    const auto exact = getNoteBounds(note);
    const float left = std::round(exact.getX());
    const auto bounds = Rectangle<float>::leftTopRightBottom(left, exact.getY() + 1.0f,
                                                             jmax(left + 1.0f, std::round(exact.getRight())),
                                                             exact.getBottom());
    if (! g.getClipBounds().toFloat().intersects(bounds))
        return;

    const float alpha = isInOpenClip ? 1.0f : dimAlpha;
    g.setColour((note.selected ? Colors::Theme::primary : Colors::Theme::light).withAlpha(alpha));
    g.fillRect(bounds);
    // An edge parts notes that stand end to end on a key
    if (bounds.getWidth() >= minEdgedWidth) {
        g.setColour((note.selected ? Colors::Theme::light : Colors::Theme::dark.withAlpha(0.45f))
                        .withMultipliedAlpha(alpha));
        g.drawRect(bounds, 1.0f);
    }
}

void NoteEditorComponent::paint(Graphics& g) {
    const auto background = getBackground();
    g.fillAll(background);
    if (track == nullptr || notes == nullptr)
        return;

    const auto axis = getPitchAxis();
    const auto& lanes = MidiPitchAxis::getLanes();
    const int lineWidth = editViewState.getLineWidth();
    // The keys are a piano's and the lanes are shaded as its keys are, each C's the lighter: the lanes of
    // every clip of the track, whatever key a clip is in
    const auto laneView = makeLaneView(lanes, axis.makeLayout(), lineWidth);
    const DetectedKey keyOfC {Scale::Tonic::C};

    // A view taller than all the keys is empty above the highest
    const auto area = getLanesArea();
    if (const Graphics::ScopedSaveState saved(g); laneView && g.reduceClipRegion(getKeysArea().withTop(area.getY())))
        paintNoteKeys(g, *laneView, lanes, std::nullopt, NoteKeys::piano, NoteLanes::piano,
                      static_cast<float>(keysWidth), background);

    // The notes' area: the grid's lines, the lanes over the finest of them, and the grid's other lines again
    // over the lanes, as under the notes of a PSG clip in the tracks
    const Graphics::ScopedSaveState saved(g);
    if (! g.reduceClipRegion(area))
        return;
    MoLookAndFeel::drawTimelineGrid(g, area, grid.getTicks(), lineWidth);
    if (laneView) {
        paintNoteLanes(g, *laneView, lanes, NoteLanes::piano, keyOfC, background);
        paintTicksOverLanes(g, *laneView, grid, -area.getX(), background);
    }

    // Where each clip of the track lies, and the notes of those that have notes here
    const auto* open = openClip.get();
    const auto noteClips = notes->getClips();
    const auto hasNotesHere = [&](const tracktion::Clip& clip) {
        return std::ranges::any_of(noteClips, [&](const auto& held) { return held.get() == &clip; });
    };
    ClipEditor::paintTrackClipFrames(g, area, zoom, *track, open, hasNotesHere);
    if (! isDraggingRectangle()) {
        for (const auto& note : notes->getNotes())
            paintNote(g, note, note.clip.get() == open);
        return;
    }
    // A rectangle is dragged: the notes are drawn as its release would leave them selected
    const auto rectangle = getDraggedRectangle();
    const auto range = getNoteRange(rectangle);
    for (const auto& note : notes->getNotesSelectedInRect(range.time, range.lowestKey, range.highestKey,
                                                           addsToSelection(pressMods)))
        paintNote(g, note, note.clip.get() == open);
    paintSelectionRectangle(g, rectangle);
}

}  // namespace MoTool
