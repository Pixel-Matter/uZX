#include "NoteEdits.h"

#include <algorithm>
#include <cmath>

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

/** A delta that is no number moves nothing. */
tracktion::BeatDuration finite(tracktion::BeatDuration beats) {
    return std::isfinite(beats.inBeats()) ? beats : tracktion::BeatDuration();
}

/** Nor does one too small to count. The room of a group moved to its clip's end is such a one: the end
    less the note's end, added to its start, may leave the note a rounding short of the end. */
tracktion::BeatDuration orNone(tracktion::BeatDuration beats) {
    return std::abs(beats.inBeats()) < smallestChange.inBeats() ? tracktion::BeatDuration() : beats;
}

NoteMove limitGroupMove(const Group& group, NoteMove wanted) {
    if (group.empty())
        return {};

    using Note = tracktion::MidiNote;
    NoteMove move {finite(wanted.beats), wanted.keys};
    for (const auto& [clip, notes] : group) {
        if (! canPlaceNotes(*clip))
            return {};
        const auto earliest = std::ranges::min(notes, {}, &Note::getStartBeat)->getStartBeat();
        const auto latest = std::ranges::max(notes, {}, &Note::getEndBeat)->getEndBeat();
        const int lowest = std::ranges::min(notes, {}, &Note::getNoteNumber)->getNoteNumber();
        const int highest = std::ranges::max(notes, {}, &Note::getNoteNumber)->getNoteNumber();

        // Zero is always in reach, so each clip can only cut what the ones before it left. Notes that are
        // outside their clip already go no further out
        const auto inClip = getClipBeats(*clip);
        const auto earlier = std::min(tracktion::BeatDuration(), inClip.getStart() - earliest);
        const auto later = std::max(tracktion::BeatDuration(), inClip.getEnd() - latest);
        move = {std::clamp(move.beats, earlier, later), jlimit(lowestKey - lowest, highestKey - highest, move.keys)};
    }
    return {orNone(move.beats), move.keys};
}

tracktion::BeatDuration limitGroupResize(const Group& group, tracktion::BeatDuration wanted,
                                         tracktion::BeatDuration shortest) {
    if (group.empty())
        return {};

    using Note = tracktion::MidiNote;
    const auto shortestLeft = std::max(finite(shortest), shortestNote);
    auto change = finite(wanted);
    for (const auto& [clip, notes] : group) {
        if (! canPlaceNotes(*clip))
            return {};
        const auto shortestNow = std::ranges::min(notes, {}, &Note::getLengthBeats)->getLengthBeats();
        const auto latest = std::ranges::max(notes, {}, &Note::getEndBeat)->getEndBeat();

        const auto shorter = std::min(tracktion::BeatDuration(), shortestLeft - shortestNow);
        const auto longer = std::max(tracktion::BeatDuration(), getClipBeats(*clip).getEnd() - latest);
        change = std::clamp(change, shorter, longer);
    }
    return orNone(change);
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
    key = jlimit(lowestKey, highestKey, key);
    velocity = jlimit(lowestVelocity, highestVelocity, velocity);
    if (auto* note = clip.getSequence().addNote(key, start + before, inside, velocity, 0, &undoManager))
        return note->state;
    return {};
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

tracktion::BeatDuration limitResize(const Clips& clips, const std::vector<juce::ValueTree>& notes,
                                    tracktion::BeatDuration wanted, tracktion::BeatDuration shortest) {
    return limitGroupResize(findGroup(clips, notes), wanted, shortest);
}

tracktion::BeatDuration resizeNotes(const Clips& clips, const std::vector<juce::ValueTree>& notes,
                                    tracktion::BeatDuration wanted, tracktion::BeatDuration shortest,
                                    juce::UndoManager& undoManager) {
    const auto group = findGroup(clips, notes);
    const auto change = limitGroupResize(group, wanted, shortest);
    for (const auto& found : group)
        for (auto* note : found.notes)
            note->setStartAndLength(note->getStartBeat(), note->getLengthBeats() + change, &undoManager);
    return change;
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
