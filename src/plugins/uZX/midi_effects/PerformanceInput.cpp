#include "PerformanceInput.h"

#include <algorithm>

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
namespace {

constexpr int pitchBendSensitivity = 0;  // the registered parameter's number

/** Whether a controller chooses a parameter, registered or not, or has its value. */
constexpr bool isParameterController(int controller) noexcept {
    return controller == 6 || controller == 38 || (controller >= 98 && controller <= 101);
}

}  // namespace

void PerformanceBends::setMpe(bool mpe) noexcept {
    mpe_ = mpe;
    // An ordinary channel's wheel is a keyboard's, as the wheel of channel 1 is in a zone
    for (int channel = 1; channel <= 16; ++channel)
        depths_[static_cast<size_t>(channel - 1)] = notePitchBendRange(mpe ? channel : 1);
}

bool PerformanceBends::decode(const juce::MidiMessage& m) noexcept {
    const int channel = m.getChannel();
    if (m.isPitchWheel()) {
        wheels_[static_cast<size_t>(channel - 1)] = MPEValue::from14BitInt(m.getPitchWheelValue()).asSignedFloat();
        return true;
    }
    if (! m.isController() || ! isParameterController(m.getControllerNumber()))
        return false;

    // The value comes at controller 6 as semitones, and again at a controller 38 after it with the cents
    const auto parameter = parameters_.tryParse(channel, m.getControllerNumber(), m.getControllerValue());
    if (parameter.has_value() && ! parameter->isNRPN && parameter->parameterNumber == pitchBendSensitivity) {
        const double depth = parameter->is14BitValue ? (parameter->value >> 7) + (parameter->value & 0x7f) / 100.0
                                                     : parameter->value;
        // The channels 2 to 16 of a zone have one sensitivity
        if (mpe_ && channel != 1)
            std::fill(depths_.begin() + 1, depths_.end(), depth);
        else
            depths_[static_cast<size_t>(channel - 1)] = depth;
    }
    return true;
}

double PerformanceBends::getBend(int channel) const noexcept {
    const auto bendOfWheel = [this](int wheelChannel) {
        const auto index = static_cast<size_t>(wheelChannel - 1);
        return wheels_[index] * depths_[index];
    };
    return mpe_ && channel != 1 ? bendOfWheel(channel) + bendOfWheel(1) : bendOfWheel(channel);
}

}  // namespace MoTool::uZX
