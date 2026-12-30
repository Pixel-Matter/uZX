#pragma once

#include <JuceHeader.h>
#include "ChipInstrument.h"
#include "LayerPanButtons.h"
#include "ModifierControls.h"
#include "../../../gui/common/BarSlider.h"
#include "../../../gui/common/EnvelopeShapes.h"
#include "../../../gui/common/LabeledSlider.h"
#include "../../../gui/common/ToggleButton.h"

namespace MoTool::uZX {

//==============================================================================
/** How the notes of an instrument go with each other: one or many at a time, and the glide between them. */
class VoiceControls : public Component {
public:
    explicit VoiceControls(ChipInstrumentFx::OscParameters& instrument);

    void resized() override;

    static constexpr int getNeededWidth() { return modeWidth + gap + glideWidth; }

private:
    static constexpr int modeWidth = 72, glideWidth = 96, gap = 4;

    ComboBox modeBox;
    ComboBoxParamEndpointBinding modeBinding;
    BarSlider glideBar;
    SliderParamEndpointBinding glideBinding;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VoiceControls)
};

//==============================================================================
/**
    The controls of one layer: its tone, noise and envelope oscillators at the left, and at the right its amp and
    pitch envelopes.
*/
class ChipOscillatorControls : public Component {
public:
    /** A value with an automatable parameter is set through it. */
    ChipOscillatorControls(ChipInstrumentFx::LayerValues& layer, UndoManager&, std::function<void(int)> showModifier);

    /** The layer's pan, for the owner to place beside the choice of layers. */
    LayerPanButtons pan;
    /** What else sets the layer's parameters, which the controls show. */
    ModulatedControls modulated;

    void paint(Graphics& g) override;
    void resized() override;

    /** The room the groups take, as resized() places them: as wide as the widest rows, and all the rows. */
    static constexpr int getNeededWidth() {
        return getOscillatorsWidth() + spacing + getRightWidth();
    }
    /** The room of the oscillators at the left, a group each. The envelope's shape takes that of two knobs. */
    static constexpr int getOscillatorsWidth() { return getGroupWidth(5); }
    /** The room under the envelopes, for what moves all the layers. */
    Rectangle<int> getFreeArea() const;
    int getNeededHeight() const { return numRows * getGroupHeight() + (numRows - 1) * spacing; }

private:
    static constexpr int knobSize = 32, spacing = 8, groupPadding = 8, groupHeaderHeight = spacing;
    static constexpr int buttonHeight = 18, oneShotWidth = 54, oneShotHeight = 14;
    static constexpr int numRows = 3;
    static constexpr int getRightWidth() { return getGroupWidth(6); }  // of an envelope
    static constexpr int getGroupWidth(int knobs) { return groupPadding * 2 + (knobSize + spacing) * knobs - spacing; }
    int getGroupHeight() const { return groupHeaderHeight + groupPadding * 2 + knobSize + ampLevelSlider.getLabelHeight(); }

    GroupComponent toneGroup, noiseGroup, envelopeGroup;
    GroupComponent ampGroup;
    GroupComponent pitchGroup;

    ToggleButton toneOnButton, noiseOnButton, envelopeOnButton;
    LabeledSlider tonePitchSlider, toneDetuneSlider;
    LabeledSlider noisePitchSlider, noisePeriodSlider;
    LabeledSlider envelopePitchSlider, envelopeDetuneSlider;
    EnvelopeShapeBox envelopeShapeBox;
    ComboBoxParamEndpointBinding envelopeShapeBinding;
    ToggleButton envelopeRestartButton;

    LabeledSlider ampLevelSlider;
    LabeledSlider adsrAttackSlider, adsrHoldSlider, adsrDecaySlider, adsrSustainSlider, adsrReleaseSlider;
    LabeledSlider pitchDepthSlider;
    LabeledSlider pitchAttackSlider, pitchHoldSlider, pitchDecaySlider, pitchSustainSlider, pitchReleaseSlider;
    SmallToggleButton ampOneShotButton, pitchOneShotButton;  // beside the titles of their groups

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChipOscillatorControls)
};

}  // namespace MoTool::uZX
