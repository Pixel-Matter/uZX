#include "PaletteSounds.h"

#include "InstrumentLayers.h"
#include "../../../models/Ids.h"

namespace MoTool::uZX {

PaletteSounds::PaletteSounds(tracktion::Edit& edit) : edit_(edit), editState_(edit.state) {
    editState_.addListener(this);
    makeAll();
}

PaletteSounds::~PaletteSounds() {
    editState_.removeListener(this);
}

std::optional<ChipPatch> PaletteSounds::get(int slot) const {
    if (! juce::isPositiveAndBelow(slot, static_cast<int>(slots_->size())))
        return {};
    const juce::SpinLock::ScopedLockType locked(lock_);
    return (*slots_)[static_cast<size_t>(slot)];
}

void PaletteSounds::set(int slot, const std::optional<ChipPatch>& sound) {
    const juce::SpinLock::ScopedLockType locked(lock_);
    (*slots_)[static_cast<size_t>(slot)] = sound;
}

void PaletteSounds::makeAll() {
    for (int slot = InstrumentPalette::firstSlot; slot <= InstrumentPalette::lastSlot; ++slot) {
        const auto instrument = InstrumentPalette::find(edit_, slot);
        set(slot, instrument.isValid() ? std::optional(InstrumentLayers::compilePatch(instrument)) : std::nullopt);
    }
}

void PaletteSounds::make(const juce::ValueTree& instrument) {
    if (InstrumentPalette::isInstrument(instrument))
        if (const int slot = InstrumentPalette::getSlot(instrument); InstrumentPalette::find(edit_, slot) == instrument)
            set(slot, InstrumentLayers::compilePatch(instrument));
}

void PaletteSounds::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& id) {
    if (id != tracktion::IDs::name)
        make(InstrumentLayers::getInstrument(tree));
}

void PaletteSounds::valueTreeChildAdded(juce::ValueTree& parent, juce::ValueTree& child) {
    if (parent.hasType(MoTool::IDs::PALETTE) || child.hasType(MoTool::IDs::PALETTE))
        makeAll();
    else
        make(InstrumentLayers::getInstrument(parent));
}

void PaletteSounds::valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int) {
    valueTreeChildAdded(parent, child);
}

}  // namespace MoTool::uZX
