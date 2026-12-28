#include "PerformanceInput.h"

#include "NoteFrame.h"
#include "../../../models/InstrumentPalette.h"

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
    // As MPE the channels 2 to 16 keep their 48 semitones, which a clip's bends are written for whatever a sender
    // says: a clip's notes and a controller's share those channels, and one depth would bend one of them wrong
    if (parameter.has_value() && ! parameter->isNRPN && parameter->parameterNumber == pitchBendSensitivity
        && (! mpe_ || channel == 1))
        depths_[static_cast<size_t>(channel - 1)] = parameter->is14BitValue
                                                        ? (parameter->value >> 7) + (parameter->value & 0x7f) / 100.0
                                                        : parameter->value;
    return true;
}

double PerformanceBends::getBend(int channel) const noexcept {
    const auto bendOfWheel = [this](int wheelChannel) {
        const auto index = static_cast<size_t>(wheelChannel - 1);
        return wheels_[index] * depths_[index];
    };
    return mpe_ && channel != 1 ? bendOfWheel(channel) + bendOfWheel(1) : bendOfWheel(channel);
}

//==============================================================================
bool InstrumentSelectors::decode(const juce::MidiMessage& m) noexcept {
    if (m.isAllNotesOff() || m.isAllSoundOff())
        slots_[static_cast<size_t>(m.getChannel() - 1)].reset();
    if (! m.isControllerOfType(InstrumentPalette::selectorController))
        return false;
    slots_[static_cast<size_t>(m.getChannel() - 1)] = m.getControllerValue();
    return true;
}

std::optional<int> InstrumentSelectors::get(int channel, bool mpe) const noexcept {
    const auto& own = slots_[static_cast<size_t>(channel - 1)];
    return own.has_value() || ! mpe ? own : slots_[0];
}

//==============================================================================
bool ModWheels::decode(const juce::MidiMessage& m) noexcept {
    if (m.isResetAllControllers())
        wheels_[static_cast<size_t>(m.getChannel() - 1)] = 0.0f;
    if (! m.isControllerOfType(1))
        return false;
    wheels_[static_cast<size_t>(m.getChannel() - 1)] = static_cast<float>(m.getControllerValue()) / 127.0f;
    return true;
}

float ModWheels::get(int channel, bool mpe) const noexcept {
    const auto own = wheels_[static_cast<size_t>(channel - 1)];
    return mpe ? juce::jmax(own, wheels_[0]) : own;
}

}  // namespace MoTool::uZX
