#include "InstrumentPalette.h"

#include "Ids.h"
#include "../util/Oklch.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>

namespace MoTool::InstrumentPalette {

namespace {

juce::ValueTree tree(const tracktion::Edit& edit) {
    return edit.state.getChildWithName(IDs::PALETTE);
}

/** Every MIDI clip of the edit, on any track. */
std::vector<tracktion::MidiClip*> getMidiClips(tracktion::Edit& edit) {
    std::vector<tracktion::MidiClip*> clips;
    for (auto* track : tracktion::getClipTracks(edit))
        for (auto* clip : track->getClips())
            if (auto* midi = dynamic_cast<tracktion::MidiClip*>(clip); midi != nullptr && midi->state.hasType(tracktion::IDs::MIDICLIP))
                clips.push_back(midi);
    return clips;
}

}  // namespace

bool isInstrument(const juce::ValueTree& instrument) {
    return instrument.hasType(IDs::INSTRUMENT) && instrument.getParent().hasType(IDs::PALETTE);
}

int getSlot(const juce::ValueTree& instrument) {
    return instrument[IDs::slot];
}

juce::String getName(const juce::ValueTree& instrument) {
    return instrument[tracktion::IDs::name].toString();
}

std::vector<juce::ValueTree> getInstruments(const tracktion::Edit& edit) {
    std::vector<juce::ValueTree> instruments;
    for (const auto& child : tree(edit))
        if (const int slot = getSlot(child); isInstrument(child) && slot >= firstSlot && slot <= lastSlot)
            instruments.push_back(child);
    std::ranges::stable_sort(instruments, {}, getSlot);
    return instruments;
}

juce::ValueTree find(const tracktion::Edit& edit, int slot) {
    for (const auto& instrument : getInstruments(edit))
        if (getSlot(instrument) == slot)
            return instrument;
    return {};
}

int add(tracktion::Edit& edit, const juce::ValueTree& sound) {
    int slot = firstSlot;
    for (const auto& instrument : getInstruments(edit))
        slot += getSlot(instrument) == slot ? 1 : 0;
    if (slot > lastSlot)
        return ownSlot;

    juce::ValueTree instrument(IDs::INSTRUMENT);
    instrument.copyPropertiesAndChildrenFrom(sound, nullptr);
    instrument.setProperty(IDs::slot, slot, nullptr);
    instrument.setProperty(tracktion::IDs::name, "Instrument " + juce::String(slot), nullptr);

    auto& undo = edit.getUndoManager();
    undo.beginNewTransaction("Add Instrument");
    edit.state.getOrCreateChildWithName(IDs::PALETTE, &undo).appendChild(instrument, &undo);
    return slot;
}

void rename(tracktion::Edit& edit, int slot, const juce::String& name) {
    auto instrument = find(edit, slot);
    if (! instrument.isValid() || name.trim().isEmpty() || name.trim() == getName(instrument))
        return;
    auto& undo = edit.getUndoManager();
    undo.beginNewTransaction("Rename Instrument");
    instrument.setProperty(tracktion::IDs::name, name.trim(), &undo);
}

void remove(tracktion::Edit& edit, int slot) {
    const auto instrument = find(edit, slot);
    if (! instrument.isValid())
        return;
    auto& undo = edit.getUndoManager();
    undo.beginNewTransaction("Delete Instrument");
    for (auto* clip : getMidiClips(edit)) {
        for (auto* note : clip->getSequence().getNotes())
            if (note->getColour() == slot)
                note->setColour(ownSlot, &undo);
        if (getClipInstrument(*clip) == slot)
            clip->state.removeProperty(IDs::instrument, &undo);
    }
    tree(edit).removeChild(instrument, &undo);
}

juce::Colour getColour(int slot) {
    if (slot == ownSlot)
        return juce::Colours::white;
    // The golden angle: however many slots are used, their hues are spread. C 0.1 is about the largest chroma
    // sRGB shows at L 0.8 for every hue
    const float hue = std::fmod(30.0f + static_cast<float>(slot) * 137.508f, 360.0f);
    return Oklch::toColour({0.8f, 0.1f, hue});
}

//==============================================================================
int getClipInstrument(const tracktion::MidiClip& clip) {
    return juce::jlimit(ownSlot, lastSlot, static_cast<int>(clip.state[IDs::instrument]));
}

void setClipInstrument(tracktion::MidiClip& clip, int slot) {
    if (getClipInstrument(clip) == slot)
        return;
    auto& undo = clip.edit.getUndoManager();
    undo.beginNewTransaction("Set Clip Instrument");
    clip.state.setProperty(IDs::instrument, slot, &undo);
}

int getInstrument(const tracktion::MidiClip& clip, const tracktion::MidiNote& note) {
    return note.getColour() != ownSlot ? note.getColour() : getClipInstrument(clip);
}

void setInstrument(const tracktion::MidiClip& clip, tracktion::MidiNote& note, int slot, juce::UndoManager& undo) {
    note.setColour(slot == getClipInstrument(clip) ? ownSlot : slot, &undo);
}

juce::MidiMessageSequence withSelectors(const juce::MidiMessageSequence& sequence, const tracktion::MidiList& list,
                                        const tracktion::MidiClip& clip, tracktion::MidiList::TimeBase timeBase, bool mpe) {
    using TimeBase = tracktion::MidiList::TimeBase;
    using Note = tracktion::MidiNote;

    // The sequence has note ons and not notes: a note is found by its key and its start, as the engine works it
    // out in createDefaultPlaybackMidiSequence, which leaves out the notes that are muted or have no length
    auto* groove = clip.edit.engine.getGrooveTemplateManager().getTemplateByName(clip.getGrooveTemplate());
    if (groove != nullptr && groove->isEmpty())
        groove = nullptr;
    const auto startOf = [&](const Note& note) {
        if (timeBase == TimeBase::beats)
            return note.getPlaybackBeats(Note::startEdge, clip, groove).inBeats();
        if (timeBase == TimeBase::beatsRaw && ! mpe)
            return note.getStartBeat().inBeats();
        return note.getPlaybackTime(Note::startEdge, clip, groove).inSeconds();
    };
    std::multimap<std::pair<int, double>, int> slots;  // of the notes, by key and start
    for (const auto* note : list.getNotes())
        if (! note->isMute() && note->getLengthBeats().inBeats() > 0.00001)
            slots.emplace(std::pair(note->getNoteNumber(), std::max(0.0, startOf(*note))), getInstrument(clip, *note));

    constexpr double tolerance = 1.0e-6;
    const auto takeSlot = [&](const juce::MidiMessage& noteOn) {
        const auto found = slots.lower_bound({noteOn.getNoteNumber(), noteOn.getTimeStamp() - tolerance});
        if (found == slots.end() || found->first.first != noteOn.getNoteNumber()
            || found->first.second > noteOn.getTimeStamp() + tolerance)
            return getClipInstrument(clip);
        const int slot = found->second;
        slots.erase(found);
        return slot;
    };

    juce::MidiMessageSequence result;
    for (const auto* event : sequence) {
        const auto& message = event->message;
        if (message.isNoteOn())
            result.addEvent(juce::MidiMessage::controllerEvent(message.getChannel(), selectorController, takeSlot(message))
                                .withTimeStamp(message.getTimeStamp()));
        result.addEvent(message);
    }
    return result;
}

}  // namespace MoTool::InstrumentPalette
