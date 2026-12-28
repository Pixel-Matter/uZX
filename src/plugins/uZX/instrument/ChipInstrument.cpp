#include "ChipInstrument.h"

#include "InstrumentLayers.h"
#include "../../../models/Ids.h"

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
    if (v != state) {
        for (const auto& layer : InstrumentLayers::getAdded(state))
            state.removeChild(layer, undoManager);
        for (const auto& layer : InstrumentLayers::getAdded(v))
            state.appendChild(layer.createCopy(), undoManager);
    }
    updateAddedLayers();
    setMpe(staticParams.mpe.getStoredValue());
    shownSlot_.store(getShownSlot());
}

ChipPatch ChipInstrumentFx::patchFor(int channel) const {
    if (palette_ != nullptr)
        if (const auto patch = palette_->get(getSelectedSlot(channel).value_or(shownSlot_.load())))
            return *patch;
    ChipPatch added;
    {
        const SpinLock::ScopedLockType locked(addedLayersLock_);
        added = addedLayers_;
    }
    return oscParams.patch(added);
}

ValueTree ChipInstrumentFx::copyInstrument() {
    auto instrument = oscParams.copyValues();
    for (const auto& layer : InstrumentLayers::getAdded(state))
        instrument.appendChild(layer.createCopy(), nullptr);
    return instrument;
}

void ChipInstrumentFx::updateAddedLayers() {
    const auto added = InstrumentLayers::compileAdded(state);
    const SpinLock::ScopedLockType locked(addedLayersLock_);
    addedLayers_ = added;
}

void ChipInstrumentFx::valueTreePropertyChanged(ValueTree& v, const Identifier& id) {
    if (v == state && id == IDs::mpe) {
        staticParams.mpe.forceUpdateOfCachedValue();  // its own listener may be told after this one
        setMpe(staticParams.mpe.getStoredValue());
    } else if (v == state && id == IDs::shownInstrument) {
        shownSlot_.store(getShownSlot());
    } else if (v.hasType(MoTool::IDs::LAYER)) {
        updateAddedLayers();
    }
}

void ChipInstrumentFx::valueTreeChildAdded(ValueTree&, ValueTree& child) {
    if (child.hasType(MoTool::IDs::LAYER))
        updateAddedLayers();
}

void ChipInstrumentFx::valueTreeChildRemoved(ValueTree& parent, ValueTree& child, int) {
    valueTreeChildAdded(parent, child);
}

}  // namespace MoTool::uZX