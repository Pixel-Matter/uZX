#pragma once

#include <JuceHeader.h>

#include <array>
#include <memory>
#include <optional>

#include "../../../chip/ChipPatch.h"
#include "../../../models/InstrumentPalette.h"

namespace MoTool::uZX {

//==============================================================================
/** The sounds of the project's instruments (InstrumentPalette) for the audio thread: made from the palette on the
    message thread when one changes, and copied out when a note starts. */
class PaletteSounds : private juce::ValueTree::Listener
{
public:
    explicit PaletteSounds(tracktion::Edit&);
    ~PaletteSounds() override;

    /** A slot's sound; none for an empty slot. From any thread. */
    std::optional<ChipPatch> get(int slot) const;

private:
    void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeChildAdded(juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int) override;

    void makeAll();
    void make(const juce::ValueTree& instrument);
    void set(int slot, const std::optional<ChipPatch>&);

    using Slots = std::array<std::optional<ChipPatch>, InstrumentPalette::lastSlot + 1>;

    tracktion::Edit& edit_;
    juce::ValueTree editState_;
    juce::SpinLock lock_;  // held for the copy of one sound
    std::unique_ptr<Slots> slots_ = std::make_unique<Slots>();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PaletteSounds)
};

}  // namespace MoTool::uZX
