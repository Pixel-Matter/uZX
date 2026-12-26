#include "ChipInstrumentUI.h"
#include "../../../gui/common/LookAndFeel.h"
#include "../../../gui/devices/PluginUIAdapterRegistry.h"

namespace te = tracktion;

namespace MoTool::uZX {

//==============================================================================
// ChipInstrumentUI::MpeButton
//==============================================================================
ChipInstrumentUI::MpeButton::MpeButton(ChipInstrumentPlugin& device, ParameterValue<bool>& mode)
    : ToggleButton(device, mode)
{
    // Off, it is a dark slot in the bar; on, the app's lit button
    setColour(TextButton::buttonColourId, Colors::Theme::backgroundAlt);
    setColour(TextButton::textColourOffId, Colors::Theme::textSecondary);
    setSize(30, 12);
}

void ChipInstrumentUI::MpeButton::paintButton(Graphics& g, bool highlighted, bool down) {
    const bool on = getToggleState();
    getLookAndFeel().drawButtonBackground(g, *this, findColour(on ? buttonOnColourId : buttonColourId), highlighted, down);
    // The bar's lettering: a text button's own font wants a taller button than fits here
    g.setFont(Font(Fonts::ui(Fonts::caption)).withStyle(Font::bold));
    g.setColour(findColour(on ? textColourOnId : textColourOffId));
    g.drawText(getButtonText(), getLocalBounds(), Justification::centred, false);
}

//==============================================================================
// ChipInstrumentUI
//==============================================================================
ChipInstrumentUI::ChipInstrumentUI(tracktion::Plugin::Ptr pluginPtr)
    : PluginDeviceUI(pluginPtr)
    , instrument(instrumentPlugin()->instrument)
    , oscillatorControls(pluginPtr, instrument.oscParams, 0)
    , mpeButton(*instrumentPlugin(), instrument.staticParams.mpe)
{
    jassert(pluginPtr != nullptr);

    addAndMakeVisible(oscillatorControls);

    // Width calculation: 2 groups of 208px each + 8px spacing between + 16px outer margins
    // groupWidth = 8 + (32 + 8) * 5 - 8 + 8 = 208px
    // total = 208 + 8 + 208 + 16 = 440px
    setSize(440, 360);
}

ChipInstrumentPlugin* ChipInstrumentUI::instrumentPlugin() {
    return dynamic_cast<ChipInstrumentPlugin*>(plugin.get());
}

void ChipInstrumentUI::paint(Graphics&) {
    // g.fillAll(Colors::Theme::backgroundAlt);
}

void ChipInstrumentUI::resized() {
    auto r = getLocalBounds().reduced(8, 4);

    // Position oscillator controls at the top: two rows of groups with 8px between them
    // A row's height: 8 (header) + 8 (padding) + 32 (knob) + ~12 (label) + 8 (padding) ≈ 68px
    auto oscRows = r.removeFromTop(68 + 8 + 68);
    oscillatorControls.setBounds(oscRows);

    // Future: Add 3 more oscillator control rows here
}

REGISTER_PLUGIN_UI_ADAPTER(ChipInstrumentPlugin, ChipInstrumentUI)

}  // namespace MoTool::uZX
