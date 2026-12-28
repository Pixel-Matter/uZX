#include "EndEditedNotes.h"

#include "../models/Ids.h"

#include <algorithm>
#include <utility>

namespace MoTool {

namespace {

/** The MIDI clip whose sequence holds a tree, or is it: a note, a point of its bend, the sequence itself.
    Invalid for any other tree, a clip's own among them. A PSG clip has a type of its own, and is none. */
juce::ValueTree findMidiClipOfSequence(juce::ValueTree tree) {
    while (tree.isValid() && ! tree.hasType(tracktion::IDs::SEQUENCE))
        tree = tree.getParent();
    const auto clip = tree.getParent();
    return clip.hasType(tracktion::IDs::MIDICLIP) ? clip : juce::ValueTree();
}

/** The MIDI channels a clip plays its notes on: its own, or in MPE mode the member channels of the lower
    zone, 2 to 16, which the engine hands its notes in turn. */
juce::Range<int> getNoteChannels(const tracktion::MidiClip& clip) {
    if (clip.getMPEMode())
        return {2, 17};
    const int channel = clip.getMidiChannel().getChannelNumber();
    return {channel, channel + 1};
}

}  // namespace

EndEditedNotes::EndEditedNotes(tracktion::Edit& edit) : edit_(edit) {
    edit_.state.addListener(this);
}

EndEditedNotes::~EndEditedNotes() {
    cancelPendingUpdate();
    edit_.state.removeListener(this);
}

void EndEditedNotes::sequenceChanged(const juce::ValueTree& changed) {
    // Stopped, nothing of a clip sounds: a write then ends nothing, also if playback starts before the
    // notes-off would be sent, where it would cut a note of the first block
    if (! edit_.getTransport().isPlaying())
        return;
    const auto clip = findMidiClipOfSequence(changed);
    if (clip.isValid() && std::ranges::find(written_, clip) == written_.end()) {
        written_.push_back(clip);
        triggerAsyncUpdate();  // once for all that one edit writes
    }
}

void EndEditedNotes::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& id) {
    const bool isClipInstrument = tree.hasType(tracktion::IDs::MIDICLIP) && id == IDs::instrument;
    if (isClipInstrument || (tree.hasType(tracktion::IDs::NOTE) && id == tracktion::IDs::c))
        edit_.restartPlayback();
    sequenceChanged(isClipInstrument ? tree.getChildWithName(tracktion::IDs::SEQUENCE) : tree);
}

void EndEditedNotes::valueTreeChildAdded(juce::ValueTree& parent, juce::ValueTree&) {
    sequenceChanged(parent);
}

void EndEditedNotes::valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int) {
    sequenceChanged(parent);
    if (child.hasType(tracktion::IDs::MIDICLIP) && edit_.getTransport().isPlaying()
        && std::ranges::find(left_, parent) == left_.end()) {
        left_.push_back(parent);
        triggerAsyncUpdate();
    }
}

void EndEditedNotes::handleAsyncUpdate() {
    const auto written = std::exchange(written_, {});
    const auto left = std::exchange(left_, {});
    if (! edit_.getTransport().isPlaying())
        return;
    // The graph of the notes as they are now, first: until it is built, the old one plays the old notes, and
    // may strike one after the notes-off. The new one takes over what its track was sent and has not played
    edit_.dispatchPendingUpdatesSynchronously();
    for (const auto& state : written)
        if (auto* clip = dynamic_cast<tracktion::MidiClip*>(tracktion::findClipForState(edit_, state)))
            if (auto* track = clip->getAudioTrack()) {
                const auto channels = getNoteChannels(*clip);
                for (int channel = channels.getStart(); channel < channels.getEnd(); ++channel)
                    track->injectLiveMidiMessage(juce::MidiMessage::allNotesOff(channel), {});
            }
    // A clip that left can't say which channels it played on: all of them
    for (const auto& state : left)
        if (auto* track = dynamic_cast<tracktion::AudioTrack*>(tracktion::findTrackForState(edit_, state)))
            for (int channel = 1; channel <= 16; ++channel)
                track->injectLiveMidiMessage(juce::MidiMessage::allNotesOff(channel), {});
}

}  // namespace MoTool
