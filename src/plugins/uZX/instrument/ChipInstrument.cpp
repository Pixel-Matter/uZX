#include "ChipInstrument.h"

#include "InstrumentLayers.h"

namespace MoTool::uZX {

//==============================================================================
ChipInstrumentFx::ChipInstrumentFx(const ValueTree& vt, UndoManager* um, const PaletteSounds* palette)
    : MPEInstrumentFx<ChipInstrumentVoice<ChipInstrumentFx>, ChipInstrumentFx>(*this)
    , state(vt)
    , undoManager(um)
    , palette_(palette)
{
    oscParams.referTo(state, undoManager);
    staticParams.referTo(state, undoManager);
    state.addListener(this);
    restoreStateFromValueTree(state);
}

ChipInstrumentFx::~ChipInstrumentFx() {
    state.removeListener(this);
}

void ChipInstrumentFx::restoreStateFromValueTree(const ValueTree& v) {
    oscParams.restoreStateFromValueTree(v);
    staticParams.restoreStateFromValueTree(v);
    if (v != state)
        InstrumentLayers::copyParts(v, state, undoManager);
    compileLayers();
    setMpe(staticParams.mpe.getStoredValue());
    shownSlot_.store(getShownSlot());
}

InstrumentSound ChipInstrumentFx::soundFor(int channel) const {
    const int slot = getSelectedSlot(channel).value_or(shownSlot_.load());
    if (palette_ != nullptr)
        if (const auto patch = palette_->get(slot))
            return {slot, *patch};
    ChipPatch layers;
    {
        const SpinLock::ScopedLockType locked(layersLock_);
        layers = layers_;
    }
    return {InstrumentPalette::ownSlot, oscParams.patch(layers)};
}

ValueTree ChipInstrumentFx::copyInstrument() {
    auto instrument = oscParams.copyValues();
    InstrumentLayers::copyParts(state, instrument, nullptr);
    return instrument;
}

void ChipInstrumentFx::compileLayers() {
    const auto layers = InstrumentLayers::compile(state);
    const SpinLock::ScopedLockType locked(layersLock_);
    layers_ = layers;
}

void ChipInstrumentFx::valueTreePropertyChanged(ValueTree& v, const Identifier& id) {
    if (v == state && id == IDs::mpe) {
        staticParams.mpe.forceUpdateOfCachedValue();  // its own listener may be told after this one
        setMpe(staticParams.mpe.getStoredValue());
    } else if (v == state && id == IDs::shownInstrument) {
        shownSlot_.store(getShownSlot());
    } else if (InstrumentLayers::isPart(v)) {
        compileLayers();
    }
}

void ChipInstrumentFx::valueTreeChildAdded(ValueTree&, ValueTree& child) {
    if (InstrumentLayers::isPart(child))
        compileLayers();
}

void ChipInstrumentFx::valueTreeChildRemoved(ValueTree& parent, ValueTree& child, int) {
    valueTreeChildAdded(parent, child);
}

}  // namespace MoTool::uZX