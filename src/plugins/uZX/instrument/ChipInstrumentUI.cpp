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
    , mpeButton(*instrumentPlugin(), instrument.staticParams.mpe)
{
    jassert(pluginPtr != nullptr);

    choice.setTooltip("The instrument the knobs set, which new notes get and notes played by hand play");
    choice.setWantsKeyboardFocus(false);
    choice.onChange = [this] { instrumentPlugin()->showSlot(choice.getSelectedId() - 1); };
    addAndMakeVisible(choice);
    choices.onChange = [this] { update(); };
    update();

    setSize(ChipOscillatorControls::getNeededWidth() + 2 * marginX, 360);
}

void ChipInstrumentUI::update() {
    const int slot = instrumentPlugin()->getShownSlot();
    choice.clear(dontSendNotification);
    for (const auto& each : choices.get())
        choice.addItem(String(each.slot) + "  " + each.name, each.slot + 1);
    choice.setSelectedId(slot + 1, dontSendNotification);

    auto toShow = InstrumentPalette::find(plugin->edit, slot);
    if (oscillatorControls != nullptr && toShow == shown)
        return;
    oscillatorControls.reset();  // before the values it refers to
    shown = toShow;
    shownParams.reset();
    if (shown.isValid()) {
        shownParams = std::make_unique<ChipInstrumentFx::OscParameters>();
        shownParams->referTo(shown, &plugin->edit.getUndoManager());
    }
    oscillatorControls = std::make_unique<ChipOscillatorControls>(shownParams != nullptr ? *shownParams : instrument.oscParams);
    addAndMakeVisible(*oscillatorControls);
    resized();
}

ChipInstrumentPlugin* ChipInstrumentUI::instrumentPlugin() {
    return dynamic_cast<ChipInstrumentPlugin*>(plugin.get());
}

void ChipInstrumentUI::paint(Graphics&) {
    // g.fillAll(Colors::Theme::backgroundAlt);
}

void ChipInstrumentUI::resized() {
    auto area = getLocalBounds().reduced(marginX, marginY);
    choice.setBounds(area.removeFromTop(choiceHeight).withWidth(jmin(area.getWidth(), 200)));
    area.removeFromTop(marginY);
    oscillatorControls->setBounds(area);
}

int ChipInstrumentUI::getMinimumHeight() const {
    return choiceHeight + oscillatorControls->getNeededHeight() + 3 * marginY;
}

REGISTER_PLUGIN_UI_ADAPTER(ChipInstrumentPlugin, ChipInstrumentUI)

}  // namespace MoTool::uZX
