#include "TrackNotes.h"

#include "../../models/InstrumentPalette.h"

#include <algorithm>
#include <cmath>
#include <ranges>

namespace MoTool {

namespace {

/** Where a note stands in the project's beats, whole: as MidiNote::getEditTimeRange() places it, less the
    clip's quantisation. Of a looped clip's note, its first pass. */
tracktion::BeatRange getProjectBeats(const tracktion::MidiClip& clip, const tracktion::MidiNote& note) {
    const auto start = note.getStartBeat() - toDuration(clip.getLoopStartBeats())
                       + toDuration(clip.getContentStartBeat());
    return {start, start + note.getLengthBeats()};
}

/** The part of those beats inside the clip, in the project's time: what sounds of the note, and what the
    editor shows. */
tracktion::TimeRange getSoundingTime(const tracktion::MidiClip& clip, tracktion::BeatRange beats) {
    return clip.edit.tempoSequence.toTime(beats).getIntersectionWith(clip.getEditTimeRange());
}

/** Whether a note that sounds over `sounding` on `key` is in a rectangle of time and keys: one that
    sounds there at all, however little of it. */
bool isInRect(tracktion::TimeRange sounding, int key, tracktion::TimeRange time, int lowestKey, int highestKey) {
    return ! sounding.isEmpty() && sounding.intersects(time) && key >= lowestKey && key <= highestKey;
}

/** Whether a change of beats that NoteEdits has limited is one: none is 0 there. */
bool isChange(tracktion::BeatDuration limited) {
    return std::abs(limited.inBeats()) >= NoteEdits::smallestChange.inBeats();
}
bool isChange(NoteEdits::NoteMove limited) {
    return isChange(limited.beats) || limited.keys != 0;
}

/** What the clipboard has, if that is notes. */
const std::vector<juce::ValueTree>& getNotesOnClipboard() {
    static const std::vector<juce::ValueTree> none;
    const auto* copied = tracktion::Clipboard::getInstance()->getContentWithType<tracktion::Clipboard::MIDIEvents>();
    return copied != nullptr ? copied->notes : none;
}

}  // namespace

TrackNotes::TrackNotes(tracktion::AudioTrack& track, tracktion::SelectionManager& selectionManager)
    : track_(&track), trackState_(track.state), selectionManager_(selectionManager) {
    trackState_.addListener(this);
    update();
}

TrackNotes::~TrackNotes() {
    cancelPendingUpdate();
    trackState_.removeListener(this);
}

//==============================================================================
/** The clips and the selection */

NoteEdits::Clips TrackNotes::findClips() const {
    NoteEdits::Clips found;
    if (trackState_.getRoot() != track_->edit.state)
        return found;  // the track was deleted, and is kept by what holds it

    // By the state's type: a PSG clip is a tracktion::MidiClip too, with a type of its own
    for (auto* clip : track_->getClips())
        if (clip->state.hasType(tracktion::IDs::MIDICLIP))
            if (auto* midi = dynamic_cast<tracktion::MidiClip*>(clip); midi != nullptr && midi->hasValidSequence())
                found.push_back(midi);
    return found;
}

/** Called before anything here is read. The engine's lists hear of a clip in an order of their own, so the
    clips are compared at each use and not when the tree tells of one. */
void TrackNotes::update() {
    if (auto found = findClips(); found != clips_) {
        selection_.reset();  // before the clips it points to
        clips_ = std::move(found);
    }
    if (selection_ == nullptr && ! clips_.empty()) {
        juce::Array<tracktion::MidiClip*> clips;
        for (const auto& clip : clips_)
            clips.add(clip.get());
        selection_ = std::make_unique<tracktion::SelectedMidiEvents>(clips);
        selection_->addChangeListener(this);
    }
    // A selection that left its manager has emptied itself: the engine prunes none outside one
    jassert(selection_ == nullptr || ! selection_->anythingSelected()
            || selectionManager_.isSelected(selection_.get()));
}

NoteEdits::Clips TrackNotes::getClips() {
    update();
    return clips_;
}

tracktion::MidiClip::Ptr TrackNotes::getClipAt(tracktion::TimePosition time) {
    update();
    for (const auto& clip : clips_ | std::views::reverse)
        if (clip->getEditTimeRange().contains(time))
            return clip;
    return {};
}

/** Every note of the clips, after update(). */
template <typename Visit>
void TrackNotes::forEachNote(Visit&& visit) const {
    for (const auto& clip : clips_)
        for (auto* note : clip->getSequence().getNotes())
            visit(*clip, *note);
}

NoteEdits::SelectedNotes TrackNotes::getSelected() const {
    if (selection_ != nullptr && selectionManager_.isSelected(selection_.get()))
        return NoteEdits::SelectedNotes(*selection_);
    return {};
}

/** Makes `notes`, found in the clips just now, the selected ones. */
void TrackNotes::select(const juce::Array<tracktion::MidiNote*>& notes) {
    if (selection_ != nullptr)
        selection_->setSelected(selectionManager_, notes, false);
}

//==============================================================================
/** Notes */

/** The rows, each selected one as `changeSelected` leaves its key, its velocity and its beats. */
template <typename Change>
std::vector<TrackNotes::Note> TrackNotes::makeNotes(Change&& changeSelected) {
    update();
    const auto selected = getSelected();
    std::vector<Note> notes;
    forEachNote([&](tracktion::MidiClip& clip, tracktion::MidiNote& note) {
        Note row {&clip, note.state, note.getNoteNumber(), note.getVelocity(),
                  InstrumentPalette::getInstrument(clip, note), getProjectBeats(clip, note), {}, selected.contains(note)};
        if (row.selected)
            changeSelected(row);
        row.time = getSoundingTime(clip, row.beats);
        if (! row.time.isEmpty())
            notes.push_back(std::move(row));
    });
    return notes;
}

std::vector<TrackNotes::Note> TrackNotes::getNotes() {
    return makeNotes([](Note&) {});
}

std::vector<TrackNotes::Note> TrackNotes::getNotesMovedBy(NoteEdits::NoteMove wanted) {
    const auto move = NoteEdits::limitMove(getClips(), getSelectedNotes(), wanted);
    return makeNotes([&](Note& row) {
        row.beats = row.beats + move.beats;
        row.key += move.keys;
    });
}

std::vector<TrackNotes::Note> TrackNotes::getNotesCopiedBy(NoteEdits::NoteMove wanted) {
    auto notes = getNotes();
    if (! isChange(NoteEdits::limitMove(getClips(), getSelectedNotes(), wanted)))
        return notes;
    for (auto& row : notes)
        row.selected = false;
    for (auto& row : getNotesMovedBy(wanted))
        if (row.selected)
            notes.push_back(std::move(row));
    return notes;
}

std::vector<TrackNotes::Note> TrackNotes::getNotesResizedBy(tracktion::BeatDuration wanted,
                                                            tracktion::BeatDuration shortest,
                                                            NoteEdits::NoteEdge edge) {
    const auto change = NoteEdits::limitResize(getClips(), getSelectedNotes(), wanted, shortest, edge);
    return makeNotes([&](Note& row) {
        row.beats = edge == NoteEdits::NoteEdge::start
                        ? tracktion::BeatRange(row.beats.getStart() + change, row.beats.getLength() - change)
                        : tracktion::BeatRange(row.beats.getStart(), row.beats.getLength() + change);
    });
}

std::vector<TrackNotes::Note> TrackNotes::getNotesWithVelocityChangedBy(int change) {
    return makeNotes([&](Note& row) { row.velocity = NoteEdits::changedVelocity(row.velocity, change); });
}

std::vector<juce::ValueTree> TrackNotes::getSelectedNotes() {
    update();
    return getSelected().findIn(clips_);
}

//==============================================================================
/** Edits, each an undo step */

juce::ValueTree TrackNotes::addNote(tracktion::MidiClip& clip, int key, tracktion::BeatPosition start,
                                    tracktion::BeatDuration length, int velocity, int instrument) {
    if (! NoteEdits::canAddNote(clip, start, length))
        return {};
    auto& undo = track_->edit.getUndoManager();
    undo.beginNewTransaction("Add Note");
    const auto added = NoteEdits::addNote(clip, key, start, length, velocity, undo);
    NoteEdits::setInstruments({&clip}, {added}, instrument, undo);
    selectOnly(added);
    return added;
}

void TrackNotes::moveSelectedNotes(NoteEdits::NoteMove wanted) {
    const auto clips = getClips();
    const auto selected = getSelectedNotes();
    const auto limited = NoteEdits::limitMove(clips, selected, wanted);
    if (! isChange(limited))
        return;
    auto& undo = track_->edit.getUndoManager();
    undo.beginNewTransaction("Move Notes");
    NoteEdits::moveNotes(clips, selected, wanted, undo);
}

void TrackNotes::addCopies(const juce::String& stepName, NoteEdits::NoteMove by) {
    const auto clips = getClips();
    const auto selected = getSelectedNotes();
    if (! NoteEdits::canCopyNotes(clips, selected, by))
        return;
    auto& undo = track_->edit.getUndoManager();
    undo.beginNewTransaction(stepName);
    selectOnlyThese(NoteEdits::copyNotes(clips, selected, by, undo));
}

void TrackNotes::copySelectedNotesBy(NoteEdits::NoteMove wanted) {
    // Copies that would lie on their notes are none
    if (const auto by = NoteEdits::limitMove(getClips(), getSelectedNotes(), wanted); isChange(by))
        addCopies("Copy Notes", by);
}

void TrackNotes::duplicateSelectedNotes(tracktion::BeatDuration later) {
    addCopies("Duplicate Notes", {later, 0});
}

void TrackNotes::copySelectedNotes() {
    // The notes may lie in several clips: they are placed in the project's beats, from the first one's start
    update();
    const auto selected = getSelected();
    std::optional<tracktion::BeatPosition> first;
    forEachNote([&](tracktion::MidiClip& clip, tracktion::MidiNote& note) {
        if (const auto start = getProjectBeats(clip, note).getStart(); selected.contains(note) && (! first || start < *first))
            first = start;
    });
    if (! first)
        return;
    auto copied = std::make_unique<tracktion::Clipboard::MIDIEvents>();
    forEachNote([&](tracktion::MidiClip& clip, tracktion::MidiNote& note) {
        if (! selected.contains(note))
            return;
        tracktion::MidiNote copy(note.state.createCopy());
        const auto start = getProjectBeats(clip, note).getStart();
        copy.setStartAndLength(tracktion::toPosition(start - *first), note.getLengthBeats(), nullptr);
        copy.setColour(InstrumentPalette::getInstrument(clip, note), nullptr);
        copied->notes.push_back(copy.state);
    });
    tracktion::Clipboard::getInstance()->setContent(std::move(copied));
}

void TrackNotes::cutSelectedNotes() {
    const auto selected = getSelectedNotes();
    if (selected.empty())
        return;
    copySelectedNotes();
    auto& undo = track_->edit.getUndoManager();
    undo.beginNewTransaction("Cut Notes");
    NoteEdits::deleteNotes(getClips(), selected, undo);
}

bool TrackNotes::canPasteNotes(const tracktion::MidiClip& clip, tracktion::BeatPosition start) const {
    return NoteEdits::canPasteNotes(clip, getNotesOnClipboard(), start);
}

void TrackNotes::pasteNotes(tracktion::MidiClip& clip, tracktion::BeatPosition start) {
    if (! canPasteNotes(clip, start))
        return;
    auto& undo = track_->edit.getUndoManager();
    undo.beginNewTransaction("Paste Notes");
    selectOnlyThese(NoteEdits::pasteNotes(clip, getNotesOnClipboard(), start, undo));
}

void TrackNotes::resizeSelectedNotes(tracktion::BeatDuration wanted, tracktion::BeatDuration shortest,
                                     NoteEdits::NoteEdge edge) {
    const auto clips = getClips();
    const auto selected = getSelectedNotes();
    if (! isChange(NoteEdits::limitResize(clips, selected, wanted, shortest, edge)))
        return;
    auto& undo = track_->edit.getUndoManager();
    undo.beginNewTransaction("Resize Notes");
    NoteEdits::resizeNotes(clips, selected, wanted, shortest, undo, edge);
}

void TrackNotes::changeSelectedVelocities(int change) {
    const auto clips = getClips();
    const auto selected = getSelectedNotes();
    if (! NoteEdits::canChangeVelocities(clips, selected, change))
        return;
    auto& undo = track_->edit.getUndoManager();
    undo.beginNewTransaction("Change Velocity");
    NoteEdits::changeVelocities(clips, selected, change, undo);
}

void TrackNotes::setSelectedInstruments(int slot) {
    const auto clips = getClips();
    const auto selected = getSelectedNotes();
    if (! NoteEdits::canSetInstruments(clips, selected, slot))
        return;
    auto& undo = track_->edit.getUndoManager();
    undo.beginNewTransaction("Set Instrument");
    NoteEdits::setInstruments(clips, selected, slot, undo);
}

//==============================================================================
/** Selecting */

void TrackNotes::selectOnly(const juce::ValueTree& state) {
    update();
    forEachNote([&](tracktion::MidiClip&, tracktion::MidiNote& note) {
        if (note.state == state)
            select({&note});
    });
}

/** Selects the notes that have one of these trees, and no others. */
void TrackNotes::selectOnlyThese(const std::vector<juce::ValueTree>& states) {
    update();
    juce::Array<tracktion::MidiNote*> notes;
    forEachNote([&](tracktion::MidiClip&, tracktion::MidiNote& note) {
        if (std::ranges::find(states, note.state) != states.end())
            notes.add(&note);
    });
    select(notes);
}

void TrackNotes::toggle(const juce::ValueTree& state) {
    update();
    const auto selected = getSelected();
    juce::Array<tracktion::MidiNote*> notes;
    bool isNote = false;
    forEachNote([&](tracktion::MidiClip&, tracktion::MidiNote& note) {
        const bool toggled = note.state == state;
        isNote = isNote || toggled;
        if (selected.contains(note) != toggled)
            notes.add(&note);
    });
    if (isNote)
        select(notes);
}

void TrackNotes::selectInRect(tracktion::TimeRange time, int lowestKey, int highestKey, bool addToSelected) {
    update();
    // Those selected already are found among the clips' notes again, as toggle() finds them: the selection
    // is given whole, and none of its own pointers is kept
    const auto selected = addToSelected ? getSelected() : NoteEdits::SelectedNotes();
    juce::Array<tracktion::MidiNote*> notes;
    forEachNote([&](tracktion::MidiClip& clip, tracktion::MidiNote& note) {
        const auto sounding = getSoundingTime(clip, getProjectBeats(clip, note));
        if (isInRect(sounding, note.getNoteNumber(), time, lowestKey, highestKey)
            || selected.contains(note))
            notes.add(&note);
    });
    select(notes);
}

std::vector<TrackNotes::Note> TrackNotes::getNotesSelectedInRect(tracktion::TimeRange time, int lowestKey,
                                                                 int highestKey, bool addToSelected) {
    auto notes = getNotes();
    for (auto& row : notes)
        row.selected = (addToSelected && row.selected) || isInRect(row.time, row.key, time, lowestKey, highestKey);
    return notes;
}

void TrackNotes::deselectAll() {
    if (selection_ != nullptr)
        selection_->deselect();
}

//==============================================================================
/** What the track's tree tells */

bool TrackNotes::isInMidiClip(juce::ValueTree tree) const {
    while (tree.isValid() && tree.getParent() != trackState_)
        tree = tree.getParent();
    return tree.hasType(tracktion::IDs::MIDICLIP);
}

void TrackNotes::childrenChanged(const juce::ValueTree& parent, const juce::ValueTree& child) {
    const bool isClip = parent == trackState_ && child.hasType(tracktion::IDs::MIDICLIP);
    const bool inClip = isInMidiClip(parent);
    // The selection goes now, and not when it is next used: its clips are not the track's any more, and one
    // that left frees its notes unheard. A sequence taken from a clip on the track would take its notes with
    // it too. The clips stay held until the next use, as other listeners may yet read them
    if (isClip || (inClip && child.hasType(tracktion::IDs::SEQUENCE)))
        selection_.reset();
    if (isClip || inClip)
        triggerAsyncUpdate();
}

void TrackNotes::valueTreeChildAdded(juce::ValueTree& parent, juce::ValueTree& child) {
    childrenChanged(parent, child);
}

void TrackNotes::valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int) {
    childrenChanged(parent, child);
}

void TrackNotes::valueTreeChildOrderChanged(juce::ValueTree& parent, int, int newIndex) {
    // The engine sorts a track's children some time after one is added: clips by their starts, before the devices
    const bool movedClip = parent == trackState_ && parent.getChild(newIndex).hasType(tracktion::IDs::MIDICLIP);
    if (movedClip || isInMidiClip(parent))
        triggerAsyncUpdate();
}

void TrackNotes::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier&) {
    // Of a clip's own properties too. The engine sends one for each MIDI clip when a tempo or a time signature
    // changed, which moves the rows in time
    if (isInMidiClip(tree))
        triggerAsyncUpdate();
}

void TrackNotes::valueTreeParentChanged(juce::ValueTree& tree) {
    if (tree == trackState_) {
        selection_.reset();
        triggerAsyncUpdate();
    }
}

void TrackNotes::changeListenerCallback(juce::ChangeBroadcaster*) {
    handleAsyncUpdate();
}

void TrackNotes::handleAsyncUpdate() {
    update();
    if (onChange != nullptr)
        onChange();
}

}  // namespace MoTool
