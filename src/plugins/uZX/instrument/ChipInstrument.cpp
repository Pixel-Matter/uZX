#include "ChipInstrument.h"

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
    // TODO for every oscillator
    oscParams.restoreStateFromValueTree(v);
    staticParams.restoreStateFromValueTree(v);
    setMpe(staticParams.mpe.getStoredValue());
    shownSlot_.store(getShownSlot());
}

ChipInstrumentSound ChipInstrumentFx::soundFor(int channel) const {
    if (palette_ != nullptr)
        if (const auto sound = palette_->get(getSelectedSlot(channel).value_or(shownSlot_.load())))
            return *sound;
    return oscParams.sound();
}

void ChipInstrumentFx::valueTreePropertyChanged(ValueTree& v, const Identifier& id) {
    if (v == state && id == IDs::mpe) {
        staticParams.mpe.forceUpdateOfCachedValue();  // its own listener may be told after this one
        setMpe(staticParams.mpe.getStoredValue());
    } else if (v == state && id == IDs::shownInstrument) {
        shownSlot_.store(getShownSlot());
    }
}

}  // namespace MoTool::uZX