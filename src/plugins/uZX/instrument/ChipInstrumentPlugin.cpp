#include "ChipInstrumentPlugin.h"

namespace MoTool::uZX {

namespace te = tracktion;

const char* ChipInstrumentPlugin::xmlTypeName = "uzxtrmnt";

ChipInstrumentPlugin::ChipInstrumentPlugin(te::PluginCreationInfo info)
    : MidiFxPluginBase<ChipInstrumentFx>(info, instrument)
    , instrument(state, getUndoManager(), &paletteSounds)
{
    levelMeasurer.addClient(*this);

    instrument.oscParams.visit([this](auto& vd) {
        addParam(vd);
    });

    valueTreePropertyChanged(state, te::IDs::voiceMode);

    // TODO
    // instrument.loadModMatrix();
}

ChipInstrumentPlugin::~ChipInstrumentPlugin() {
    notifyListenersOfDeletion();
}

bool ChipInstrumentPlugin::hasNameForMidiBank(int /* num */, juce::String& /* name */) {
    return false;
}

bool ChipInstrumentPlugin::hasNameForMidiProgram(int /*programNum*/, int /*bank*/, juce::String& /* name */) {
    return false;
}

bool ChipInstrumentPlugin::hasNameForMidiNoteNumber(int /*note*/, int /*midiChannel*/, juce::String& /*name*/) {
    // TODO implement for drum pads or for microtonal scales
    return false;
}

int ChipInstrumentPlugin::getShownSlot() const {
    const int slot = instrument.getShownSlot();
    return InstrumentPalette::find(edit, slot).isValid() ? slot : InstrumentPalette::ownSlot;
}

void ChipInstrumentPlugin::addInstrument() {
    const auto shown = InstrumentPalette::find(edit, getShownSlot());
    const int added = InstrumentPalette::add(edit, shown.isValid() ? shown : instrument.oscParams.copyValues());
    if (added != InstrumentPalette::ownSlot)  // it is where every slot is taken
        showSlot(added);
}

// LevelMeasurer::Client implementation - called periodically to get the current audio level for a channel
float ChipInstrumentPlugin::getLevel(int channel) {
    auto& peak = levels[channel];

    auto elapsedMilliseconds = std::max(0, int(Time::getApproximateMillisecondCounter() - peak.time) - 50);
    float currentLevel = peak.dB - (48.0f * (float) elapsedMilliseconds / 1000.0f);

    auto latest = getAndClearAudioLevel(channel);

    if (latest.dB > currentLevel) {
        peak = latest;
        return jlimit(-100.0f, 0.0f, peak.dB);
    }

    return jlimit(-100.0f, 0.0f, currentLevel);
}

void ChipInstrumentPlugin::valueTreeChanged() {
    Plugin::valueTreeChanged();
}

void ChipInstrumentPlugin::valueTreePropertyChanged(ValueTree& v, const Identifier& i) {
    Plugin::valueTreePropertyChanged(v, i);

    // TODO delegate to instrument's valueTreePropertyChanged (so it should have
    // state reference)
}

void ChipInstrumentPlugin::valueTreeChildAdded(ValueTree& v, ValueTree& c) {
    Plugin::valueTreeChildAdded(v, c);

    // TODO delegate to instrument's valueTreeChildAdded
}

void ChipInstrumentPlugin::valueTreeChildRemoved(ValueTree& v, ValueTree& c, int i) {
    Plugin::valueTreeChildRemoved(v, c, i);

    // TODO delegate to instrument's valueTreeChildRemoved
}

void ChipInstrumentPlugin::flushPluginStateToValueTree() {
    ScopedValueSetter<bool> svs(flushingState, true);

    // TODO delegate
    // instrument.flushStateToValueTree(getUndoManager());
    Plugin::flushPluginStateToValueTree();  // Add any parameter values that are
                                            // being modified
}

//==============================================================================
void ChipInstrumentPlugin::reset() {
    // instrument.reset();
}

void ChipInstrumentPlugin::midiPanic() {
    // instrument.reset();
}

//==============================================================================
void ChipInstrumentPlugin::restorePluginStateFromValueTree(const ValueTree& v) {
    instrument.restoreStateFromValueTree(v);

    // valueTreePropertyChanged(state, te::IDs::voiceMode);

    // IMPOTANT! To restore automated parameters properly
    PluginBase::restorePluginStateFromValueTree(v);
}

}  // namespace MoTool::uZX
