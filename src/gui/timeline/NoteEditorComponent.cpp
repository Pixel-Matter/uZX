#include "NoteEditorComponent.h"

#include "ArrowNudge.h"
#include "ClipEditorContent.h"
#include "NoteLanes.h"
#include "NoteLook.h"
#include "NotePress.h"
#include "SelectionRectangle.h"
#include "../common/LookAndFeel.h"
#include "../../plugins/uZX/instrument/ChipInstrumentPlugin.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace MoTool {

namespace {

// A note narrower than this has no edge drawn: it would be all edge
constexpr float minEdgedWidth = 3.0f;

/** Behind the keys' lanes: a track's lane, as in the tracks, where the lanes' dark rows show. */
Colour getBackground() {
    return Colors::Timeline::lane(false);
}

/** How much of a note is for making it longer or shorter at each edge, in px. A note narrower than two of
    them has its right half for that and its left half for moving it, so both can be done to any note that
    is two pixels wide. Its left edge gets what is over in a wider one. */
constexpr float edgeZone = 6.0f;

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
    editViewState.edit.state.addListener(this);
    editViewState.edit.engine.getPropertyStorage().getPropertiesFile().addChangeListener(this);
}

NoteEditorComponent::~NoteEditorComponent() {
    press.cancel();  // a button that is down: the view is let go
    editViewState.edit.engine.getPropertyStorage().getPropertiesFile().removeChangeListener(this);
    editViewState.edit.state.removeListener(this);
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
        trackState = track != nullptr ? track->state : ValueTree();
        if (track != nullptr) {
            notes = std::make_unique<TrackNotes>(*track, editViewState.selectionManager);
            notes->onChange = [this] {
                repaint();
                if (onNotesChange != nullptr)
                    onNotesChange();
            };
        }
    }
    centreUnscrolledPitch();
    repaint();
}

void NoteEditorComponent::setLeftColumnWidth(int width) {
    const int newWidth = jmax(0, width);
    if (leftColumnWidth == newWidth)
        return;
    leftColumnWidth = newWidth;
    repaint();
}

void NoteEditorComponent::resized() {
    centreUnscrolledPitch();
    if (onShownKeysChange != nullptr)
        onShownKeysChange();
}

Rectangle<int> NoteEditorComponent::getKeysArea() const {
    return getLeftColumn().removeFromRight(getNoteKeysWidth(editViewState.edit.engine));
}

DetectedKey NoteEditorComponent::getKey() const {
    return Helpers::getProjectTuning(editViewState.edit).getKey();
}

//==============================================================================
/** Pitch */

MidiPitchAxis NoteEditorComponent::getPitchAxis() const {
    return {getNotesArea().getHeight(), zoom.getViewY(), getKeyHeight()};
}

double NoteEditorComponent::getKeyHeight() const {
    const double zoomed = zoom.getUnitHeight();
    return zoomed > 0.0 ? zoomed : MidiPitchAxis::defaultKeyHeight;
}

void NoteEditorComponent::zoomKeysAround(float y, double scale) {
    // Kept with its part of a pixel, so that small turns of a wheel add up
    const double height = jlimit<double>(MidiPitchAxis::minKeyHeight, MidiPitchAxis::maxKeyHeight, getKeyHeight() * scale);
    const auto zoomed = getPitchAxis().zoomedAround(y, height);
    zoom.setUnitHeight(height);
    scrollKeysTo(zoomed.getBottomKey());
}

void NoteEditorComponent::scrollKeysTo(double bottomKey) {
    zoom.setViewY(MidiPitchAxis(getNotesArea().getHeight(), bottomKey, getKeyHeight()).getBottomKey());
    repaint();
    if (onShownKeysChange != nullptr)
        onShownKeysChange();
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
    scrollKeysTo(MidiPitchAxis::centredOn(height, shown.getStart(), shown.getEnd(), getKeyHeight()).getBottomKey());
}

void NoteEditorComponent::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) {
    // Up and down scrolls what is stacked here, the keys, as it scrolls the rows over the tracks. Sideways,
    // or with Shift or Cmd, a wheel is the time axis's there and here: the panel has it
    if (e.mods.isCommandDown() || e.mods.isShiftDown() || std::abs(wheel.deltaX) > std::abs(wheel.deltaY)) {
        Component::mouseWheelMove(e, wheel);
        return;
    }
    // Option copies the notes of a drag, in which a wheel brings other keys under the pointer
    if (e.mods.isAltDown() && ! isPressed()) {
        zoomKeysAround(e.position.y, std::exp2(static_cast<double>(wheel.deltaY) * ZoomViewState::wheelDoublings));
        return;
    }
    // As far for a wheel's delta as the time axis goes
    const auto pixels = wheel.deltaY * static_cast<float>(ZoomViewState::wheelPixels);
    scrollKeysTo(getPitchAxis().scrolledBy(pixels).getBottomKey());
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

NoteEditorComponent::PressedOn NoteEditorComponent::getPartAt(const TrackNotes::Note& note,
                                                              Point<float> position,
                                                              const ModifierKeys& mods) const {
    if (mods.isAltDown())
        return PressedOn::note;
    const auto bounds = getDrawnBounds(note);
    if (position.x >= bounds.getRight() - jmin(edgeZone, bounds.getWidth() / 2.0f))
        return PressedOn::noteEnd;
    // What moves the note is as wide as an edge before the start gets any
    const float startZone = jlimit(0.0f, edgeZone, bounds.getWidth() - 2.0f * edgeZone);
    return position.x < bounds.getX() + startZone ? PressedOn::noteStart : PressedOn::note;
}

MouseCursor NoteEditorComponent::getCursorAt(Point<float> position, const ModifierKeys& mods) const {
    // With Shift or Cmd a press changes what is selected, on a note's edges as anywhere on it
    const auto note = NotePress::addsToSelection(mods) ? std::nullopt : noteAt(position);
    if (! note)
        return MouseCursor::NormalCursor;
    if (mods.isAltDown())
        return MouseCursor::CopyingCursor;
    return getPartAt(*note, position, mods) != PressedOn::note ? MouseCursor::LeftRightResizeCursor
                                                               : MouseCursor::NormalCursor;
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
    return {tempos.toBeats(landed) - start, getPitchAxis().laneAtY(press.getPosition().y) - grabbed->key};
}

void NoteEditorComponent::setCopying(const ModifierKeys& mods) {
    const bool copies = mods.isAltDown() && pressedOn == PressedOn::note && grabbedNote.isValid();
    if (copying == copies)
        return;
    copying = copies;
    setMouseCursor(copying ? MouseCursor::CopyingCursor : MouseCursor::NormalCursor);
    repaint();
}

void NoteEditorComponent::modifierKeysChanged(const ModifierKeys& mods) {
    if (press.isPressed())
        setCopying(mods);  // the pointer may stand still: no other event tells of the key
    Component::modifierKeysChanged(mods);
}

NoteEditorComponent::NoteResize NoteEditorComponent::getDraggedResize() const {
    const auto grabbed = getNote(grabbedNote);
    if (! grabbed)
        return {};
    // The grabbed note's edge goes with the pointer onto the grid's lines: its own edge, also where its clip
    // hides it. No note of the group gets shorter than the grid's step where the grabbed one starts
    const auto& tempos = editViewState.edit.tempoSequence;
    const auto edge = pressedOn == PressedOn::noteStart ? NoteEdits::NoteEdge::start : NoteEdits::NoteEdge::end;
    const auto from = edge == NoteEdits::NoteEdge::start ? grabbed->beats.getStart() : grabbed->beats.getEnd();
    const auto landed = grid.snapDragged(tempos.toTime(from), getDraggedTime());
    const auto step = grid.getVisibleGridStepAt(tempos.toTime(grabbed->beats.getStart()));
    return {tempos.toBeats(landed) - from, tempos.toBeats(step.getEnd()) - tempos.toBeats(step.getStart()), edge};
}

void NoteEditorComponent::mouseMove(const MouseEvent& e) {
    setMouseCursor(getCursorAt(e.position, e.mods));
}

void NoteEditorComponent::mouseDown(const MouseEvent& e) {
    press.cancel();  // one whose release never came
    const auto pairedWith = std::exchange(pairStart, std::nullopt);
    pairMade.reset();
    if (e.mods.isPopupMenu()) {
        showMenu(buildKeysColumnMenu(editViewState.edit.engine));
        return;
    }
    if (notes == nullptr || ! NotePress::isForNotes(e.mods))
        return;
    if (getKeysArea().toFloat().contains(e.position)) {
        strikeKeyAt(e.position);
        if (pressedKey)
            press.mouseDown(e);
        return;
    }
    if (! getLanesArea().toFloat().contains(e.position))
        return;

    press.mouseDown(e);
    pressMods = e.mods;
    zoom.beginDrag();  // playback does not scroll the notes away under the pointer: see pressEnded()
    const auto note = noteAt(e.position);
    pressedOn = note ? getPartAt(*note, e.position, e.mods) : PressedOn::lane;
    // A double-click is two clicks on one thing. JUCE counts a press that comes soon after another and near
    // it, whatever the two are on, and counts no further than four: so the pairs are kept here
    const auto on = note ? note->state : ValueTree();
    if (e.getNumberOfClicks() > 1 && pairedWith == on)
        pairMade = on;
    else
        pairStart = on;
    if (! note)
        return;  // an empty lane's press does nothing until it ends: see pressEnded()

    // What the press is to the selected notes and to the open clip, as a press on a note is anywhere
    const auto pressed = NotePress::begin(editViewState, *notes, *note, openClip.get(), pressMods);
    if (pressed == NotePress::Outcome::held)
        grabbedNote = note->state;
    setCopying(e.mods);
    // The pressed note is heard while the button is down. Not one that the press took out of the selection
    if (pressed != NotePress::Outcome::deselected)
        sound(*note, note->key);
}

void NoteEditorComponent::mouseDrag(const MouseEvent& e) {
    const bool isDrag = press.mouseDrag(e);
    if (press.isPressed() && pressedKey)
        strikeKeyAt(e.position);
    if (! isDrag || (pressedOn != PressedOn::lane && ! grabbedNote.isValid()))
        return;
    setCopying(e.mods);
    repaint();  // the rectangle and the notes it would select, or the notes where the drag has them
    // The grabbed note is heard on the key the drag has it on, which is where it is drawn
    if (const auto grabbed = getNote(grabbedNote); grabbed && pressedOn == PressedOn::note) {
        const auto limited = NoteEdits::limitMove(notes->getClips(), notes->getSelectedNotes(), getDraggedMove());
        sound(*grabbed, grabbed->key + limited.keys);
    }
}

void NoteEditorComponent::mouseUp(const MouseEvent& e) {
    if (press.isPressed())
        setCopying(e.mods);  // as the button is let go: what the drag comes to
    press.mouseUp(e);
}

void NoteEditorComponent::pressEnded(DragGesture::End how) {
    if (std::exchange(pressedKey, std::nullopt)) {
        audition.stop();
        repaint(getKeysArea());
        return;
    }
    // What a drag asks of the notes, while the press still says what was grabbed
    const auto move = pressedOn == PressedOn::note ? getDraggedMove() : NoteEdits::NoteMove();
    const auto resize = isPressedOnEdge() ? getDraggedResize() : NoteResize();
    const auto on = std::exchange(pressedOn, PressedOn::nothing);
    const auto grabbed = std::exchange(grabbedNote, ValueTree());
    const bool copies = std::exchange(copying, false);
    if (how != DragGesture::End::click)
        endClickPair();  // no click, and so no part of a double-click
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

    if (on == PressedOn::note || on == PressedOn::noteStart || on == PressedOn::noteEnd) {
        if (! grabbed.isValid())
            return;  // with Shift or Cmd: the press changed what is selected
        if (how == DragGesture::End::click) {
            NotePress::endAsClick(*notes, grabbed);
            return;
        }
        // The drag is written here, once
        if (on == PressedOn::note && copies)
            notes->copySelectedNotesBy(move);
        else if (on == PressedOn::note)
            notes->moveSelectedNotes(move);
        else
            notes->resizeSelectedNotes(resize.wanted, resize.shortest, resize.edge);
    } else if (on == PressedOn::lane && how == DragGesture::End::commit) {
        const auto range = getNoteRange(getDraggedRectangle());
        notes->selectInRect(range.time, range.lowestKey, range.highestKey, NotePress::addsToSelection(pressMods));
    } else if (on == PressedOn::lane) {
        // A click on an empty lane, as one on the tracks. Here at the release: at the press it would jump
        // the tune under a rectangle that is dragged in playback
        const int x = getAxisX(press.getPressPosition().x);
        editViewState.edit.getTransport().setPosition(grid.playheadTimeAtX(x, pressMods));
        if (! NotePress::addsToSelection(pressMods))
            notes->deselectAll();
    }
}

void NoteEditorComponent::endClickPair() {
    pairStart.reset();
    pairMade.reset();
}

void NoteEditorComponent::mouseDoubleClick(const MouseEvent& e) {
    // JUCE tells of every click of a run from the second on. A double-click is one whose press made a pair
    const auto on = std::exchange(pairMade, std::nullopt);
    if (notes == nullptr || ! on)
        return;
    if (! on->isValid()) {
        if (! noteAt(e.position))
            addNoteAt(e.position, e.mods);
    } else if (const auto note = getNote(*on); note && ! NotePress::addsToSelection(e.mods)) {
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
    const auto under = notes->getClipAt(time);
    if (under == nullptr)
        return;
    auto& clip = *under;

    // From the grid's line at or before the pointer, the grid's step long. With Cmd from the frame nearest
    // the pointer, off the grid, as the playhead goes there with Cmd
    const auto& tempos = editViewState.edit.tempoSequence;
    const auto step = grid.getVisibleGridStepAt(time);
    const auto start = clip.getContentBeatAtTime(mods.isCommandDown() ? grid.timeAtX(x, true) : step.getStart());
    const auto length = tempos.toBeats(step.getEnd()) - tempos.toBeats(step.getStart());
    const int velocity = editViewState.clipEditorNewNoteVelocity;  // the view's, for a new note
    const auto* instrument = uZX::findInstrument(*track);
    const auto added = notes->addNote(clip, *key, start, length, velocity,
                                      instrument != nullptr ? instrument->getShownSlot() : InstrumentPalette::ownSlot);
    if (! added.isValid())
        return;  // a looped clip, or no room for a note
    // The open clip follows the work, as it does a press on a note
    if (&clip != openClip.get())
        ClipEditor::show(editViewState, clip);
    // The new note is heard: the button is up by now
    if (const auto note = getNote(added))
        soundForAMoment(*note);
}

//==============================================================================
/** Hearing a note */

void NoteEditorComponent::sound(const TrackNotes::Note& note, int key) {
    if (track == nullptr)
        return;
    // A note played by hand plays the instrument that is shown
    if (auto* instrument = uZX::findInstrument(*track); instrument != nullptr && instrument->getShownSlot() != note.instrument)
        instrument->showSlot(note.instrument);
    audition.play(*track, NoteAudition::getLiveChannel(), key, note.velocity);
}

void NoteEditorComponent::strikeKeyAt(Point<float> position) {
    const auto laneView = getLaneView();
    const auto area = getKeysArea().toFloat();
    if (! laneView || track == nullptr || ! Range(area.getY(), area.getBottom()).contains(position.y))
        return;  // past the view, where no key shows
    const auto key = getNoteKeyAt(*laneView, MidiPitchAxis::getLanes(), getNoteKeys(editViewState.edit.engine),
                                  position.translated(-area.getX(), 0.0f));
    if (! key || key == pressedKey)
        return;  // where there is no key, the last one the pointer was on sounds on
    pressedKey = key;
    repaint(getKeysArea());
    audition.play(*track, NoteAudition::getLiveChannel(), *key, editViewState.clipEditorNewNoteVelocity);
}

void NoteEditorComponent::soundForAMoment(const TrackNotes::Note& note) {
    sound(note, note.key);
    audition.stopSoon();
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
    // A button is down: its press has the notes, as it has them from Delete
    if (isPressed())
        return true;

    // Each press of a key is a step to undo, also those of a key that is held down
    const auto& tempos = editViewState.edit.tempoSequence;
    notes->moveSelectedNotes({tempos.toBeats(start + nudge->time) - tempos.toBeats(start), nudge->rowsUp});

    // The view goes with notes that the key took out of it, along the axis they went
    if (const auto moved = getSelectedRange(); moved && nudge->rowsUp != 0)
        showKeys(moved->lowestKey, moved->highestKey);
    else if (moved)
        showTime(moved->time);

    // On another key the first of them is heard, for a moment: no button holds it
    if (const auto moved = getNote(first->state); moved && moved->key != first->key)
        soundForAMoment(*moved);
    return true;
}

//==============================================================================
/** The Edit menu's commands */

bool NoteEditorComponent::hasSelectedNotes() const {
    return notes != nullptr && ! notes->getSelectedNotes().empty();
}

void NoteEditorComponent::duplicateSelectedNotes() {
    const auto selected = getSelectedRange();
    if (! selected || isPressed())
        return;
    const auto& tempos = editViewState.edit.tempoSequence;
    const auto steps = grid.getVisibleGridStepsOver(selected->time);
    notes->duplicateSelectedNotes(tempos.toBeats(steps.getEnd()) - tempos.toBeats(steps.getStart()));
    showSelectedNotes();
}

void NoteEditorComponent::copySelectedNotes() {
    if (notes != nullptr && ! isPressed())
        notes->copySelectedNotes();
}

void NoteEditorComponent::cutSelectedNotes() {
    if (notes != nullptr && ! isPressed())
        notes->cutSelectedNotes();
}

NoteEditorComponent::PastePlace NoteEditorComponent::getPastePlace() const {
    if (notes == nullptr)
        return {};
    auto time = zoom.getPlayheadPosition();  // where it is seen
    if (editViewState.edit.getTransport().isPlaying())
        time = grid.snapTimeToVisibleGrid(time);
    tracktion::MidiClip::Ptr clip = openClip.get();
    if (clip == nullptr || ! clip->getEditTimeRange().contains(time))
        clip = notes->getClipAt(time);
    return clip != nullptr ? PastePlace {clip, clip->getContentBeatAtTime(time)} : PastePlace {};
}

bool NoteEditorComponent::canPasteNotes() const {
    const auto place = getPastePlace();
    return place.clip != nullptr && notes->canPasteNotes(*place.clip, place.start);
}

void NoteEditorComponent::pasteNotes() {
    if (isPressed() || ! canPasteNotes())
        return;
    const auto place = getPastePlace();
    notes->pasteNotes(*place.clip, place.start);
    // The open clip follows the work, as it does a new note
    if (place.clip.get() != openClip.get())
        ClipEditor::show(editViewState, *place.clip);
    showSelectedNotes();
}

void NoteEditorComponent::showSelectedNotes() {
    if (const auto selected = getSelectedRange()) {
        showKeys(selected->lowestKey, selected->highestKey);
        showTime(selected->time);
    }
}

//==============================================================================
/** Scrolling to what was edited */

void NoteEditorComponent::showKeys(int lowestKey, int highestKey) {
    const auto shown = getPitchAxis().getKeyRange();
    const double scroll = getScrollToShow(shown, {static_cast<double>(lowestKey), static_cast<double>(highestKey + 1)});
    if (std::abs(scroll) > 0.0)
        scrollKeysTo(shown.getStart() + scroll);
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
/** What the edit's tree tells: TrackNotes tells of the track's MIDI clips, and here of every clip's extent */

void NoteEditorComponent::valueTreePropertyChanged(ValueTree& tree, const Identifier& property) {
    if ((tracktion::Clip::isClipState(tree) && tree.getParent() == trackState)
        || (tree == editViewState.edit.state && Helpers::isProjectTuningProperty(property)))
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
    const auto axis = getPitchAxis();
    return Rectangle<float>::leftTopRightBottom(left + zoom.timeToX(note.time.getStart()), 0.0f,
                                                left + zoom.timeToX(note.time.getEnd()), 0.0f)
        .withY(axis.yOfKey(note.key))
        .withHeight(static_cast<float>(axis.getKeyHeight()));
}

std::vector<TrackNotes::Note> NoteEditorComponent::getShownNotes() const {
    if (notes == nullptr)
        return {};
    if (isDraggingRectangle()) {
        const auto range = getNoteRange(getDraggedRectangle());
        return notes->getNotesSelectedInRect(range.time, range.lowestKey, range.highestKey,
                                             NotePress::addsToSelection(pressMods));
    }
    if (isDraggingNotes() && pressedOn == PressedOn::note)
        return copying ? notes->getNotesCopiedBy(getDraggedMove()) : notes->getNotesMovedBy(getDraggedMove());
    if (isDraggingNotes() && isPressedOnEdge()) {
        const auto resize = getDraggedResize();
        return notes->getNotesResizedBy(resize.wanted, resize.shortest, resize.edge);
    }
    return notes->getNotes();
}

Rectangle<float> NoteEditorComponent::getDrawnBounds(const TrackNotes::Note& note) const {
    // On whole pixels, as the grid's lines are, and at least one wide. Under its lane's top row, where the
    // line between two lanes is: notes on neighbouring keys stay two
    const auto exact = getNoteBounds(note);
    const float left = NoteLook::getStartX(zoom, getNotesArea().getX(), note.time.getStart());
    return Rectangle<float>::leftTopRightBottom(left, exact.getY() + 1.0f,
                                                jmax(left + 1.0f, std::round(exact.getRight())), exact.getBottom());
}

void NoteEditorComponent::paintNote(Graphics& g, const TrackNotes::Note& note, bool isInOpenClip) const {
    const auto bounds = getDrawnBounds(note);
    if (! g.getClipBounds().toFloat().intersects(bounds))
        return;

    g.setColour(NoteLook::getFill(note, isInOpenClip));
    g.fillRect(bounds);
    // An edge parts notes that stand end to end on a key
    if (bounds.getWidth() >= minEdgedWidth) {
        g.setColour((note.selected ? Colors::Theme::light : Colors::Theme::dark.withAlpha(0.45f))
                        .withMultipliedAlpha(NoteLook::getAlpha(isInOpenClip)));
        g.drawRect(bounds, 1.0f);
    }
}

std::optional<LaneView> NoteEditorComponent::getLaneView() const {
    return makeLaneView(MidiPitchAxis::getLanes(), getPitchAxis().makeLayout(), editViewState.getLineWidth());
}

void NoteEditorComponent::paint(Graphics& g) {
    const auto background = getBackground();
    g.fillAll(background);
    if (track == nullptr || notes == nullptr)
        return;

    const auto axis = getPitchAxis();
    const auto& lanes = MidiPitchAxis::getLanes();
    const int lineWidth = editViewState.getLineWidth();
    const auto laneView = getLaneView();
    const auto lanesMode = getNoteLanes(editViewState);
    const auto key = getKey();

    // A view taller than all the keys is empty above the highest
    const auto area = getLanesArea();
    g.setColour(Colors::Theme::backgroundAlt);  // left of the keys, in the look of the header's column over it
    g.fillRect(getLeftColumn());
    const auto keysArea = getKeysArea();
    if (const Graphics::ScopedSaveState saved(g);
        laneView && g.reduceClipRegion(keysArea.withTop(jmin(area.getY(), keysArea.getBottom())))) {
        g.setOrigin(keysArea.getX(), 0);
        paintNoteKeys(g, *laneView, lanes, key, getNoteKeys(editViewState.edit.engine), lanesMode,
                      static_cast<float>(keysArea.getWidth()), background, pressedKey);
    }

    // The notes' area: the grid's lines, the lanes over the finest of them, and the grid's other lines again
    // over the lanes, as under the notes of a PSG clip in the tracks
    const Graphics::ScopedSaveState saved(g);
    if (! g.reduceClipRegion(area))
        return;
    MoLookAndFeel::drawTimelineGrid(g, area, grid.getTicks(), lineWidth);
    if (laneView && lanesMode != NoteLanes::hidden) {
        paintNoteLanes(g, *laneView, lanes, lanesMode, key, background);
        paintTicksOverLanes(g, *laneView, grid, -area.getX(), background);
    }

    // Where each clip of the track starts and ends, and the notes of those that have notes here. The lanes'
    // shades say what a row is: no clip's colour lies over them
    const auto* open = openClip.get();
    const auto noteClips = notes->getClips();
    const auto hasNotesHere = [&](const tracktion::Clip& clip) {
        return std::ranges::any_of(noteClips, [&](const auto& held) { return held.get() == &clip; });
    };
    ClipEditor::paintTrackClipFrames(g, area, zoom, *track, open, hasNotesHere, false);
    for (const auto& note : getShownNotes())
        paintNote(g, note, note.clip.get() == open);
    if (isDraggingRectangle())
        paintSelectionRectangle(g, getDraggedRectangle());
}

}  // namespace MoTool
