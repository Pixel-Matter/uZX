#pragma once

#include <JuceHeader.h>
#include <array>
#include <memory>
#include <vector>
#include "ChipInstrumentPlugin.h"
#include "ChipOscillatorControls.h"
#include "FramesView.h"
#include "ModifierControls.h"
#include "../../../gui/common/ToggleButton.h"
#include "../../../gui/devices/PluginDeviceUI.h"
#include "../../../viewmodels/InstrumentChoices.h"

namespace MoTool::uZX {

namespace te = tracktion;

//==============================================================================
// ChipInstrumentUI
//==============================================================================
class ChipInstrumentUI : public PluginDeviceUI, private ValueTree::Listener, private AsyncUpdater {
public:
    ChipInstrumentUI(tracktion::Plugin::Ptr pluginPtr);
    ~ChipInstrumentUI() override;

    void paint(Graphics& g) override;
    void resized() override;
    /** The choices of an instrument and a layer, and the rows of knobs: a track's row in the Player is no lower. */
    int getMinimumHeight() const override;

    ChipInstrumentPlugin* instrumentPlugin();

    /** The MPE switch. */
    juce::Component* getTitleBarControl() override { return &mpeButton; }
    /** The Player shows no voice controls, no frames and no modifiers. */
    void showForPlayer() override;

private:
    /** Shows the instrument that the device is to show (ChipInstrumentPlugin::getShownSlot): which of the
        project's it is, its layers, and the knobs of the one that is chosen. */
    void update();
    void showLayer(size_t layer);
    void updateModifiers();
    /** Something of the instrument that is shown has changed. The knobs follow their own values; this is for what
        moves those: modifiers, their routes, and steps. */
    void instrumentChanged(const ValueTree& part);
    void valueTreePropertyChanged(ValueTree& tree, const Identifier&) override { instrumentChanged(tree); }
    void valueTreeChildAdded(ValueTree&, ValueTree& child) override { instrumentChanged(child); }
    void valueTreeChildRemoved(ValueTree&, ValueTree& child, int) override { instrumentChanged(child); }
    void valueTreeRedirected(ValueTree&) override {}
    void handleAsyncUpdate() override;
    /** Shows a modifier beside the knobs, by its number, or none. Which one is this view's alone. */
    void showModifier(int number);
    /** showModifier() for a menu's item, which can outlive this. */
    std::function<void(int)> getModifierShower();
    /** Shows the frames at the right, or none. */
    void showFrames(bool shown);
    /** Makes the device as wide as what it shows. */
    void updateWidth();
    ValueTree getShownState() const { return shown.isValid() ? shown : plugin->state; }  // of the instrument that is shown
    ChipInstrumentFx::OscParameters& getInstrumentValues();
    ChipInstrumentFx::LayerValues& getLayerValues();  // of the layer that is shown

    static constexpr int marginX = 8, marginY = 4, choiceHeight = 20;

    ChipInstrumentFx& instrument;

    InstrumentChoices choices {plugin->edit};
    ComboBox choice;
    ValueTree watched;  // the instrument that is shown, listened to
    ValueTree shown;  // the instrument of the palette whose values the knobs set; invalid for the device's own
    std::unique_ptr<ChipInstrumentFx::OscParameters> shownParams;  // its values, which the knobs refer to

    // The layers are chosen by number. Which one is shown is this view's alone
    std::array<TextButton, ChipPatch::maxLayers> layerButtons;
    Rectangle<int> layersCaption, panCaption;
    TextButton addLayerButton {"+"}, removeLayerButton {String::fromUTF8("−")};
    std::vector<ValueTree> addedLayers;  // of the instrument that is shown: InstrumentLayers::getAdded
    size_t shownLayer = 0;
    std::unique_ptr<ChipInstrumentFx::LayerParameters> shownLayerParams;  // the values of one of addedLayers

    std::unique_ptr<VoiceControls> voiceControls;  // none in the Player, whose rows have no room to spare
    bool showsVoices = true;
    std::unique_ptr<ChipOscillatorControls> oscillatorControls;
    ModifierList modifierList {plugin->edit.getUndoManager()};
    std::unique_ptr<ModifierEditor> modifierEditor;  // of the one that is chosen
    int shownModifier = 0;
    TextButton framesButton {"Frames"};
    FramesView frames {plugin->edit.getUndoManager()};
    SmallToggleButton mpeButton;  // ChipInstrumentFx::StaticParams::mpe, lit for MPE

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChipInstrumentUI)
};

}  // namespace MoTool::uZX
