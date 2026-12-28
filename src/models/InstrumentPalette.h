#pragma once

#include <JuceHeader.h>

#include <vector>

namespace MoTool::InstrumentPalette {

//==============================================================================
/**
    The project's instruments, each with a number a note or a clip is given: its slot. Any instrument plugin of
    the project plays them. See docs/design/instruments.md.

    A PALETTE on the edit's root holds an INSTRUMENT for each: its slot and its name, and beside them the values
    and the layers of its sound, which are the plugin's to name and to read (uZX::InstrumentLayers). Slot 0 is
    none of them: it is each plugin's own instrument.

    What changes something here is one undo step, named, and nothing where nothing changes.
*/

inline constexpr int ownSlot = 0, firstSlot = 1, lastSlot = 127;

/** The MIDI controller that says which slot the notes that start after it on its channel play. */
inline constexpr int selectorController = 103;

/** Whether a tree is one of the palette's instruments. */
bool isInstrument(const juce::ValueTree&);
int getSlot(const juce::ValueTree& instrument);
juce::String getName(const juce::ValueTree& instrument);

/** The instruments, by slot. */
std::vector<juce::ValueTree> getInstruments(const tracktion::Edit&);
/** The instrument of a slot; invalid where the slot is empty, and for ownSlot. */
juce::ValueTree find(const tracktion::Edit&, int slot);

/** Adds an instrument with the values and the layers of `sound`, in the lowest empty slot, which it returns; ownSlot, and
    nothing is added, when all are taken. It is named after its slot. */
int add(tracktion::Edit&, const juce::ValueTree& sound);
/** An empty name changes nothing. */
void rename(tracktion::Edit&, int slot, const juce::String& name);
/** Takes the instrument out, and the notes and clips that played it off it: another that gets the slot later is
    not theirs. */
void remove(tracktion::Edit&, int slot);

/** The colour of a slot's notes. Hues that lie side by side are many slots apart. White for ownSlot. */
juce::Colour getColour(int slot);

//==============================================================================
/** The instrument a clip's notes play that have none of their own. Kept through copies and splits of the clip. */
int getClipInstrument(const tracktion::MidiClip&);
void setClipInstrument(tracktion::MidiClip&, int slot);

/** The instrument a note plays: its own, which is the engine's colour of the note, else its clip's. */
int getInstrument(const tracktion::MidiClip&, const tracktion::MidiNote&);
/** Has a note of a clip play an instrument, as part of the current undo step. A note given its clip's has none
    of its own. ownSlot is a note's only in a clip that plays it. */
void setInstrument(const tracktion::MidiClip&, tracktion::MidiNote&, int slot, juce::UndoManager&);

/** A clip's playback sequence, as the engine made it for a time base, with the selector of its note's instrument
    in front of each note on, on the note's channel. In front of every one, as a clip in MPE mode deals channels in turn
    and each still has the last note's. */
juce::MidiMessageSequence withSelectors(const juce::MidiMessageSequence&, const tracktion::MidiList&,
                                        const tracktion::MidiClip&, tracktion::MidiList::TimeBase, bool mpe);

}  // namespace MoTool::InstrumentPalette
