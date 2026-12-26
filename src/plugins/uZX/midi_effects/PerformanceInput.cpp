#include "PerformanceInput.h"

#include "NoteFrame.h"

namespace MoTool::uZX {

void setUpPerformanceInput(juce::MPEInstrument& instrument) {
    // JUCE's legacy mode on all sixteen channels, also where the wheels are read as MPE. JUCE's own MPE zone
    // would ignore an all-notes-off on the channels 2 to 16, which ends the notes of a clip that is edited in
    // playback (EndEditedNotes); it forgets the wheel of channel 1 with that channel's last note; and a
    // sender's zone message can take channels from it
    instrument.enableLegacyMode();
}

//==============================================================================
bool PerformanceBends::decode(const juce::MidiMessage& m) noexcept {
    if (! m.isPitchWheel())
        return false;
    wheels_[static_cast<size_t>(m.getChannel() - 1)] = MPEValue::from14BitInt(m.getPitchWheelValue()).asSignedFloat();
    return true;
}

double PerformanceBends::getBend(int channel) const noexcept {
    // An ordinary channel's wheel is a keyboard's, as the wheel of channel 1 is in a zone
    const auto bendOfWheel = [this](int wheelChannel) {
        return wheels_[static_cast<size_t>(wheelChannel - 1)] * notePitchBendRange(mpe_ ? wheelChannel : 1);
    };
    return mpe_ && channel != 1 ? bendOfWheel(channel) + bendOfWheel(1) : bendOfWheel(channel);
}

}  // namespace MoTool::uZX
