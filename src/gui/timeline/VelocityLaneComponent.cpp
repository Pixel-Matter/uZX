#include "VelocityLaneComponent.h"

#include "NoteLook.h"
#include "../common/LookAndFeel.h"

#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>

namespace MoTool {

namespace {

/** The row of a note, or nullptr when it has none: it went from under the press, as by Undo or with its clip. */
const TrackNotes::Note* findRow(const std::vector<TrackNotes::Note>& rows, const ValueTree& state) {
    const auto row = std::ranges::find(rows, state, &TrackNotes::Note::state);
    return row != rows.end() ? &*row : nullptr;
}

}  // namespace

VelocityLaneComponent::VelocityLaneComponent(EditViewState& evs, TimelineGrid& g)
    : editViewState(evs)
    , grid(g)
    , zoom(g.getZoom())
{
    press.onEnd = [this](DragGesture::End how) { pressEnded(how); };
    zoom.addListener(this);
    grid.addListener(this);
}

VelocityLaneComponent::~VelocityLaneComponent() {
    press.cancel();  // a button that is down: the view is let go
    grid.removeListener(this);
    zoom.removeListener(this);
}

void VelocityLaneComponent::setNotes(TrackNotes* shown, tracktion::MidiClip* open) {
    if (notes.get() != shown)
        press.cancel();  // it is on a bar of the notes that go
    notes = shown;
    openClip = open;
    repaint();
}

void VelocityLaneComponent::setLabelWidth(int width) {
    const int newWidth = jmax(0, width);
    if (labelWidth == newWidth)
        return;
    labelWidth = newWidth;
    repaint();
}

//==============================================================================
/** Bars */

float VelocityLaneComponent::getBarTop(int velocity) const {
    const float lift = static_cast<float>(velocity * valueHeight) / static_cast<float>(NoteEdits::highestVelocity);
    return static_cast<float>(getHeight() - headHeight) - std::round(lift);
}

Rectangle<float> VelocityLaneComponent::getBarBounds(const TrackNotes::Note& note) const {
    const float left = NoteLook::getStartX(zoom, getBarsArea().getX(), note.time.getStart());
    return Rectangle<float>::leftTopRightBottom(left, getBarTop(note.velocity), left + static_cast<float>(headWidth),
                                                static_cast<float>(getHeight()));
}

void VelocityLaneComponent::paintBar(Graphics& g, const TrackNotes::Note& note) const {
    const auto bar = getBarBounds(note);
    if (! g.getClipBounds().toFloat().intersects(bar))
        return;
    // The head, and the stem under it: no pixel twice, so a dim bar is as dim all over
    g.setColour(NoteLook::getFill(note.selected, note.clip.get() == openClip.get()));
    g.fillRect(bar.withHeight(static_cast<float>(headHeight)));
    g.fillRect(bar.withTrimmedTop(static_cast<float>(headHeight)).withWidth(static_cast<float>(stemWidth)));
}

//==============================================================================
/** Presses */

std::optional<TrackNotes::Note> VelocityLaneComponent::barAt(Point<float> position, bool selectedFirst) const {
    auto* shown = notes.get();
    const auto area = getBarsArea();
    if (shown == nullptr || ! area.toFloat().contains(position))
        return std::nullopt;

    // By whole pixels, as a bar is drawn: the column and the row the pointer is in
    const int column = static_cast<int>(std::floor(position.x)), row = static_cast<int>(std::floor(position.y));
    std::optional<TrackNotes::Note> taken;
    std::tuple<int, bool, int> nearest;
    for (const auto& note : shown->getNotes()) {
        const auto bar = getBarBounds(note).toNearestInt();
        if (! bar.intersects(area))
            continue;  // it does not show
        const int beside = jmax(0, bar.getX() - column, column - (bar.getRight() - 1));
        if (beside > grabReach)
            continue;
        // How far the bar is from the point: beside it, then a selected one first where that is asked, then
        // its head over or under it. Of two as far, the one drawn later, which is on top
        const int headBottom = bar.getY() + headHeight - 1;
        const int headAway = jmax(0, bar.getY() - row, row - headBottom);
        const std::tuple distance {beside, selectedFirst && ! note.selected, headAway};
        if (! taken || distance <= nearest) {
            taken = note;
            nearest = distance;
        }
    }
    return taken;
}

int VelocityLaneComponent::getVelocityChange(float pixelsUp) {
    const float units = pixelsUp * static_cast<float>(NoteEdits::highestVelocity) / static_cast<float>(valueHeight);
    return static_cast<int>(std::round(units));
}

int VelocityLaneComponent::getDraggedChange() const {
    // With Shift or Cmd the press changed what is selected, and a drag changes no more
    return pressedAs == NotePress::Outcome::held ? getVelocityChange(-press.getOffset().y) : 0;
}

std::vector<TrackNotes::Note> VelocityLaneComponent::getShownNotes() const {
    auto* shown = notes.get();
    if (shown == nullptr)
        return {};
    if (const int change = press.isDragging() ? getDraggedChange() : 0; change != 0) {
        auto changed = shown->getNotesWithVelocityChangedBy(change);
        if (findRow(changed, pressedNote) != nullptr)
            return changed;
    }
    return shown->getNotes();
}

String VelocityLaneComponent::getLabelText(const std::vector<TrackNotes::Note>& shownNotes) const {
    const auto* pressed = press.isPressed() ? findRow(shownNotes, pressedNote) : nullptr;
    return pressed != nullptr ? String(pressed->velocity) : String("Velocity");
}

void VelocityLaneComponent::mouseDown(const MouseEvent& e) {
    press.cancel();  // one whose release never came
    if (onPress != nullptr)
        onPress();  // whatever it is on: a press here is none of what stands beside the lane
    auto* shown = notes.get();
    // With Shift or Cmd the press changes what is selected and drags nothing: it has no use for a selected
    // note's bar before the one under the pointer
    const auto note = shown != nullptr && NotePress::isForNotes(e.mods)
                          ? barAt(e.position, ! NotePress::addsToSelection(e.mods))
                          : std::nullopt;
    if (! note)
        return;  // no bar there: the press is nothing's, and what is selected stays

    press.mouseDown(e);
    zoom.beginDrag();  // playback does not scroll the bars away under the pointer: see pressEnded()
    pressedNote = note->state;
    // What the press is to the selected notes and to the open clip, as a press on the note is anywhere
    pressedAs = NotePress::begin(editViewState, *shown, *note, openClip.get(), e.mods);
    repaint();  // the left column reads the note's velocity
}

void VelocityLaneComponent::mouseDrag(const MouseEvent& e) {
    if (press.mouseDrag(e) && pressedAs == NotePress::Outcome::held)
        repaint();  // the bars where the drag has them, and the left column the pressed note's velocity
}

void VelocityLaneComponent::mouseUp(const MouseEvent& e) {
    press.mouseUp(e);
}

bool VelocityLaneComponent::keyPressed(const KeyPress& key) {
    return press.keyPressed(key);
}

void VelocityLaneComponent::pressEnded(DragGesture::End how) {
    const auto pressed = std::exchange(pressedNote, ValueTree());
    // The view is let go, and in playback stays where it is, as after a press in the note editor
    const ScopeGuard letViewGo {[this] {
        zoom.suspendFollow();
        zoom.endDrag();
    }};
    repaint();  // the bars are where the notes have them, and the left column has the lane's name
    auto* shown = notes.get();
    if (shown == nullptr || how == DragGesture::End::cancel)
        return;  // given up: the selection is as the press made it, and the velocities as they were
    if (findRow(shown->getNotes(), pressed) == nullptr)
        return;  // nothing is changed in the name of a note that is gone
    // With Shift or Cmd the press changed what is selected, and that is all it does to the notes
    if (pressedAs == NotePress::Outcome::held) {
        if (how == DragGesture::End::click)
            NotePress::endAsClick(*shown, pressed);
        else
            shown->changeSelectedVelocities(getDraggedChange());  // the drag is written here, once
    }
    // The bar's note as it now is
    const auto rows = shown->getNotes();
    const auto* note = findRow(rows, pressed);
    if (note == nullptr)
        return;
    // A bar dragged and let go leaves its note's velocity to the notes that are added next
    if (pressedAs == NotePress::Outcome::held && how == DragGesture::End::commit)
        editViewState.clipEditorNewNoteVelocity = note->velocity;
    // The note is heard for a moment: the button is up. Not one that the press took out of the selection, as
    // a press on the note lets none be heard
    if (pressedAs != NotePress::Outcome::deselected && soundNote != nullptr)
        soundNote(note->key, note->velocity);
}

//==============================================================================
/** Painting */

void VelocityLaneComponent::paint(Graphics& g) {
    // The left column, in the look of the header's over it
    const auto label = getLabelArea();
    g.setColour(Colors::Theme::backgroundAlt);
    g.fillRect(label);
    g.setColour(Colors::Theme::textPrimary);
    g.setFont(Fonts::ui(Fonts::body));
    const auto rows = getShownNotes();
    g.drawText(getLabelText(rows), label.reduced(Space::margin, 0), Justification::centredLeft, true);

    // The bars, over the grid's lines, and nothing left of the time axis
    const auto area = getBarsArea();
    if (const Graphics::ScopedSaveState saved(g); g.reduceClipRegion(area)) {
        g.fillAll(Colors::Theme::background);
        MoLookAndFeel::drawTimelineGrid(g, area, grid.getTicks(), editViewState.getLineWidth());
        // The selected notes' last: over a bar that stands where theirs does
        for (const bool selected : {false, true})
            for (const auto& note : rows)
                if (note.selected == selected)
                    paintBar(g, note);
    }

    // A line parts the lane from the notes over it
    g.setColour(Colors::Theme::border);
    g.fillRect(getLocalBounds().removeFromTop(1));
}

}  // namespace MoTool
