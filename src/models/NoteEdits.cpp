#include "NoteEdits.h"

#include <algorithm>
#include <cmath>

namespace MoTool::NoteEdits {

namespace {

using Notes = std::vector<tracktion::MidiNote*>;

/** The clip's notes among `notes`, each once: a call's group. The pointers are for the call alone. */
Notes findNotes(const tracktion::MidiClip& clip, const std::vector<juce::ValueTree>& notes) {
    auto& sequence = clip.getSequence();
    Notes found;
    found.reserve(notes.size());
    for (const auto& state : notes)
        if (state.getParent() == sequence.state)  // another clip's note costs no search
            if (auto* note = sequence.getNoteFor(state))
                found.push_back(note);
    std::ranges::sort(found);
    const auto repeated = std::ranges::unique(found);
    found.erase(repeated.begin(), repeated.end());
    return found;
}

/** Where the clip starts and ends, in its own beats: its content starts at beat 0, at the clip's start or,
    by its offset, before it. */
tracktion::BeatRange getClipBeats(const tracktion::MidiClip& clip) {
    const auto position = clip.getPosition();
    return {clip.getContentBeatAtTime(position.getStart()), clip.getContentBeatAtTime(position.getEnd())};
}

/** A delta that is no number moves nothing. */
tracktion::BeatDuration finite(tracktion::BeatDuration beats) {
    return std::isfinite(beats.inBeats()) ? beats : tracktion::BeatDuration();
}

NoteMove limitGroupMove(const tracktion::MidiClip& clip, const Notes& group, NoteMove wanted) {
    if (group.empty())
        return wanted;
    if (! canPlaceNotes(clip))
        return {};

    using Note = tracktion::MidiNote;
    const auto earliest = std::ranges::min(group, {}, &Note::getStartBeat)->getStartBeat();
    const auto latest = std::ranges::max(group, {}, &Note::getEndBeat)->getEndBeat();
    const int lowest = std::ranges::min(group, {}, &Note::getNoteNumber)->getNoteNumber();
    const int highest = std::ranges::max(group, {}, &Note::getNoteNumber)->getNoteNumber();

    // Zero is always in reach: a group that is outside the clip already goes no further out
    const auto inClip = getClipBeats(clip);
    const auto earlier = std::min(tracktion::BeatDuration(), inClip.getStart() - earliest);
    const auto later = std::max(tracktion::BeatDuration(), inClip.getEnd() - latest);
    return {std::clamp(finite(wanted.beats), earlier, later), jlimit(-lowest, 127 - highest, wanted.keys)};
}

tracktion::BeatDuration limitGroupResize(const tracktion::MidiClip& clip, const Notes& group,
                                         tracktion::BeatDuration wanted, tracktion::BeatDuration shortest) {
    if (group.empty())
        return wanted;
    if (! canPlaceNotes(clip))
        return {};

    using Note = tracktion::MidiNote;
    const auto shortestNow = std::ranges::min(group, {}, &Note::getLengthBeats)->getLengthBeats();
    const auto latest = std::ranges::max(group, {}, &Note::getEndBeat)->getEndBeat();

    const auto shorter = std::min(tracktion::BeatDuration(), std::max(finite(shortest), shortestNote) - shortestNow);
    const auto longer = std::max(tracktion::BeatDuration(), getClipBeats(clip).getEnd() - latest);
    return std::clamp(finite(wanted), shorter, longer);
}

}  // namespace

bool canPlaceNotes(const tracktion::MidiClip& clip) {
    return ! clip.isLooping();
}

juce::ValueTree addNote(tracktion::MidiClip& clip, int key, tracktion::BeatPosition start,
                        tracktion::BeatDuration length, int velocity, juce::UndoManager& undoManager) {
    if (! canPlaceNotes(clip) || ! std::isfinite(start.inBeats()) || ! std::isfinite(length.inBeats()))
        return {};
    // What is before the clip's start and past its end is cut off; a note inside keeps its length to the bit
    const auto inClip = getClipBeats(clip);
    const auto before = std::max(tracktion::BeatDuration(), inClip.getStart() - start);
    const auto past = std::max(tracktion::BeatDuration(), start + length - inClip.getEnd());
    const auto inside = length - before - past;
    if (inside < shortestNote)
        return {};
    // Colour 0: the instrument's own patch, until a note names a slot of the palette
    if (auto* note = clip.getSequence().addNote(jlimit(0, 127, key), start + before, inside, jlimit(1, 127, velocity),
                                                0, &undoManager))
        return note->state;
    return {};
}

NoteMove limitMove(const tracktion::MidiClip& clip, const std::vector<juce::ValueTree>& notes, NoteMove wanted) {
    return limitGroupMove(clip, findNotes(clip, notes), wanted);
}

NoteMove moveNotes(tracktion::MidiClip& clip, const std::vector<juce::ValueTree>& notes, NoteMove wanted,
                   juce::UndoManager& undoManager) {
    const auto group = findNotes(clip, notes);
    const auto move = limitGroupMove(clip, group, wanted);
    // Starts and keys do not add or remove a note: the pointers hold through the writes
    for (auto* note : group) {
        note->setStartAndLength(note->getStartBeat() + move.beats, note->getLengthBeats(), &undoManager);
        note->setNoteNumber(note->getNoteNumber() + move.keys, &undoManager);
    }
    return move;
}

tracktion::BeatDuration limitResize(const tracktion::MidiClip& clip, const std::vector<juce::ValueTree>& notes,
                                    tracktion::BeatDuration wanted, tracktion::BeatDuration shortest) {
    return limitGroupResize(clip, findNotes(clip, notes), wanted, shortest);
}

tracktion::BeatDuration resizeNotes(tracktion::MidiClip& clip, const std::vector<juce::ValueTree>& notes,
                                    tracktion::BeatDuration wanted, tracktion::BeatDuration shortest,
                                    juce::UndoManager& undoManager) {
    const auto group = findNotes(clip, notes);
    const auto change = limitGroupResize(clip, group, wanted, shortest);
    for (auto* note : group)
        note->setStartAndLength(note->getStartBeat(), note->getLengthBeats() + change, &undoManager);
    return change;
}

int deleteNotes(tracktion::MidiClip& clip, const std::vector<juce::ValueTree>& notes, juce::UndoManager& undoManager) {
    // By its tree, as MidiList::removeNote() does: a note's object goes with its tree, the list's order with it
    auto sequence = clip.getSequence().state;
    int removed = 0;
    for (const auto& state : notes)
        if (state.hasType(tracktion::IDs::NOTE) && state.getParent() == sequence) {
            sequence.removeChild(state, &undoManager);
            ++removed;
        }
    return removed;
}

}  // namespace MoTool::NoteEdits
