#include "ChipInstrumentUI.h"
#include "InstrumentLayers.h"
#include "../../../gui/common/LookAndFeel.h"
#include "../../../gui/devices/PluginUIAdapterRegistry.h"

namespace te = tracktion;

namespace MoTool::uZX {

//==============================================================================
// ChipInstrumentUI
//==============================================================================
ChipInstrumentUI::ChipInstrumentUI(tracktion::Plugin::Ptr pluginPtr)
    : PluginDeviceUI(pluginPtr)
    , instrument(instrumentPlugin()->instrument)
    , mpeButton(*instrumentPlugin(), instrument.staticParams.mpe)
{
    jassert(pluginPtr != nullptr);
    mpeButton.setSize(30, 12);

    choice.setTooltip("The instrument to edit and play");
    choice.setWantsKeyboardFocus(false);
    choice.onChange = [this] { instrumentPlugin()->showSlot(choice.getSelectedId() - 1); };
    addAndMakeVisible(choice);

    for (size_t i = 0; i < layerButtons.size(); ++i) {
        layerButtons[i].setButtonText(String(i + 1));
        layerButtons[i].setTooltip("Show layer " + String(i + 1));
        layerButtons[i].onClick = [this, i] { showLayer(i); };
    }
    addLayerButton.setTooltip("Add a copy of this layer");
    addLayerButton.onClick = [this] {
        const auto last = addedLayers.size() + 1;
        InstrumentLayers::add(getShownState(), shownLayer, plugin->edit.getUndoManager());
        showLayer(last);
    };
    removeLayerButton.setTooltip("Remove this layer");
    removeLayerButton.onClick = [this] {
        const auto removed = addedLayers[shownLayer - 1];
        InstrumentLayers::remove(removed, plugin->edit.getUndoManager());
        showLayer(shownLayer - 1);
    };
    framesButton.setTooltip("Show the layer frame by frame");
    framesButton.onClick = [this] {
        const bool toShow = ! frames.isVisible();
        plugin->state.setProperty(IDs::framesShown, toShow, nullptr);  // how it is looked at, so no undo step
        showFrames(toShow);
    };
    modifierList.onChoose = [this](int number) { showModifier(number == shownModifier ? 0 : number); };
    for (auto& button : layerButtons)
        addChildComponent(button);
    addAndMakeVisible(framesButton);
    addChildComponent(frames);
    addAndMakeVisible(addLayerButton);
    addAndMakeVisible(removeLayerButton);
    addAndMakeVisible(modifierList);
    for (auto* child : getChildren())
        if (auto* button = dynamic_cast<TextButton*>(child))
            button->setWantsKeyboardFocus(false);  // the keys stay with playback and the commands (docs/ux.md)

    choices.onChange = [this] { update(); };
    watched.addListener(this);
    update();

    setSize(0, 360);
    showFrames(plugin->state[IDs::framesShown]);
}

ChipInstrumentUI::~ChipInstrumentUI() {
    watched.removeListener(this);
}

void ChipInstrumentUI::instrumentChanged(const ValueTree& part) {
    if (InstrumentLayers::isPart(part))
        triggerAsyncUpdate();
}

void ChipInstrumentUI::handleAsyncUpdate() {
    oscillatorControls->modulated.update(getShownState(), InstrumentLayers::getLayer(getShownState(), shownLayer));
    updateModifiers();
}

void ChipInstrumentUI::showForPlayer() {
    showsVoices = false;
    voiceControls.reset();
    framesButton.setVisible(false);
    modifierList.setVisible(false);
    showFrames(false);
}

void ChipInstrumentUI::showModifier(int number) {
    const auto modifier = InstrumentModifiers::find(getShownState(), number);
    shownModifier = modifier.isValid() ? number : 0;
    modifierEditor.reset();
    if (modifier.isValid()) {
        modifierEditor = std::make_unique<ModifierEditor>(modifier, plugin->edit.getUndoManager(), getModifierShower());
        addAndMakeVisible(*modifierEditor);
    }
    modifierList.show(getShownState(), shownModifier);
    updateWidth();
    resized();
}

std::function<void(int)> ChipInstrumentUI::getModifierShower() {
    return [ui = SafePointer<ChipInstrumentUI>(this)](int number) {
        if (ui != nullptr)
            ui->showModifier(number);
    };
}

void ChipInstrumentUI::showFrames(bool toShow) {
    frames.setVisible(toShow);
    framesButton.setToggleState(toShow, dontSendNotification);
    updateWidth();
}

void ChipInstrumentUI::updateWidth() {
    setSize(ChipOscillatorControls::getNeededWidth() + 2 * marginX
                + (modifierEditor != nullptr ? ModifierEditor::getNeededWidth() + marginX : 0)
                + (frames.isVisible() ? FramesView::getNeededWidth() + marginX : 0),
            getHeight());
}

void ChipInstrumentUI::update() {
    const int slot = instrumentPlugin()->getShownSlot();
    choice.clear(dontSendNotification);
    for (const auto& each : choices.get())
        choice.addItem(String(each.slot) + "  " + each.name, each.slot + 1);
    choice.setSelectedId(slot + 1, dontSendNotification);

    const auto toShow = InstrumentPalette::find(plugin->edit, slot);
    const auto layers = InstrumentLayers::getAdded(toShow.isValid() ? toShow : plugin->state);
    const bool sameInstrument = toShow == shown;
    if (oscillatorControls != nullptr && sameInstrument && layers == addedLayers) {
        updateModifiers();
        return;
    }
    voiceControls.reset();  // before the values they refer to
    oscillatorControls.reset();
    shownLayerParams.reset();
    shownParams.reset();
    shownLayer = sameInstrument ? jmin(shownLayer, layers.size()) : 0;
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
    if (showsVoices) {
        voiceControls = std::make_unique<VoiceControls>(getInstrumentValues());
        addAndMakeVisible(*voiceControls);
    }
    oscillatorControls = std::make_unique<ChipOscillatorControls>(getLayerValues(), undo, getModifierShower());
    addAndMakeVisible(*oscillatorControls, 0);  // at the back: the modifiers' list lies over its free area
    addAndMakeVisible(oscillatorControls->pan);

    for (size_t i = 0; i < layerButtons.size(); ++i) {
        layerButtons[i].setVisible(i <= addedLayers.size());
        layerButtons[i].setToggleState(i == shownLayer, dontSendNotification);
    }
    addLayerButton.setEnabled(addedLayers.size() + 1 < layerButtons.size());
    removeLayerButton.setEnabled(shownLayer > 0);
    frames.show(getShownState(), shownLayer);
    if (! sameInstrument)
        showModifier(0);
    watched = getShownState();
    handleAsyncUpdate();
    resized();
}

void ChipInstrumentUI::updateModifiers() {
    if (shownModifier != 0 && ! InstrumentModifiers::find(getShownState(), shownModifier).isValid())
        showModifier(0);  // it is removed
    modifierList.show(getShownState(), shownModifier);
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
    g.drawText("Pan", panCaption, Justification::centredLeft, false);
}

void ChipInstrumentUI::resized() {
    auto area = getLocalBounds().reduced(marginX, marginY);
    if (frames.isVisible()) {
        frames.setBounds(area.removeFromRight(FramesView::getNeededWidth()));
        area.removeFromRight(marginX);
    }
    if (modifierEditor != nullptr) {
        modifierEditor->setBounds(area.removeFromRight(ModifierEditor::getNeededWidth()));
        area.removeFromRight(marginX);
    }
    // The instrument and how its notes go together, and under them its layers, over the controls of the one shown.
    // Without the voices, all in one row
    constexpr int captionWidth = 40, panCaptionWidth = 26, step = choiceHeight + 1;
    const int panWidth = LayerPanButtons::getNeededWidth(choiceHeight);
    const int layersWidth = captionWidth + ((int) layerButtons.size() + 2) * step + Space::tight + Space::related
                            + panCaptionWidth + panWidth;
    const int secondColumn = area.getX() + ChipOscillatorControls::getOscillatorsWidth() + Space::related;
    auto top = area.removeFromTop(choiceHeight);
    if (voiceControls != nullptr) {
        choice.setBounds(top.withRight(secondColumn - Space::related));
        voiceControls->setBounds(top.withLeft(secondColumn).withWidth(VoiceControls::getNeededWidth()));
        area.removeFromTop(marginY);
        top = area.removeFromTop(choiceHeight);
        framesButton.setBounds(top.removeFromRight(50));
    } else {
        choice.setBounds(top.removeFromLeft(top.getWidth() - layersWidth - Space::related));
        top.removeFromLeft(Space::related);
    }
    layersCaption = top.removeFromLeft(captionWidth);
    for (auto& button : layerButtons)
        button.setBounds(top.removeFromLeft(step).withWidth(choiceHeight));
    top.removeFromLeft(Space::tight);
    for (auto* button : {&addLayerButton, &removeLayerButton})
        button->setBounds(top.removeFromLeft(step).withWidth(choiceHeight));
    top.setLeft(jmax(top.getX() + Space::related, secondColumn));
    panCaption = top.removeFromLeft(panCaptionWidth);
    oscillatorControls->pan.setBounds(top.removeFromLeft(panWidth));
    area.removeFromTop(marginY);
    oscillatorControls->setBounds(area);
    modifierList.setBounds(oscillatorControls->getFreeArea() + area.getPosition());
}

int ChipInstrumentUI::getMinimumHeight() const {
    return jmax((voiceControls != nullptr ? choiceHeight + marginY : 0) + choiceHeight
                    + oscillatorControls->getNeededHeight() + 3 * marginY,
                frames.isVisible() ? FramesView::getNeededHeight() + 2 * marginY : 0);
}

REGISTER_PLUGIN_UI_ADAPTER(ChipInstrumentPlugin, ChipInstrumentUI)

}  // namespace MoTool::uZX
