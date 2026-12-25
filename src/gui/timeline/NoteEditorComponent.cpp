#include "NoteEditorComponent.h"

#include "ArrowNudge.h"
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

/** How much of a note's right end is for making it longer or shorter, in px. A note narrower than two of
    them has its right half for that and its left half for moving it, so both can be done to any note that
    is two pixels wide. */
constexpr float endZone = 6.0f;

/** Whether a change of beats that NoteEdits has limited is one: none is 0 there. */
bool isChange(tracktion::BeatDuration limited) {
    return std::abs(limited.inBeats()) >= NoteEdits::smallestChange.inBeats();
}

/** How far a view goes along an axis, at the least, to show a range of it: 0 where it shows it all. And 0
    for a range longer than the view, which no scroll shows: the view stays where it is. */
double getScrollToShow(Range<double> view, Range<double> wanted) {
    if (wanted.getLength() > view.getLength())
        return 0.0;
    if (wanted.getStart() < view.getStart())
        return wanted.getStart() - view.getStart();
    return jmax(0.0, wanted.getEnd() - view.getEnd());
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
        press.cancel();   // it is on the notes that go
        audition.stop();  // and so is a note that sounds
        notes.reset();    // before the track it reads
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
    // By the pixels it is drawn on, in its lane: the last drawn of those that are, which is on top
    const auto all = notes->getNotes();
    const auto found = std::find_if(all.rbegin(), all.rend(), [&](const TrackNotes::Note& note) {
        const auto drawn = getDrawnBounds(note);
        return note.key == *key && position.x >= drawn.getX() && position.x < drawn.getRight();
    });
    return found != all.rend() ? std::optional(*found) : std::nullopt;
}

int NoteEditorComponent::getAxisX(float x) const {
    return static_cast<int>(std::floor(x)) - getNotesArea().getX();
}

Rectangle<float> NoteEditorComponent::getDraggedRectangle() const {
    return getSelectionRectangle(press.getPressPosition(), press.getPosition(), getLanesArea().toFloat());
}

NoteEditorComponent::NoteRange NoteEditorComponent::getNoteRange(Rectangle<float> rectangle) const {
    const auto area = getLanesArea();
    const auto axis = getPitchAxis();
    const auto timeAt = [&](float x) { return zoom.xToTime(getAxisX(x)); };
    // A lane has its top edge and not its bottom one: a rectangle down to the area's bottom edge ends in the
    // last lane that shows, and not in the one under it
    const float bottom = jmin(rectangle.getBottom(), static_cast<float>(area.getBottom() - 1));
    return {{timeAt(rectangle.getX()), timeAt(rectangle.getRight())},
            axis.keyAtY(bottom).value_or(NoteEdits::lowestKey),
            axis.keyAtY(rectangle.getY()).value_or(NoteEdits::highestKey)};
}

bool NoteEditorComponent::isOnEndOf(const TrackNotes::Note& note, Point<float> position) const {
    const auto bounds = getDrawnBounds(note);
    return position.x >= bounds.getRight() - jmin(endZone, bounds.getWidth() / 2.0f);
}

MouseCursor NoteEditorComponent::getCursorAt(Point<float> position, const ModifierKeys& mods) const {
    // With Shift or Cmd a press changes what is selected, on a note's end as anywhere on it
    const auto note = addsToSelection(mods) ? std::nullopt : noteAt(position);
    return note && isOnEndOf(*note, position) ? MouseCursor::LeftRightResizeCursor : MouseCursor::NormalCursor;
}

std::optional<TrackNotes::Note> NoteEditorComponent::getNote(const ValueTree& state) const {
    if (notes == nullptr || ! state.isValid())
        return std::nullopt;
    const auto all = notes->getNotes();
    const auto found = std::ranges::find(all, state, &TrackNotes::Note::state);
    return found != all.end() ? std::optional(*found) : std::nullopt;
}

tracktion::TimeDuration NoteEditorComponent::getDraggedTime() const {
    return zoom.getTimePerPixel() * static_cast<double>(press.getOffset().x);
}

NoteEdits::NoteMove NoteEditorComponent::getDraggedMove() const {
    const auto grabbed = getNote(grabbedNote);
    if (! grabbed)
        return {};
    // In time the grabbed note's start goes with the pointer onto the grid's lines, and in keys the note is in
    // the lane the pointer is in. The others go as far: see NoteEdits::limitMove()
    const auto& tempos = editViewState.edit.tempoSequence;
    const auto start = grabbed->beats.getStart();
    const auto landed = grid.snapDragged(tempos.toTime(start), getDraggedTime());
    const float lanesDown = std::floor((press.getPosition().y - getPitchAxis().yOfKey(grabbed->key))
                                       / static_cast<float>(MidiPitchAxis::keyHeight));
    return {tempos.toBeats(landed) - start, -static_cast<int>(lanesDown)};
}

NoteEditorComponent::NoteResize NoteEditorComponent::getDraggedResize() const {
    const auto grabbed = getNote(grabbedNote);
    if (! grabbed)
        return {};
    // The grabbed note's end goes with the pointer onto the grid's lines: its own end, also where its clip
    // hides it. No note of the group gets shorter than the grid's step where the grabbed one starts
    const auto& tempos = editViewState.edit.tempoSequence;
    const auto end = grabbed->beats.getEnd();
    const auto landed = grid.snapDragged(tempos.toTime(end), getDraggedTime());
    const auto step = grid.getVisibleGridStepAt(tempos.toTime(grabbed->beats.getStart()));
    return {tempos.toBeats(landed) - end, tempos.toBeats(step.getEnd()) - tempos.toBeats(step.getStart())};
}

void NoteEditorComponent::mouseMove(const MouseEvent& e) {
    setMouseCursor(getCursorAt(e.position, e.mods));
}

void NoteEditorComponent::mouseDown(const MouseEvent& e) {
    press.cancel();  // one whose release never came
    const auto pairedWith = std::exchange(pairStart, std::nullopt);
    pairMade.reset();
    // The notes' area has the presses so far: the keys have none
    if (notes == nullptr || ! pressesNotes(e.mods) || ! getLanesArea().toFloat().contains(e.position))
        return;

    press.mouseDown(e);
    pressMods = e.mods;
    zoom.beginDrag();  // playback does not scroll the notes away under the pointer: see pressEnded()
    const auto note = noteAt(e.position);
    pressedOn = ! note ? PressedOn::lane : isOnEndOf(*note, e.position) ? PressedOn::noteEnd : PressedOn::note;
    // A double-click is two clicks on one thing. JUCE counts a press that comes soon after another and near
    // it, whatever the two are on, and counts no further than four: so the pairs are kept here
    const auto on = note ? note->state : ValueTree();
    if (e.getNumberOfClicks() > 1 && pairedWith == on)
        pairMade = on;
    else
        pairStart = on;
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
    } else {
        // A selected note keeps the others selected with it, unless this is a click: a drag is theirs too
        grabbedNote = note->state;
        if (! note->selected)
            notes->selectOnly(grabbedNote);
    }
    // The pressed note is heard while the button is down. Not one that the press took out of the selection
    if (! (pressMods.isCommandDown() && note->selected))
        sound(note->key, note->velocity);
}

void NoteEditorComponent::mouseDrag(const MouseEvent& e) {
    if (! press.mouseDrag(e) || (pressedOn != PressedOn::lane && ! grabbedNote.isValid()))
        return;
    repaint();  // the rectangle and the notes it would select, or the notes where the drag has them
    // The grabbed note is heard on the key the drag has it on, which is where it is drawn
    if (const auto grabbed = getNote(grabbedNote); grabbed && pressedOn == PressedOn::note) {
        const auto limited = NoteEdits::limitMove(notes->getClips(), notes->getSelectedNotes(), getDraggedMove());
        sound(grabbed->key + limited.keys, grabbed->velocity);
    }
}

void NoteEditorComponent::mouseUp(const MouseEvent& e) {
    press.mouseUp(e);
}

void NoteEditorComponent::pressEnded(DragGesture::End how) {
    // What a drag asks of the notes, while the press still says what was grabbed
    const auto move = pressedOn == PressedOn::note ? getDraggedMove() : NoteEdits::NoteMove();
    const auto resize = pressedOn == PressedOn::noteEnd ? getDraggedResize() : NoteResize();
    const auto on = std::exchange(pressedOn, PressedOn::nothing);
    const auto grabbed = std::exchange(grabbedNote, ValueTree());
    if (how != DragGesture::End::click) {
        pairStart.reset();  // no click, and so no part of a double-click
        pairMade.reset();
    }
    // The view is let go when all is done: a click's seek is a jump, and a view that is not held follows a
    // jump. In playback it then stays where it is, as one scrolled by hand: the next press, the second of a
    // double-click, finds under the pointer what the first did
    const ScopeGuard letViewGo {[this] {
        zoom.suspendFollow();
        zoom.endDrag();
    }};
    audition.stop();  // the note the press let be heard
    repaint();        // a rectangle goes, and the notes are where they are
    if (notes == nullptr || how == DragGesture::End::cancel)
        return;  // given up: the selection is as it was, and so are the notes

    if (on == PressedOn::note || on == PressedOn::noteEnd) {
        if (! grabbed.isValid())
            return;  // with Shift or Cmd: the press changed what is selected
        if (how == DragGesture::End::click) {
            notes->selectOnly(grabbed);
            return;
        }
        // The drag is written here, once
        if (on == PressedOn::note)
            moveSelectedNotes(move);
        else
            resizeSelectedNotes(resize);
    } else if (on == PressedOn::lane && how == DragGesture::End::commit) {
        const auto range = getNoteRange(getDraggedRectangle());
        notes->selectInRect(range.time, range.lowestKey, range.highestKey, addsToSelection(pressMods));
    } else if (on == PressedOn::lane) {
        // A click on an empty lane, as one on the tracks. Here at the release: at the press it would jump
        // the tune under a rectangle that is dragged in playback
        const int x = getAxisX(press.getPressPosition().x);
        editViewState.edit.getTransport().setPosition(grid.playheadTimeAtX(x, pressMods));
        if (! addsToSelection(pressMods))
            notes->deselectAll();
    }
}

void NoteEditorComponent::moveSelectedNotes(NoteEdits::NoteMove wanted) {
    const auto clips = notes->getClips();
    const auto selected = notes->getSelectedNotes();
    const auto limited = NoteEdits::limitMove(clips, selected, wanted);
    if (! isChange(limited.beats) && limited.keys == 0)
        return;
    auto& undo = editViewState.edit.getUndoManager();
    undo.beginNewTransaction("Move Notes");
    NoteEdits::moveNotes(clips, selected, wanted, undo);
}

void NoteEditorComponent::resizeSelectedNotes(NoteResize wanted) {
    const auto clips = notes->getClips();
    const auto selected = notes->getSelectedNotes();
    if (! isChange(NoteEdits::limitResize(clips, selected, wanted.wanted, wanted.shortest)))
        return;
    auto& undo = editViewState.edit.getUndoManager();
    undo.beginNewTransaction("Resize Notes");
    NoteEdits::resizeNotes(clips, selected, wanted.wanted, wanted.shortest, undo);
}

void NoteEditorComponent::mouseDoubleClick(const MouseEvent& e) {
    // JUCE tells of every click of a run from the second on. A double-click is one whose press made a pair
    const auto on = std::exchange(pairMade, std::nullopt);
    if (notes == nullptr || ! on)
        return;
    if (! on->isValid()) {
        if (! noteAt(e.position))
            addNoteAt(e.position, e.mods);
    } else if (const auto note = getNote(*on); note && ! addsToSelection(e.mods)) {
        // As Delete deletes a note that is selected alone: one step, named there. With Shift or Cmd the two
        // clicks changed what is selected, and that is all they do
        notes->selectOnly(note->state);
        editViewState.selectionManager.deleteSelected();
    }
}

void NoteEditorComponent::addNoteAt(Point<float> position, const ModifierKeys& mods) {
    const auto area = getLanesArea();
    const auto key = getPitchAxis().keyAtY(position.y);
    if (! key || ! area.toFloat().contains(position))
        return;
    // The clip under the pointer, the one drawn on top where two lie over each other
    const int x = getAxisX(position.x);
    const auto time = zoom.xToTime(x);
    const auto clips = notes->getClips();
    const auto under = std::ranges::find_if(clips.rbegin(), clips.rend(), [&](const auto& clip) {
        return clip != nullptr && clip->getEditTimeRange().contains(time);
    });
    if (under == clips.rend())
        return;
    auto& clip = **under;

    // From the grid's line at or before the pointer, the grid's step long. With Cmd from the frame nearest
    // the pointer, off the grid, as the playhead goes there with Cmd
    const auto& tempos = editViewState.edit.tempoSequence;
    const auto step = grid.getVisibleGridStepAt(time);
    const auto start = clip.getContentBeatAtTime(mods.isCommandDown() ? grid.timeAtX(x, true) : step.getStart());
    const auto length = tempos.toBeats(step.getEnd()) - tempos.toBeats(step.getStart());
    if (! NoteEdits::canAddNote(clip, start, length))
        return;  // a looped clip, or no room for a note: nothing is written, and there is no step to undo

    auto& undo = editViewState.edit.getUndoManager();
    undo.beginNewTransaction("Add Note");
    notes->selectOnly(NoteEdits::addNote(clip, *key, start, length, NoteEdits::defaultVelocity, undo));
    // The open clip follows the work, as it does a press on a note
    if (&clip != openClip.get())
        ClipEditor::show(editViewState, clip);
    // The new note is heard for a moment: the button is up by now
    sound(*key, NoteEdits::defaultVelocity);
    audition.stopSoon();
}

//==============================================================================
/** Hearing a note */

void NoteEditorComponent::sound(int key, int velocity) {
    if (track != nullptr)
        audition.play(*track, NoteAudition::getLiveChannel(), key, velocity);
}

bool NoteEditorComponent::keyPressed(const KeyPress& key) {
    // Esc with a button down gives the press up, and the arrows move the selected notes. Every other key is
    // the app's, and so are the arrows while no note is selected
    return press.keyPressed(key) || nudgeSelectedNotes(key);
}

//==============================================================================
/** The arrow keys */

std::optional<NoteEditorComponent::NoteRange> NoteEditorComponent::getSelectedRange() const {
    std::optional<NoteRange> range;
    if (notes != nullptr)
        for (const auto& note : notes->getNotes())
            if (note.selected)
                range = range ? NoteRange {range->time.getUnionWith(note.time), jmin(range->lowestKey, note.key),
                                           jmax(range->highestKey, note.key)}
                              : NoteRange {note.time, note.key, note.key};
    return range;
}

std::optional<TrackNotes::Note> NoteEditorComponent::getFirstSelectedNote() const {
    std::optional<TrackNotes::Note> first;
    if (notes != nullptr)
        for (const auto& note : notes->getNotes())
            if (note.selected && (! first || note.time.getStart() < first->time.getStart()))
                first = note;
    return first;
}

bool NoteEditorComponent::nudgeSelectedNotes(const KeyPress& key) {
    const auto first = getFirstSelectedNote();
    if (! first)
        return false;
    // The steps are the grid's where the first of the selected notes starts
    const auto start = first->time.getStart();
    const auto nudge = getArrowNudge(key, grid, start);
    if (! nudge)
        return false;
    if (press.isPressed())
        return true;  // a button is down: its press has the notes, as it has them from Delete

    // Each press of a key is a step to undo, also those of a key that is held down
    const auto& tempos = editViewState.edit.tempoSequence;
    moveSelectedNotes({tempos.toBeats(start + nudge->time) - tempos.toBeats(start), nudge->rowsUp});

    // The view goes with notes that the key took out of it, along the axis they went
    if (const auto moved = getSelectedRange(); moved && nudge->rowsUp != 0)
        showKeys(moved->lowestKey, moved->highestKey);
    else if (moved)
        showTime(moved->time);

    // On another key the first of them is heard, for a moment: no button holds it
    if (const auto moved = getNote(first->state); moved && moved->key != first->key) {
        sound(moved->key, moved->velocity);
        audition.stopSoon();
    }
    return true;
}

void NoteEditorComponent::showKeys(int lowestKey, int highestKey) {
    const auto axis = getPitchAxis();
    const double bottom = axis.getBottomKey();
    const double keysShown = static_cast<double>(axis.getViewHeight()) / MidiPitchAxis::keyHeight;
    const double scroll = getScrollToShow({bottom, bottom + keysShown},
                                          {static_cast<double>(lowestKey), static_cast<double>(highestKey + 1)});
    if (std::abs(scroll) > 0.0) {
        zoom.setViewY(MidiPitchAxis(axis.getViewHeight(), bottom + scroll).getBottomKey());
        repaint();
    }
}

void NoteEditorComponent::showTime(tracktion::TimeRange time) {
    if (zoom.isFollowingPlayhead())
        return;  // the view is the playhead's, which would take it back at the next frame
    const auto view = zoom.getRange();
    const double scroll = getScrollToShow({view.getStart().inSeconds(), view.getEnd().inSeconds()},
                                          {time.getStart().inSeconds(), time.getEnd().inSeconds()});
    if (std::abs(scroll) > 0.0)
        zoom.scrollBy(scroll / zoom.getTimePerPixel().inSeconds());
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

std::vector<TrackNotes::Note> NoteEditorComponent::getShownNotes() const {
    if (notes == nullptr)
        return {};
    if (isDraggingRectangle()) {
        const auto range = getNoteRange(getDraggedRectangle());
        return notes->getNotesSelectedInRect(range.time, range.lowestKey, range.highestKey, addsToSelection(pressMods));
    }
    if (isDraggingNotes() && pressedOn == PressedOn::note)
        return notes->getNotesMovedBy(getDraggedMove());
    if (isDraggingNotes() && pressedOn == PressedOn::noteEnd) {
        const auto resize = getDraggedResize();
        return notes->getNotesResizedBy(resize.wanted, resize.shortest);
    }
    return notes->getNotes();
}

Rectangle<float> NoteEditorComponent::getDrawnBounds(const TrackNotes::Note& note) const {
    // On whole pixels, as the grid's lines are, and at least one wide. Under its lane's top row, where the
    // line between two lanes is: notes on neighbouring keys stay two
    const auto exact = getNoteBounds(note);
    const float left = std::round(exact.getX());
    return Rectangle<float>::leftTopRightBottom(left, exact.getY() + 1.0f,
                                                jmax(left + 1.0f, std::round(exact.getRight())), exact.getBottom());
}

void NoteEditorComponent::paintNote(Graphics& g, const TrackNotes::Note& note, bool isInOpenClip) const {
    const auto bounds = getDrawnBounds(note);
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
    for (const auto& note : getShownNotes())
        paintNote(g, note, note.clip.get() == open);
    if (isDraggingRectangle())
        paintSelectionRectangle(g, getDraggedRectangle());
}

}  // namespace MoTool
