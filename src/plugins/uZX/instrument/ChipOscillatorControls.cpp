#include "ChipOscillatorControls.h"
#include "ChipInstrument.h"

#include <initializer_list>

namespace MoTool::uZX {

ChipOscillatorControls::ChipOscillatorControls(tracktion::Plugin::Ptr plugin,
                                               ChipInstrumentFx::OscParameters& params,
                                               int oscNumber)
    : ampGroup("ampGroup", "Amp")
    , pitchGroup("pitchGroup", "Pitch")
    , vibratoGroup("vibratoGroup", "Vibrato")
    , tremoloGroup("tremoloGroup", "Tremolo")
    , ampLevelSlider(*plugin, params.ampLevel)
    , adsrAttackSlider(*plugin, params.ampAttack)
    , adsrDecaySlider(*plugin, params.ampDecay)
    , adsrSustainSlider(*plugin, params.ampSustain)
    , adsrReleaseSlider(*plugin, params.ampRelease)
    , pitchDepthSlider(*plugin, params.pitchDepth)
    , pitchAttackSlider(*plugin, params.pitchAttack)
    , pitchDecaySlider(*plugin, params.pitchDecay)
    , pitchSustainSlider(*plugin, params.pitchSustain)
    , pitchReleaseSlider(*plugin, params.pitchRelease)
    , vibratoRateSlider(*plugin, params.vibratoRate)
    , vibratoDepthSlider(*plugin, params.vibratoDepth)
    , vibratoDelaySlider(*plugin, params.vibratoDelay)
    , tremoloRateSlider(*plugin, params.tremoloRate)
    , tremoloDepthSlider(*plugin, params.tremoloDepth)
{
    addAndMakeVisible(ampGroup);
    addAndMakeVisible(pitchGroup);
    addAndMakeVisible(vibratoGroup);
    addAndMakeVisible(tremoloGroup);

    addAndMakeVisible(ampLevelSlider);
    addAndMakeVisible(adsrAttackSlider);
    addAndMakeVisible(adsrDecaySlider);
    addAndMakeVisible(adsrSustainSlider);
    addAndMakeVisible(adsrReleaseSlider);

    addAndMakeVisible(pitchDepthSlider);
    addAndMakeVisible(pitchAttackSlider);
    addAndMakeVisible(pitchDecaySlider);
    addAndMakeVisible(pitchSustainSlider);
    addAndMakeVisible(pitchReleaseSlider);

    addAndMakeVisible(vibratoRateSlider);
    addAndMakeVisible(vibratoDepthSlider);
    addAndMakeVisible(vibratoDelaySlider);

    addAndMakeVisible(tremoloRateSlider);
    addAndMakeVisible(tremoloDepthSlider);
}

void ChipOscillatorControls::paint(Graphics&) {
    // Nothing to paint, groups handle their own rendering
}

void ChipOscillatorControls::resized() {
    static constexpr int knobSize = 32;
    static constexpr int spacing = 8;
    static constexpr int groupPadding = 8;
    static constexpr int groupHeaderHeight = spacing;

    const auto groupHeight = groupHeaderHeight + groupPadding * 2 + knobSize + ampLevelSlider.getLabelHeight();

    // Puts a group at the left of the row, as wide as its knobs in a line, and takes it and the gap after it
    // off the row
    const auto place = [groupHeight](Rectangle<int>& row, GroupComponent& group,
                                     std::initializer_list<LabeledSlider*> knobs) {
        const auto width = groupPadding * 2 + (knobSize + spacing) * static_cast<int>(knobs.size()) - spacing;
        const auto bounds = row.removeFromLeft(width).withHeight(groupHeight);
        row.removeFromLeft(spacing);
        group.setBounds(bounds);

        auto area = bounds.reduced(groupPadding);
        area.removeFromTop(groupHeaderHeight);
        for (auto* knob : knobs) {
            knob->setBounds(area.removeFromLeft(knobSize));
            area.removeFromLeft(spacing);
        }
    };

    // The envelopes in the first row, the LFOs in the second
    auto rows = getLocalBounds();
    auto row = rows.removeFromTop(groupHeight);
    place(row, ampGroup,
          {&ampLevelSlider, &adsrAttackSlider, &adsrDecaySlider, &adsrSustainSlider, &adsrReleaseSlider});
    place(row, pitchGroup,
          {&pitchDepthSlider, &pitchAttackSlider, &pitchDecaySlider, &pitchSustainSlider, &pitchReleaseSlider});

    rows.removeFromTop(spacing);
    row = rows.removeFromTop(groupHeight);
    place(row, vibratoGroup, {&vibratoRateSlider, &vibratoDepthSlider, &vibratoDelaySlider});
    place(row, tremoloGroup, {&tremoloRateSlider, &tremoloDepthSlider});
}

}  // namespace MoTool::uZX
