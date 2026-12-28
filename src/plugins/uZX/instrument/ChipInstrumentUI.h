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
class ChipInstrumentUI : public PluginDeviceUI {
public:
    ChipInstrumentUI(tracktion::Plugin::Ptr pluginPtr);

    void paint(Graphics& g) override;
    void resized() override;
    /** The choices of an instrument and a layer, and the rows of knobs: a track's row in the Player is no lower. */
    int getMinimumHeight() const override;

    ChipInstrumentPlugin* instrumentPlugin();

    /** The MPE switch. */
    juce::Component* getTitleBarControl() override { return &mpeButton; }
    /** The Player shows no frames and no modifiers. */
    void showForPlayer() override;

private:
    /** The switch of ChipInstrumentFx::StaticParams::mpe, lit for MPE: the app's toggle, as small as a
        device's title bar and with its lettering. It follows the state, so an undo shows on it. */
    struct MpeButton : ToggleButton
    {
        MpeButton(ChipInstrumentPlugin& device, ParameterValue<bool>& mode);
        void paintButton(Graphics& g, bool highlighted, bool down) override;
    };

    /** Shows the instrument that the device is to show (ChipInstrumentPlugin::getShownSlot): which of the
        project's it is, its layers, and the knobs of the one that is chosen. */
    void update();
    void showLayer(size_t layer);
    void updateModifiers();
    /** Shows a modifier beside the knobs, by its number, or none. Which one is this view's alone. */
    void showModifier(int number);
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
    ValueTree shown;  // the instrument of the palette whose values the knobs set; invalid for the device's own
    std::unique_ptr<ChipInstrumentFx::OscParameters> shownParams;  // its values, which the knobs refer to

    // The layers are chosen by number. Which one is shown is this view's alone
    std::array<TextButton, ChipPatch::maxLayers> layerButtons;
    Rectangle<int> layersCaption;
    TextButton addLayerButton {"+"}, removeLayerButton {String::fromUTF8("−")};
    std::vector<ValueTree> addedLayers;  // of the instrument that is shown: InstrumentLayers::getAdded
    size_t shownLayer = 0;
    std::unique_ptr<ChipInstrumentFx::LayerParameters> shownLayerParams;  // the values of one of addedLayers

    std::unique_ptr<ChipOscillatorControls> oscillatorControls;
    ModifierList modifierList {plugin->edit.getUndoManager()};
    std::unique_ptr<ModifierEditor> modifierEditor;  // of the one that is chosen
    int shownModifier = 0;
    TextButton framesButton {"Frames"};
    FramesView frames {plugin->edit.getUndoManager()};
    MpeButton mpeButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChipInstrumentUI)
};

}  // namespace MoTool::uZX
