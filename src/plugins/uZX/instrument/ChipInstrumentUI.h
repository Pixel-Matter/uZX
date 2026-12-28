#pragma once

#include <JuceHeader.h>
#include "ChipInstrumentPlugin.h"
#include "ChipOscillatorControls.h"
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
    /** The choice of an instrument, and the rows of knobs: a track's row in the Player is no lower. */
    int getMinimumHeight() const override;

    ChipInstrumentPlugin* instrumentPlugin();

    /** The MPE switch. */
    juce::Component* getTitleBarControl() override { return &mpeButton; }

private:
    /** The switch of ChipInstrumentFx::StaticParams::mpe, lit for MPE: the app's toggle, as small as a
        device's title bar and with its lettering. It follows the state, so an undo shows on it. */
    struct MpeButton : ToggleButton
    {
        MpeButton(ChipInstrumentPlugin& device, ParameterValue<bool>& mode);
        void paintButton(Graphics& g, bool highlighted, bool down) override;
    };

    /** Shows the instrument that the device is to show (ChipInstrumentPlugin::getShownSlot): its knobs, and which
        of the project's it is. */
    void update();

    static constexpr int marginX = 8, marginY = 4, choiceHeight = 20;

    ChipInstrumentFx& instrument;

    InstrumentChoices choices {plugin->edit};
    ComboBox choice;
    ValueTree shown;  // the instrument of the palette whose values the knobs set; invalid for the device's own
    std::unique_ptr<ChipInstrumentFx::OscParameters> shownParams;  // its values, which the knobs refer to
    std::unique_ptr<ChipOscillatorControls> oscillatorControls;
    MpeButton mpeButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChipInstrumentUI)
};

}  // namespace MoTool::uZX
