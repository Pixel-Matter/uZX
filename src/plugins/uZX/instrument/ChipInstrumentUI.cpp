#include "ChipInstrumentUI.h"
#include "InstrumentLayers.h"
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

    for (size_t i = 0; i < layerButtons.size(); ++i) {
        layerButtons[i].setButtonText(String(i + 1));
        layerButtons[i].setTooltip("Show layer " + String(i + 1));
        layerButtons[i].onClick = [this, i] { showLayer(i); };
    }
    addLayerButton.setTooltip("Add a copy of this layer, which plays on a chip channel of its own");
    addLayerButton.onClick = [this] {
        const auto last = addedLayers.size() + 1;
        InstrumentLayers::add(shown.isValid() ? shown : plugin->state, getLayerValues(), plugin->edit.getUndoManager());
        showLayer(last);
    };
    removeLayerButton.setTooltip("Remove this layer. The first one stays");
    removeLayerButton.onClick = [this] {
        const auto removed = addedLayers[shownLayer - 1];
        InstrumentLayers::remove(removed, plugin->edit.getUndoManager());
        showLayer(shownLayer - 1);
    };
    for (auto& button : layerButtons)
        addChildComponent(button);
    addAndMakeVisible(addLayerButton);
    addAndMakeVisible(removeLayerButton);
    for (auto* child : getChildren())
        if (auto* button = dynamic_cast<TextButton*>(child))
            button->setWantsKeyboardFocus(false);  // the keys stay with playback and the commands (docs/ux.md)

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

    const auto toShow = InstrumentPalette::find(plugin->edit, slot);
    const auto layers = InstrumentLayers::getAdded(toShow.isValid() ? toShow : plugin->state);
    if (oscillatorControls != nullptr && toShow == shown && layers == addedLayers)
        return;
    oscillatorControls.reset();  // before the values it refers to
    shownLayerParams.reset();
    shownParams.reset();
    shownLayer = toShow == shown ? jmin(shownLayer, layers.size()) : 0;
    shown = toShow;
    addedLayers = layers;
    auto& undo = plugin->edit.getUndoManager();
    if (shown.isValid()) {
        shownParams = std::make_unique<ChipInstrumentFx::OscParameters>();
        shownParams->referTo(shown, &undo);
    }
    if (shownLayer > 0) {
        shownLayerParams = std::make_unique<ChipInstrumentFx::LayerParameters>();
        shownLayerParams->referTo(addedLayers[shownLayer - 1], &undo);
    }
    oscillatorControls = std::make_unique<ChipOscillatorControls>(getLayerValues(), getInstrumentValues());
    addAndMakeVisible(*oscillatorControls);

    for (size_t i = 0; i < layerButtons.size(); ++i) {
        layerButtons[i].setVisible(i <= addedLayers.size());
        layerButtons[i].setToggleState(i == shownLayer, dontSendNotification);
    }
    addLayerButton.setEnabled(addedLayers.size() + 1 < layerButtons.size());
    removeLayerButton.setEnabled(shownLayer > 0);
    resized();
}

void ChipInstrumentUI::showLayer(size_t layer) {
    shownLayer = layer;
    oscillatorControls.reset();
    update();
}

ChipInstrumentFx::OscParameters& ChipInstrumentUI::getInstrumentValues() {
    return shownParams != nullptr ? *shownParams : instrument.oscParams;
}

ChipInstrumentFx::LayerValues& ChipInstrumentUI::getLayerValues() {
    if (shownLayerParams != nullptr)
        return *shownLayerParams;
    return getInstrumentValues();
}

ChipInstrumentPlugin* ChipInstrumentUI::instrumentPlugin() {
    return dynamic_cast<ChipInstrumentPlugin*>(plugin.get());
}

void ChipInstrumentUI::paint(Graphics& g) {
    g.setFont(Fonts::ui(Fonts::body));
    g.setColour(Colors::Theme::textPrimary);
    g.drawText("Layers", layersCaption, Justification::centredLeft, false);
}

void ChipInstrumentUI::resized() {
    auto area = getLocalBounds().reduced(marginX, marginY);
    // The instrument over its oscillators, the layers over what moves the one that is shown
    auto top = area.removeFromTop(choiceHeight);
    choice.setBounds(top.removeFromLeft(ChipOscillatorControls::getOscillatorsWidth()));
    top.removeFromLeft(Space::related);
    layersCaption = top.removeFromLeft(44);
    for (auto& button : layerButtons) {
        button.setBounds(top.removeFromLeft(choiceHeight));
        top.removeFromLeft(Space::tight);
    }
    top.removeFromLeft(Space::related);
    addLayerButton.setBounds(top.removeFromLeft(choiceHeight));
    top.removeFromLeft(Space::tight);
    removeLayerButton.setBounds(top.removeFromLeft(choiceHeight));
    area.removeFromTop(marginY);
    oscillatorControls->setBounds(area);
}

int ChipInstrumentUI::getMinimumHeight() const {
    return choiceHeight + oscillatorControls->getNeededHeight() + 3 * marginY;
}

REGISTER_PLUGIN_UI_ADAPTER(ChipInstrumentPlugin, ChipInstrumentUI)

}  // namespace MoTool::uZX
