#include "TrackNotes.h"

#include <algorithm>

namespace MoTool {

namespace {

/** The part of a note inside its clip, in the project's time: what sounds of it, and what the editor shows.
    Of a looped clip's note, its first pass. */
tracktion::TimeRange getSoundingTime(const tracktion::MidiClip& clip, const tracktion::MidiNote& note) {
    return note.getEditTimeRange(clip).getIntersectionWith(clip.getEditTimeRange());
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

std::vector<tracktion::MidiClip::Ptr> TrackNotes::findClips() const {
    std::vector<tracktion::MidiClip::Ptr> found;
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

std::vector<tracktion::MidiClip::Ptr> TrackNotes::getClips() {
    update();
    return clips_;
}

/** Every note of the clips, after update(). */
template <typename Visit>
void TrackNotes::forEachNote(Visit&& visit) const {
    for (const auto& clip : clips_)
        for (auto* note : clip->getSequence().getNotes())
            visit(*clip, *note);
}

/** The selection's pointers, sorted to look one up. Not to be read: see the class. */
std::vector<const tracktion::MidiNote*> TrackNotes::getSelectedPointers() const {
    std::vector<const tracktion::MidiNote*> selected;
    if (selection_ != nullptr && selectionManager_.isSelected(selection_.get())) {
        const auto& notes = selection_->getSelectedNotes();
        selected.assign(notes.begin(), notes.end());
        std::ranges::sort(selected);
    }
    return selected;
}

/** Makes `notes`, found in the clips just now, the selected ones. */
void TrackNotes::select(const juce::Array<tracktion::MidiNote*>& notes) {
    if (selection_ != nullptr)
        selection_->setSelected(selectionManager_, notes, false);
}

//==============================================================================
/** Notes */

std::vector<TrackNotes::Note> TrackNotes::getNotes() {
    update();
    const auto selected = getSelectedPointers();
    std::vector<Note> notes;
    forEachNote([&](tracktion::MidiClip& clip, tracktion::MidiNote& note) {
        if (const auto time = getSoundingTime(clip, note); ! time.isEmpty())
            notes.push_back({&clip, note.state, note.getNoteNumber(), note.getVelocity(), time,
                             std::ranges::binary_search(selected, &note)});
    });
    return notes;
}

std::optional<TrackNotes::Note> TrackNotes::noteAt(tracktion::TimePosition time, int key) {
    const auto notes = getNotes();
    const auto found = std::find_if(notes.rbegin(), notes.rend(),
                                    [&](const Note& note) { return note.key == key && note.time.contains(time); });
    if (found == notes.rend())
        return std::nullopt;
    return *found;
}

std::vector<juce::ValueTree> TrackNotes::getSelectedNotes() {
    update();
    const auto selected = getSelectedPointers();
    std::vector<juce::ValueTree> notes;
    if (! selected.empty())
        forEachNote([&](tracktion::MidiClip&, tracktion::MidiNote& note) {
            if (std::ranges::binary_search(selected, &note))
                notes.push_back(note.state);
        });
    return notes;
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

void TrackNotes::toggle(const juce::ValueTree& state) {
    update();
    const auto selected = getSelectedPointers();
    juce::Array<tracktion::MidiNote*> notes;
    bool isNote = false;
    forEachNote([&](tracktion::MidiClip&, tracktion::MidiNote& note) {
        const bool toggled = note.state == state;
        isNote = isNote || toggled;
        if (std::ranges::binary_search(selected, &note) != toggled)
            notes.add(&note);
    });
    if (isNote)
        select(notes);
}

void TrackNotes::selectInRect(tracktion::TimeRange time, int lowestKey, int highestKey, bool addToSelection) {
    update();
    const auto selected = getSelectedPointers();
    juce::Array<tracktion::MidiNote*> notes;
    forEachNote([&](tracktion::MidiClip& clip, tracktion::MidiNote& note) {
        const auto sounding = getSoundingTime(clip, note);
        const bool inRect = ! sounding.isEmpty() && sounding.intersects(time)
                            && note.getNoteNumber() >= lowestKey && note.getNoteNumber() <= highestKey;
        if (inRect || (addToSelection && std::ranges::binary_search(selected, &note)))
            notes.add(&note);
    });
    select(notes);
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
    // The selection goes now, and not when it is next used: its clips are not the track's any more, or a
    // sequence took its notes with it. The clips stay held until then, as other listeners may yet read them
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
