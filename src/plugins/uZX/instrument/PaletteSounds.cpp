#include "PaletteSounds.h"

#include "ChipInstrument.h"
#include "../../../models/Ids.h"

namespace MoTool::uZX {

namespace {

/** Reads a copy: values it lacks are written into a tree as they are read (ParameterValue::referTo). */
ChipInstrumentSound soundOf(const juce::ValueTree& instrument) {
    auto values = instrument.createCopy();
    ChipInstrumentFx::OscParameters params;
    params.referTo(values, nullptr);
    return params.sound();
}

}  // namespace

PaletteSounds::PaletteSounds(tracktion::Edit& edit) : edit_(edit), editState_(edit.state) {
    editState_.addListener(this);
    makeAll();
}

PaletteSounds::~PaletteSounds() {
    editState_.removeListener(this);
}

std::optional<ChipInstrumentSound> PaletteSounds::get(int slot) const {
    if (! juce::isPositiveAndBelow(slot, static_cast<int>(slots_->size())))
        return {};
    const juce::SpinLock::ScopedLockType locked(lock_);
    return (*slots_)[static_cast<size_t>(slot)];
}

void PaletteSounds::set(int slot, const std::optional<ChipInstrumentSound>& sound) {
    const juce::SpinLock::ScopedLockType locked(lock_);
    (*slots_)[static_cast<size_t>(slot)] = sound;
}

void PaletteSounds::makeAll() {
    for (int slot = InstrumentPalette::firstSlot; slot <= InstrumentPalette::lastSlot; ++slot) {
        const auto instrument = InstrumentPalette::find(edit_, slot);
        set(slot, instrument.isValid() ? std::optional(soundOf(instrument)) : std::nullopt);
    }
}

void PaletteSounds::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& id) {
    if (InstrumentPalette::isInstrument(tree) && id != tracktion::IDs::name)
        if (const int slot = InstrumentPalette::getSlot(tree); InstrumentPalette::find(edit_, slot) == tree)
            set(slot, soundOf(tree));
}

void PaletteSounds::valueTreeChildAdded(juce::ValueTree& parent, juce::ValueTree& child) {
    if (parent.hasType(MoTool::IDs::PALETTE) || child.hasType(MoTool::IDs::PALETTE))
        makeAll();
}

void PaletteSounds::valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int) {
    valueTreeChildAdded(parent, child);
}

}  // namespace MoTool::uZX
