#include "ChipOscillatorControls.h"
#include "ChipInstrument.h"

#include <initializer_list>

namespace MoTool::uZX {

ChipOscillatorControls::ChipOscillatorControls(ChipInstrumentFx::OscParameters& params)
    : toneGroup("toneGroup", "Tone")
    , noiseGroup("noiseGroup", "Noise")
    , envelopeGroup("envelopeGroup", "Envelope")
    , ampGroup("ampGroup", "Amp")
    , pitchGroup("pitchGroup", "Pitch")
    , vibratoGroup("vibratoGroup", "Vibrato")
    , tremoloGroup("tremoloGroup", "Tremolo")
    , toneOnButton(params.toneOn)
    , noiseOnButton(params.noiseOn)
    , envelopeOnButton(params.envelopeOn)
    , tonePitchSlider(params.tonePitch)
    , toneKeySlider(params.toneKeyFollow)
    , noisePitchSlider(params.noisePitch)
    , noisePeriodSlider(params.noisePeriod)
    , noiseKeySlider(params.noiseKeyFollow)
    , envelopePitchSlider(params.envelopePitch)
    , envelopeKeySlider(params.envelopeKeyFollow)
    , envelopeShapeBinding(envelopeShapeBox, makeResolveParamEndpoint(params.envelopeShape))
    , envelopeRestartButton(params.envelopeRestart)
    , ampLevelSlider(params.ampLevel)
    , adsrAttackSlider(params.ampAttack)
    , adsrDecaySlider(params.ampDecay)
    , adsrSustainSlider(params.ampSustain)
    , adsrReleaseSlider(params.ampRelease)
    , pitchDepthSlider(params.pitchDepth)
    , pitchAttackSlider(params.pitchAttack)
    , pitchDecaySlider(params.pitchDecay)
    , pitchSustainSlider(params.pitchSustain)
    , pitchReleaseSlider(params.pitchRelease)
    , vibratoRateSlider(params.vibratoRate)
    , vibratoDepthSlider(params.vibratoDepth)
    , vibratoDelaySlider(params.vibratoDelay)
    , tremoloRateSlider(params.tremoloRate)
    , tremoloDepthSlider(params.tremoloDepth)
{
    for (auto* component : std::initializer_list<Component*> {
             &toneGroup, &noiseGroup, &envelopeGroup, &toneOnButton, &noiseOnButton, &envelopeOnButton,
             &tonePitchSlider, &toneKeySlider, &noisePitchSlider, &noisePeriodSlider, &noiseKeySlider, &envelopePitchSlider,
             &envelopeKeySlider, &envelopeShapeBox, &envelopeRestartButton})
        addAndMakeVisible(component);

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
    const auto groupHeight = getGroupHeight();

    // Puts a group at the left of the row, as wide as its knobs in a line, and takes it and the gap after it
    // off the row
    const auto place = [groupHeight](Rectangle<int>& row, GroupComponent& group, std::initializer_list<Component*> knobs) {
        const auto bounds = row.removeFromLeft(getGroupWidth(static_cast<int>(knobs.size()))).withHeight(groupHeight);
        row.removeFromLeft(spacing);
        group.setBounds(bounds);

        auto area = bounds.reduced(groupPadding);
        area.removeFromTop(groupHeaderHeight);
        for (auto* knob : knobs) {
            knob->setBounds(area.removeFromLeft(knobSize));
            area.removeFromLeft(spacing);
        }
    };
    // A switch among knobs is as tall as a button, level with their middles
    const auto shrinkToButton = [](Component& button) {
        button.setBounds(button.getBounds().withHeight(knobSize).withSizeKeepingCentre(knobSize, buttonHeight));
    };

    // The oscillators at the left, one under another
    auto rows = getLocalBounds();
    auto column = rows.removeFromLeft(getOscillatorsWidth());
    rows.removeFromLeft(spacing);
    const auto nextRow = [groupHeight](Rectangle<int>& from) {
        const auto row = from.removeFromTop(groupHeight);
        from.removeFromTop(spacing);
        return row;
    };
    auto row = nextRow(column);
    place(row, toneGroup, {&toneOnButton, &tonePitchSlider, &toneKeySlider});
    row = nextRow(column);
    place(row, noiseGroup, {&noiseOnButton, &noisePitchSlider, &noisePeriodSlider, &noiseKeySlider});
    row = nextRow(column);
    place(row, envelopeGroup, {&envelopeOnButton, &envelopePitchSlider, &envelopeKeySlider});
    envelopeGroup.setBounds(envelopeGroup.getBounds().withWidth(getOscillatorsWidth()));
    auto shape = envelopeKeySlider.getBounds().translated(knobSize + spacing, 0).withWidth(2 * knobSize + spacing);
    envelopeShapeBox.setBounds(shape.removeFromTop(buttonHeight));
    shape.removeFromTop(spacing / 2);
    envelopeRestartButton.setBounds(shape.removeFromTop(buttonHeight));
    for (auto* button : {&toneOnButton, &noiseOnButton, &envelopeOnButton})
        shrinkToButton(*button);

    // The envelopes, each in a row of its own, and the LFOs in the third
    row = nextRow(rows);
    place(row, ampGroup,
          {&ampLevelSlider, &adsrAttackSlider, &adsrDecaySlider, &adsrSustainSlider, &adsrReleaseSlider});
    row = nextRow(rows);
    place(row, pitchGroup,
          {&pitchDepthSlider, &pitchAttackSlider, &pitchDecaySlider, &pitchSustainSlider, &pitchReleaseSlider});
    row = nextRow(rows);
    place(row, vibratoGroup, {&vibratoRateSlider, &vibratoDepthSlider, &vibratoDelaySlider});
    place(row, tremoloGroup, {&tremoloRateSlider, &tremoloDepthSlider});
}

}  // namespace MoTool::uZX
