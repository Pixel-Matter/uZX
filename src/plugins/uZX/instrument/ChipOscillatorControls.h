#pragma once

#include <JuceHeader.h>
#include "ChipInstrument.h"
#include "../../../gui/common/LabeledSlider.h"

namespace MoTool::uZX {

//==============================================================================
/**
    A component containing the amp and pitch envelope, vibrato and tremolo controls for a single oscillator.
    This component can be reused for multiple oscillators.
*/
class ChipOscillatorControls : public Component {
public:
    ChipOscillatorControls(tracktion::Plugin::Ptr plugin,
                           ChipInstrumentFx::OscParameters& params,
                           int oscNumber);

    void paint(Graphics& g) override;
    void resized() override;

    /** The room the groups take, as resized() places them: as wide as the widest row, and all the rows. */
    static constexpr int getNeededWidth() { return jmax(getGroupWidth(5), getGroupWidth(3) + spacing + getGroupWidth(2)); }
    int getNeededHeight() const { return numRows * getGroupHeight() + (numRows - 1) * spacing; }

private:
    static constexpr int knobSize = 32, spacing = 8, groupPadding = 8, groupHeaderHeight = spacing;
    static constexpr int numRows = 3;
    static constexpr int getGroupWidth(int knobs) { return groupPadding * 2 + (knobSize + spacing) * knobs - spacing; }
    int getGroupHeight() const { return groupHeaderHeight + groupPadding * 2 + knobSize + ampLevelSlider.getLabelHeight(); }

    GroupComponent ampGroup;
    GroupComponent pitchGroup;
    GroupComponent vibratoGroup;
    GroupComponent tremoloGroup;

    LabeledSlider ampLevelSlider;
    LabeledSlider adsrAttackSlider, adsrDecaySlider, adsrSustainSlider, adsrReleaseSlider;
    LabeledSlider pitchDepthSlider;
    LabeledSlider pitchAttackSlider, pitchDecaySlider, pitchSustainSlider, pitchReleaseSlider;
    LabeledSlider vibratoRateSlider, vibratoDepthSlider, vibratoDelaySlider;
    LabeledSlider tremoloRateSlider, tremoloDepthSlider;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChipOscillatorControls)
};

}  // namespace MoTool::uZX
