#include "ChipOscillatorControls.h"
#include "ChipInstrument.h"

#include <initializer_list>

namespace MoTool::uZX {

VoiceControls::VoiceControls(ChipInstrumentFx::OscParameters& instrument)
    : modeBinding(modeBox, makeResolveParamEndpoint(instrument.voiceMode))
    , glideBinding(glideBar, makeResolveParamEndpoint(instrument.glide))
{
    modeBox.setTooltip("Poly: notes sound side by side. Mono: a note ends the one before it. Legato: a note struck while "
                       "another key is held goes on with that one's sound");
    modeBox.setWantsKeyboardFocus(false);  // the keys stay with playback and the commands (docs/ux.md)
    glideBar.caption = "Glide ";
    glideBar.setTooltip("In Mono and Legato, the time the pitch takes from the note before to the new one");
    addAndMakeVisible(modeBox);
    addAndMakeVisible(glideBar);
}

void VoiceControls::resized() {
    auto area = getLocalBounds();
    modeBox.setBounds(area.removeFromLeft(modeWidth));
    area.removeFromLeft(gap);
    glideBar.setBounds(area.removeFromLeft(glideWidth));
}

//==============================================================================
ChipOscillatorControls::ChipOscillatorControls(ChipInstrumentFx::LayerValues& layer, UndoManager& undo,
                                               std::function<void(int)> showModifier)
    : modulated(undo, std::move(showModifier))
    , toneGroup("toneGroup", "Tone")
    , noiseGroup("noiseGroup", "Noise")
    , envelopeGroup("envelopeGroup", "Envelope")
    , ampGroup("ampGroup", "Amp")
    , pitchGroup("pitchGroup", "Pitch")
    , toneOnButton(layer.toneOn)
    , noiseOnButton(layer.noiseOn)
    , envelopeOnButton(layer.envelopeOn)
    , tonePitchSlider(layer.tonePitch)
    , toneKeySlider(layer.toneKeyFollow)
    , noisePitchSlider(layer.noisePitch)
    , noisePeriodSlider(layer.noisePeriod)
    , noiseKeySlider(layer.noiseKeyFollow)
    , envelopePitchSlider(layer.envelopePitch)
    , envelopeKeySlider(layer.envelopeKeyFollow)
    , envelopeShapeBinding(envelopeShapeBox, makeResolveParamEndpoint(layer.envelopeShape))
    , envelopeRestartButton(layer.envelopeRestart)
    , ampLevelSlider(layer.ampLevel)
    , adsrAttackSlider(layer.ampAttack)
    , adsrHoldSlider(layer.ampHold)
    , adsrDecaySlider(layer.ampDecay)
    , adsrSustainSlider(layer.ampSustain)
    , adsrReleaseSlider(layer.ampRelease)
    , pitchDepthSlider(layer.pitchDepth)
    , pitchAttackSlider(layer.pitchAttack)
    , pitchHoldSlider(layer.pitchHold)
    , pitchDecaySlider(layer.pitchDecay)
    , pitchSustainSlider(layer.pitchSustain)
    , pitchReleaseSlider(layer.pitchRelease)
    , ampOneShotButton(layer.ampOneShot)
    , pitchOneShotButton(layer.pitchOneShot)
{
    for (auto* component : std::initializer_list<Component*> {
             &toneGroup, &noiseGroup, &envelopeGroup, &toneOnButton, &noiseOnButton, &envelopeOnButton,
             &tonePitchSlider, &toneKeySlider, &noisePitchSlider, &noisePeriodSlider, &noiseKeySlider, &envelopePitchSlider,
             &envelopeKeySlider, &envelopeShapeBox, &envelopeRestartButton})
        addAndMakeVisible(component);

    addAndMakeVisible(ampGroup);
    addAndMakeVisible(pitchGroup);

    addAndMakeVisible(ampLevelSlider);
    addAndMakeVisible(adsrAttackSlider);
    addAndMakeVisible(adsrHoldSlider);
    addAndMakeVisible(adsrDecaySlider);
    addAndMakeVisible(adsrSustainSlider);
    addAndMakeVisible(adsrReleaseSlider);

    addAndMakeVisible(pitchDepthSlider);
    addAndMakeVisible(pitchAttackSlider);
    addAndMakeVisible(pitchHoldSlider);
    addAndMakeVisible(pitchDecaySlider);
    addAndMakeVisible(pitchSustainSlider);
    addAndMakeVisible(pitchReleaseSlider);
    for (auto* button : {&ampOneShotButton, &pitchOneShotButton}) {
        button->setTooltip("Play the envelope to its end, however long the key is held");
        addAndMakeVisible(button);
    }

    for (auto* child : getChildren())
        if (auto* knob = dynamic_cast<LabeledSlider*>(child))
            modulated.add(knob->getBinding());
    for (auto* button : {&toneOnButton, &noiseOnButton, &envelopeOnButton})
        modulated.add(button->getBinding());
    modulated.add(envelopeShapeBinding);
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

    // The envelopes, each in a row of its own. The third is free (getFreeArea)
    row = nextRow(rows);
    place(row, ampGroup,
          {&ampLevelSlider, &adsrAttackSlider, &adsrHoldSlider, &adsrDecaySlider, &adsrSustainSlider, &adsrReleaseSlider});
    row = nextRow(rows);
    place(row, pitchGroup,
          {&pitchDepthSlider, &pitchAttackSlider, &pitchHoldSlider, &pitchDecaySlider, &pitchSustainSlider, &pitchReleaseSlider});
    const auto placeOneShot = [](Component& button, const GroupComponent& group) {
        auto title = group.getBounds().removeFromTop(oneShotHeight);
        title.removeFromRight(groupPadding);
        button.setBounds(title.removeFromRight(oneShotWidth));
    };
    placeOneShot(ampOneShotButton, ampGroup);
    placeOneShot(pitchOneShotButton, pitchGroup);
}

Rectangle<int> ChipOscillatorControls::getFreeArea() const {
    return getLocalBounds()
        .withTrimmedLeft(getOscillatorsWidth() + spacing)
        .withY(2 * (getGroupHeight() + spacing))
        .withHeight(getGroupHeight());
}

}  // namespace MoTool::uZX
