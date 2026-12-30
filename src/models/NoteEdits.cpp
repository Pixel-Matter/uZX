#include "NoteEdits.h"

#include "GroupLimit.h"
#include "InstrumentPalette.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>

namespace MoTool::NoteEdits {

namespace {

/** The notes of one clip in a call's group. The pointers are for the call alone. */
struct ClipNotes
{
    tracktion::MidiClip* clip = nullptr;
    std::vector<tracktion::MidiNote*> notes;
};

using Group = std::vector<ClipNotes>;

/** A call's group, clip by clip: the notes of `clips` among `notes`, each once, and no clip without one. */
Group findGroup(const Clips& clips, const std::vector<juce::ValueTree>& notes) {
    Group group;
    std::vector<const tracktion::MidiClip*> seen;
    for (const auto& clip : clips) {
        if (clip == nullptr || ! clip->hasValidSequence() || std::ranges::find(seen, clip.get()) != seen.end())
            continue;
        seen.push_back(clip.get());

        auto& sequence = clip->getSequence();
        ClipNotes found {clip.get(), {}};
        for (const auto& state : notes)
            if (state.getParent() == sequence.state)  // another clip's note costs no search
                if (auto* note = sequence.getNoteFor(state))
                    found.notes.push_back(note);
        if (found.notes.empty())
            continue;
        std::ranges::sort(found.notes);
        const auto repeated = std::ranges::unique(found.notes);
        found.notes.erase(repeated.begin(), repeated.end());
        group.push_back(std::move(found));
    }
    return group;
}

/** Where the clip starts and ends, in its own beats: its content starts at beat 0, at the clip's start or,
    by its offset, before it. */
tracktion::BeatRange getClipBeats(const tracktion::MidiClip& clip) {
    const auto position = clip.getPosition();
    return {clip.getContentBeatAtTime(position.getStart()), clip.getContentBeatAtTime(position.getEnd())};
}

/** A length that is no number is none. */
tracktion::BeatDuration finite(tracktion::BeatDuration beats) {
    return std::isfinite(beats.inBeats()) ? beats : tracktion::BeatDuration();
}

juce::Range<double> inBeats(tracktion::BeatRange range) {
    return {range.getStart().inBeats(), range.getEnd().inBeats()};
}

/** The part of a delta in beats that the members can take (limitGroupDelta). One below smallestChange is
    none. The room of a group moved to its clip's end is such a one: the end less the note's end, added to
    its start, may leave the note a rounding short of the end. */
tracktion::BeatDuration limitBeats(const std::vector<GroupMember>& members, tracktion::BeatDuration wanted) {
    return tracktion::BeatDuration::fromBeats(limitGroupDelta(members, wanted.inBeats(), smallestChange.inBeats()));
}

NoteMove limitGroupMove(const Group& group, NoteMove wanted) {
    using Note = tracktion::MidiNote;
    // A member for each clip, on each axis: what its notes of the group span, in the clip and on the keys
    std::vector<GroupMember> beats, keys;
    for (const auto& [clip, notes] : group) {
        if (! canPlaceNotes(*clip))
            return {};
        const auto earliest = std::ranges::min(notes, {}, &Note::getStartBeat)->getStartBeat();
        const auto latest = std::ranges::max(notes, {}, &Note::getEndBeat)->getEndBeat();
        const int lowest = std::ranges::min(notes, {}, &Note::getNoteNumber)->getNoteNumber();
        const int highest = std::ranges::max(notes, {}, &Note::getNoteNumber)->getNoteNumber();
        beats.push_back({inBeats({earliest, latest}), inBeats(getClipBeats(*clip))});
        keys.push_back({{static_cast<double>(lowest), static_cast<double>(highest)},
                        {static_cast<double>(lowestKey), static_cast<double>(highestKey)}});
    }
    // Keys are whole, and a double holds them: the smallest change of one is a key
    const double keysMoved = limitGroupDelta(keys, static_cast<double>(wanted.keys), 1.0);
    return {limitBeats(beats, wanted.beats), roundToInt(keysMoved)};
}

tracktion::BeatDuration limitGroupResize(const Group& group, tracktion::BeatDuration wanted,
                                         tracktion::BeatDuration shortest, NoteEdge edge) {
    using Note = tracktion::MidiNote;
    const double endless = std::numeric_limits<double>::infinity();
    const double shortestLeft = std::max(finite(shortest), shortestNote).inBeats();
    // Two members for each clip, as a change of length moves two things: the notes' lengths, which stay
    // `shortestLeft` or more, and the edges, which stay in the clip. A start that goes later takes from the
    // length: that one is counted down
    std::vector<GroupMember> members;
    for (const auto& [clip, notes] : group) {
        if (! canPlaceNotes(*clip))
            return {};
        const double shortestNow = std::ranges::min(notes, {}, &Note::getLengthBeats)->getLengthBeats().inBeats();
        if (edge == NoteEdge::start) {
            const double earliest = std::ranges::min(notes, {}, &Note::getStartBeat)->getStartBeat().inBeats();
            members.push_back({{-shortestNow, -shortestNow}, {-endless, -shortestLeft}});
            members.push_back({{earliest, earliest}, {getClipBeats(*clip).getStart().inBeats(), endless}});
        } else {
            const double latest = std::ranges::max(notes, {}, &Note::getEndBeat)->getEndBeat().inBeats();
            members.push_back({{shortestNow, shortestNow}, {shortestLeft, endless}});
            members.push_back({{latest, latest}, {-endless, getClipBeats(*clip).getEnd().inBeats()}});
        }
    }
    return limitBeats(members, wanted);
}

/** What addNote() adds of a note. */
struct PartInClip
{
    tracktion::BeatPosition start;
    tracktion::BeatDuration length;
};

/** The part of a note from `start` for `length` that is inside the clip, in the clip's beats. None where
    addNote() adds no note. */
std::optional<PartInClip> getPartInClip(const tracktion::MidiClip& clip, tracktion::BeatPosition start,
                                        tracktion::BeatDuration length) {
    if (! canPlaceNotes(clip) || ! std::isfinite(start.inBeats()) || ! std::isfinite(length.inBeats()))
        return std::nullopt;
    // What is before the clip's start and past its end is cut off; a note inside keeps its length to the bit
    const auto inClip = getClipBeats(clip);
    const auto before = std::max(tracktion::BeatDuration(), inClip.getStart() - start);
    const auto past = std::max(tracktion::BeatDuration(), start + length - inClip.getEnd());
    const auto inside = length - before - past;
    if (inside < shortestNote)
        return std::nullopt;
    return PartInClip {start + before, inside};
}

/** Adds a copy of a note to the clip, from `start` and on `key`: the part of it inside the clip. No tree where
    getPartInClip() finds none. */
juce::ValueTree addCopy(tracktion::MidiClip& clip, const juce::ValueTree& note, tracktion::BeatPosition start,
                        int key, juce::UndoManager& undoManager) {
    tracktion::MidiNote copy(note.createCopy());
    const auto inside = getPartInClip(clip, start, copy.getLengthBeats());
    if (! inside)
        return {};
    copy.setStartAndLength(inside->start, inside->length, nullptr);
    copy.setNoteNumber(jlimit(lowestKey, highestKey, key), nullptr);
    if (auto* added = clip.getSequence().addNote(copy, &undoManager))
        return added->state;
    return {};
}

/** Where a note stands that is in no clip, when beat 0 of it is `start`. */
tracktion::BeatPosition getPastedStart(const tracktion::MidiNote& note, tracktion::BeatPosition start) {
    return start + tracktion::toDuration(note.getStartBeat());
}

}  // namespace

SelectedNotes::SelectedNotes(const tracktion::SelectedMidiEvents& selection)
    : sorted_(selection.getSelectedNotes().begin(), selection.getSelectedNotes().end()) {
    std::ranges::sort(sorted_);
}

bool SelectedNotes::contains(const tracktion::MidiNote& note) const {
    return std::ranges::binary_search(sorted_, &note);
}

std::vector<juce::ValueTree> SelectedNotes::findIn(const Clips& clips) const {
    std::vector<juce::ValueTree> found;
    if (sorted_.empty())
        return found;
    for (const auto& clip : clips)
        if (clip != nullptr && clip->hasValidSequence())
            for (const auto* note : clip->getSequence().getNotes())
                if (contains(*note))
                    found.push_back(note->state);
    return found;
}

bool canPlaceNotes(const tracktion::MidiClip& clip) {
    return ! clip.isLooping();
}

juce::ValueTree addNote(tracktion::MidiClip& clip, int key, tracktion::BeatPosition start,
                        tracktion::BeatDuration length, int velocity, juce::UndoManager& undoManager) {
    const auto inside = getPartInClip(clip, start, length);
    if (! inside)
        return {};
    // Colour 0: the instrument's own patch, until a note names a slot of the palette
    key = jlimit(lowestKey, highestKey, key);
    velocity = jlimit(lowestVelocity, highestVelocity, velocity);
    if (auto* note = clip.getSequence().addNote(key, inside->start, inside->length, velocity, 0, &undoManager))
        return note->state;
    return {};
}

bool canAddNote(const tracktion::MidiClip& clip, tracktion::BeatPosition start, tracktion::BeatDuration length) {
    return getPartInClip(clip, start, length).has_value();
}

NoteMove limitMove(const Clips& clips, const std::vector<juce::ValueTree>& notes, NoteMove wanted) {
    return limitGroupMove(findGroup(clips, notes), wanted);
}

NoteMove moveNotes(const Clips& clips, const std::vector<juce::ValueTree>& notes, NoteMove wanted,
                   juce::UndoManager& undoManager) {
    const auto group = findGroup(clips, notes);
    const auto move = limitGroupMove(group, wanted);
    // Starts and keys do not add or remove a note: the pointers hold through the writes
    for (const auto& found : group)
        for (auto* note : found.notes) {
            note->setStartAndLength(note->getStartBeat() + move.beats, note->getLengthBeats(), &undoManager);
            note->setNoteNumber(note->getNoteNumber() + move.keys, &undoManager);
        }
    return move;
}

std::vector<juce::ValueTree> copyNotes(const Clips& clips, const std::vector<juce::ValueTree>& notes, NoteMove by,
                                       juce::UndoManager& undoManager) {
    // A note that is added moves no other in memory: the pointers hold through the writes
    std::vector<juce::ValueTree> added;
    for (const auto& found : findGroup(clips, notes))
        for (const auto* note : found.notes)
            if (const auto copy = addCopy(*found.clip, note->state, note->getStartBeat() + by.beats,
                                          note->getNoteNumber() + by.keys, undoManager);
                copy.isValid())
                added.push_back(copy);
    return added;
}

bool canCopyNotes(const Clips& clips, const std::vector<juce::ValueTree>& notes, NoteMove by) {
    for (const auto& found : findGroup(clips, notes))
        for (const auto* note : found.notes)
            if (canAddNote(*found.clip, note->getStartBeat() + by.beats, note->getLengthBeats()))
                return true;
    return false;
}

std::vector<juce::ValueTree> pasteNotes(tracktion::MidiClip& clip, const std::vector<juce::ValueTree>& notes,
                                        tracktion::BeatPosition start, juce::UndoManager& undoManager) {
    std::vector<juce::ValueTree> added;
    for (const auto& state : notes) {
        const tracktion::MidiNote note(state);
        const auto copy = addCopy(clip, state, getPastedStart(note, start), note.getNoteNumber(), undoManager);
        auto* inClip = copy.isValid() ? clip.getSequence().getNoteFor(copy) : nullptr;
        if (inClip == nullptr)
            continue;
        const int slot = note.getColour();
        InstrumentPalette::setInstrument(clip, *inClip,
                                         InstrumentPalette::find(clip.edit, slot).isValid() ? slot : InstrumentPalette::ownSlot,
                                         undoManager);
        added.push_back(copy);
    }
    return added;
}

bool canPasteNotes(const tracktion::MidiClip& clip, const std::vector<juce::ValueTree>& notes,
                   tracktion::BeatPosition start) {
    return std::ranges::any_of(notes, [&](const juce::ValueTree& state) {
        const tracktion::MidiNote note(state);
        return canAddNote(clip, getPastedStart(note, start), note.getLengthBeats());
    });
}

tracktion::BeatDuration limitResize(const Clips& clips, const std::vector<juce::ValueTree>& notes,
                                    tracktion::BeatDuration wanted, tracktion::BeatDuration shortest,
                                    NoteEdge edge) {
    return limitGroupResize(findGroup(clips, notes), wanted, shortest, edge);
}

tracktion::BeatDuration resizeNotes(const Clips& clips, const std::vector<juce::ValueTree>& notes,
                                    tracktion::BeatDuration wanted, tracktion::BeatDuration shortest,
                                    juce::UndoManager& undoManager, NoteEdge edge) {
    const auto group = findGroup(clips, notes);
    const auto change = limitGroupResize(group, wanted, shortest, edge);
    const auto later = edge == NoteEdge::start ? change : tracktion::BeatDuration();
    const auto longer = edge == NoteEdge::start ? -change : change;
    for (const auto& found : group)
        for (auto* note : found.notes)
            note->setStartAndLength(note->getStartBeat() + later, note->getLengthBeats() + longer, &undoManager);
    return change;
}

int changedVelocity(int velocity, int change) {
    // Summed in 64 bits, where any two ints have a sum
    const auto wanted = static_cast<juce::int64>(velocity) + change;
    const auto limited = static_cast<int>(jlimit<juce::int64>(lowestVelocity, highestVelocity, wanted));
    // The way the change goes and never against it: a velocity outside the limits is not fetched in by a
    // change that leads away from them, nor by none
    if (change > 0)
        return std::max(velocity, limited);
    if (change < 0)
        return std::min(velocity, limited);
    return velocity;
}

bool canChangeVelocities(const Clips& clips, const std::vector<juce::ValueTree>& notes, int change) {
    for (const auto& found : findGroup(clips, notes))
        for (const auto* note : found.notes)
            if (changedVelocity(note->getVelocity(), change) != note->getVelocity())
                return true;
    return false;
}

int changeVelocities(const Clips& clips, const std::vector<juce::ValueTree>& notes, int change,
                     juce::UndoManager& undoManager) {
    // A velocity does not add, remove or reorder a note: the pointers hold through the writes
    int written = 0;
    for (const auto& found : findGroup(clips, notes))
        for (auto* note : found.notes)
            if (const int velocity = changedVelocity(note->getVelocity(), change); velocity != note->getVelocity()) {
                note->setVelocity(velocity, &undoManager);
                ++written;
            }
    return written;
}

bool canSetInstruments(const Clips& clips, const std::vector<juce::ValueTree>& notes, int slot) {
    for (const auto& found : findGroup(clips, notes))
        for (const auto* note : found.notes)
            if (InstrumentPalette::getInstrument(*found.clip, *note) != slot)
                return true;
    return false;
}

void setInstruments(const Clips& clips, const std::vector<juce::ValueTree>& notes, int slot,
                    juce::UndoManager& undoManager) {
    for (const auto& found : findGroup(clips, notes))
        for (auto* note : found.notes)
            InstrumentPalette::setInstrument(*found.clip, *note, slot, undoManager);
}

int deleteNotes(const Clips& clips, const std::vector<juce::ValueTree>& notes, juce::UndoManager& undoManager) {
    // By its tree, as MidiList::removeNote() does: a note's object goes with its tree, the list's order with it
    std::vector<juce::ValueTree> sequences;
    for (const auto& clip : clips)
        if (clip != nullptr && clip->hasValidSequence())
            sequences.push_back(clip->getSequence().state);

    int removed = 0;
    for (const auto& state : notes) {
        auto sequence = state.getParent();  // none any more for a note's second mention
        if (state.hasType(tracktion::IDs::NOTE) && std::ranges::find(sequences, sequence) != sequences.end()) {
            sequence.removeChild(state, &undoManager);
            ++removed;
        }
    }
    return removed;
}

}  // namespace MoTool::NoteEdits
