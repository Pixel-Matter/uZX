#pragma once

#include <JuceHeader.h>
#include <functional>
#include <memory>
#include <vector>

#include "ChipInstrument.h"
#include "../midi_effects/MidiEffect.h"


namespace MoTool::uZX {

//==============================================================================
/**
 * μZX Chip Instrument Plugin - Main instrument plugin implementation
 */
class ChipInstrumentPlugin : public MidiFxPluginBase<ChipInstrumentFx>,
                             private tracktion::LevelMeasurer::Client
{
public:
    using Ptr = ReferenceCountedObjectPtr<ChipInstrumentPlugin>;

    ChipInstrumentPlugin(tracktion::PluginCreationInfo);
    ~ChipInstrumentPlugin() override;

    static const char* getPluginName() { return "μZX Instrument"; }
    static const char* xmlTypeName;

    String getName() const override { return String::fromUTF8(getPluginName()); }
    String getPluginType() override { return xmlTypeName; }
    String getShortName(int) override { return "Instr"; }
    String getSelectableDescription() override { return "Chiptune Instrument Plugin"; }

    void reset() override;
    void midiPanic() override;

    // void applyToBuffer(const tracktion::PluginRenderContext&) override;

    //==============================================================================
    // bool isSynth() override { return true; }
    // double getTailLength() const override { return instrument.getTailLength(); }

    void restorePluginStateFromValueTree(const ValueTree&) override;

    //==============================================================================
    /** If it's a synth that names its notes, this can return the name it uses for this note 0-127.
        Midi channel is 1-16
    */
    bool hasNameForMidiNoteNumber(int note, int midiChannel, String& name) override;

    /** Returns the name for a midi program, if there is one.
        programNum = 0 to 127.
    */
    bool hasNameForMidiProgram(int programNum, int bank, String& name) override;
    bool hasNameForMidiBank(int bank, String& name) override;

    float getLevel(int channel);

    /** The slot of the project's palette that the device shows and edits, that a note played by hand plays and
        that a new note of a clip gets: InstrumentPalette::ownSlot for the device's own instrument, also when the slot
        that was shown is empty by now. No undo step. */
    int getShownSlot() const;
    void showSlot(int slot) { instrument.showSlot(slot); }
    /** Adds the instrument that is shown to the palette once more, as a new one, and shows that. One undo step. */
    void addInstrument();

private:
    PaletteSounds paletteSounds {edit};

public:
    ChipInstrumentFx instrument;

private:
    void valueTreeChanged() override;
    void valueTreePropertyChanged(ValueTree&, const Identifier&) override;
    void valueTreeChildAdded(ValueTree&, ValueTree&) override;
    void valueTreeChildRemoved(ValueTree&, ValueTree&, int) override;
    void flushPluginStateToValueTree() override;

    //==============================================================================
    bool flushingState = false;
    tracktion::LevelMeasurer levelMeasurer;
    tracktion::DbTimePair levels[2];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChipInstrumentPlugin)
};

/** The instrument that plays a track's MIDI clips, or nullptr. */
inline ChipInstrumentPlugin* findInstrument(const tracktion::Track& track) {
    return track.pluginList.findFirstPluginOfType<ChipInstrumentPlugin>();
}

}  // namespace MoTool::uZX
