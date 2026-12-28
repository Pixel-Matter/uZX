#pragma once

#include <JuceHeader.h>
#include "ChipInstrument.h"
#include "../../../gui/common/LabeledSlider.h"
#include "../../../gui/common/ToggleButton.h"

namespace MoTool::uZX {

//==============================================================================
/**
    The controls of one layer: its tone, noise and envelope oscillators at the left, and at the right its amp and
    pitch envelopes.
*/
class ChipOscillatorControls : public Component {
public:
    /** A value with an automatable parameter is set through it. */
    explicit ChipOscillatorControls(ChipInstrumentFx::LayerValues& layer);

    void paint(Graphics& g) override;
    void resized() override;

    /** The room the groups take, as resized() places them: as wide as the widest rows, and all the rows. */
    static constexpr int getNeededWidth() {
        return getOscillatorsWidth() + spacing + getRightWidth();
    }
    /** The room of the oscillators at the left. The envelope's shape takes that of two knobs. */
    static constexpr int getOscillatorsWidth() { return getGroupWidth(5); }
    /** The room under the envelopes, for what moves all the layers. */
    Rectangle<int> getFreeArea() const;
    int getNeededHeight() const { return numRows * getGroupHeight() + (numRows - 1) * spacing; }

private:
    static constexpr int knobSize = 32, spacing = 8, groupPadding = 8, groupHeaderHeight = spacing;
    static constexpr int buttonHeight = 18;
    static constexpr int numRows = 3;
    static constexpr int getRightWidth() { return 224; }  // the envelopes', with room for the modifiers' names
    static constexpr int getGroupWidth(int knobs) { return groupPadding * 2 + (knobSize + spacing) * knobs - spacing; }
    int getGroupHeight() const { return groupHeaderHeight + groupPadding * 2 + knobSize + ampLevelSlider.getLabelHeight(); }

    GroupComponent toneGroup, noiseGroup, envelopeGroup;
    GroupComponent ampGroup;
    GroupComponent pitchGroup;

    ToggleButton toneOnButton, noiseOnButton, envelopeOnButton;
    LabeledSlider tonePitchSlider, toneKeySlider;
    LabeledSlider noisePitchSlider, noisePeriodSlider, noiseKeySlider;
    LabeledSlider envelopePitchSlider, envelopeKeySlider;
    ComboBox envelopeShapeBox;
    ComboBoxParamEndpointBinding envelopeShapeBinding;
    ToggleButton envelopeRestartButton;

    LabeledSlider ampLevelSlider;
    LabeledSlider adsrAttackSlider, adsrDecaySlider, adsrSustainSlider, adsrReleaseSlider;
    LabeledSlider pitchDepthSlider;
    LabeledSlider pitchAttackSlider, pitchDecaySlider, pitchSustainSlider, pitchReleaseSlider;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChipOscillatorControls)
};

}  // namespace MoTool::uZX
