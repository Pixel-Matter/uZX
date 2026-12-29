#include "NotesToPsgPluginUI.h"
#include "../../../gui/common/LookAndFeel.h"
#include "../../../gui/devices/PluginUIAdapterRegistry.h"
#include "../../../models/tuning/ProjectTuning.h"
#include "../../../models/tuning/TemperamentSystem.h"
#include "../../../models/tuning/TuningDetector.h"

namespace MoTool::uZX {

//==============================================================================
// NotesToPsgPluginUI
//==============================================================================

NotesToPsgPluginUI::TuningGroup::TuningGroup(NotesToPsgPluginUI& ui)
    : plugin(*ui.notesToPsgPlugin())
    , followProject(plugin, plugin.staticParams.useProjectTuning)
    , binding(combo, plugin.staticParams.tuningTable)
{
    label.setText("Tuning preset:", dontSendNotification);
    label.setJustificationType(Justification::centredLeft);
    label.setFont(Fonts::ui(Fonts::caption));
    label.setColour(Label::textColourId, Colors::Theme::textSecondary);

    ui.addAndMakeVisible(followProject);
    ui.addAndMakeVisible(label);
    ui.addAndMakeVisible(combo);
    update();
}

void NotesToPsgPluginUI::TuningGroup::update() {
    const bool follows = plugin.staticParams.useProjectTuning.getStoredValue();
    const auto table = follows ? Helpers::getProjectTuning(plugin.edit).table
                               : plugin.staticParams.tuningTable.getStoredValue();
    combo.setSelectedId(static_cast<int>(table.asUnderlying()) + 1, dontSendNotification);
    combo.setEnabled(! follows);
}

void NotesToPsgPluginUI::TuningGroup::resize(Rectangle<int>& r) {
    followProject.setBounds(r.removeFromTop(itemHeight));
    r.removeFromTop(spacing);
    label.setBounds(r.removeFromTop(itemHeight));
    // r.removeFromTop(spacing);
    combo.setBounds(r.removeFromTop(itemHeight));
}

//==============================================================================
NotesToPsgPluginUI::InfoGroup::InfoGroup(NotesToPsgPluginUI& ui)
    : plugin(*ui.notesToPsgPlugin())
    , parentUI(ui)
{
    plugin.staticParams.tuningTable.addListener(this);

    tuningType.setFont(Fonts::ui(Fonts::caption));
    tuningType.setColour(Label::textColourId, Colors::Theme::textSecondary);

    chipClockLabel.setText("Chip clock:", dontSendNotification);
    chipClockLabel.setJustificationType(Justification::centredLeft);
    chipClockLabel.setFont(Fonts::ui(Fonts::caption));
    chipClockLabel.setColour(Label::textColourId, Colors::Theme::textSecondary);

    a4FrequencyLabel.setText("A4 frequency:", dontSendNotification);
    a4FrequencyLabel.setJustificationType(Justification::centredLeft);
    a4FrequencyLabel.setFont(Fonts::ui(Fonts::caption));
    a4FrequencyLabel.setColour(Label::textColourId, Colors::Theme::textSecondary);

    ui.addAndMakeVisible(tuningType);
    ui.addAndMakeVisible(refTuning);
    ui.addAndMakeVisible(tonicAndScale);
    ui.addAndMakeVisible(chipClockLabel);
    ui.addAndMakeVisible(chipClock);
    ui.addAndMakeVisible(a4FrequencyLabel);
    ui.addAndMakeVisible(a4Frequency);

    update();
}

NotesToPsgPluginUI::InfoGroup::~InfoGroup() {
    plugin.staticParams.tuningTable.removeListener(this);
}

void NotesToPsgPluginUI::InfoGroup::valueChanged(Value& value) {
    ignoreUnused(value);
    update();
}

void NotesToPsgPluginUI::InfoGroup::resize(Rectangle<int>& r) {
    tuningType.setBounds(r.removeFromTop(itemHeight));
    refTuning.setBounds(r.removeFromTop(itemHeight));

    if (tonicAndScale.isVisible()) {
        tonicAndScale.setBounds(r.removeFromTop(itemHeight));
    }

    r.removeFromTop(spacing);
    chipClockLabel.setBounds(r.removeFromTop(itemHeight));
    chipClock.setBounds(r.removeFromTop(itemHeight));
    r.removeFromTop(spacing);
    a4FrequencyLabel.setBounds(r.removeFromTop(itemHeight));
    a4Frequency.setBounds(r.removeFromTop(itemHeight));
}

void NotesToPsgPluginUI::InfoGroup::update() {
    const auto& tuning = plugin.getTuningSystem();
    auto referenceTuning = tuning.getReferenceTuning();

    tuningType.setText(String(tuning.getType().getLongLabel().data()) + " to:", dontSendNotification);
    refTuning.setText(referenceTuning->getType().getLongLabel().data(), dontSendNotification);
    // The chip's clock, or how far a tracker table made for another clock sounds off on it
    const auto mismatch = getClockMismatchText(tuning.getClockFrequency(), plugin.getChipClock());
    chipClock.setText(mismatch.isNotEmpty() ? mismatch : String(plugin.getChipClock() / MHz, 4) + " MHz",
                      dontSendNotification);
    a4Frequency.setText(String(referenceTuning->getA4Frequency(), 2) + " Hz", dontSendNotification);

    bool isRationalTuning = dynamic_cast<RationalTuning*>(referenceTuning) != nullptr;
    bool wasVisible = tonicAndScale.isVisible();
    tonicAndScale.setVisible(isRationalTuning);

    if (isRationalTuning) {
        auto* rationalTuning = dynamic_cast<RationalTuning*>(referenceTuning);
        tonicAndScale.setText(
            // "Key: " +
            String::fromUTF8(rationalTuning->getTonic().getName()) + " " +
            String::fromUTF8(rationalTuning->getScaleType().getLongLabel().data()),
            dontSendNotification
        );
    }

    // Trigger resize if visibility changed
    if (wasVisible != tonicAndScale.isVisible()) {
        parentUI.resized();
    }
}

//==============================================================================
NotesToPsgPluginUI::NotesToPsgPluginUI(tracktion::Plugin::Ptr pluginPtr)
    : PluginDeviceUI(pluginPtr)
    , staticParams(notesToPsgPlugin()->staticParams)
    , tuning(*this)
    , tuningInfo(*this)
{
    jassert(pluginPtr != nullptr);
    setSize(192, 176);
    notesToPsgPlugin()->addChangeListener(this);
}

NotesToPsgPluginUI::~NotesToPsgPluginUI() {
    notesToPsgPlugin()->removeChangeListener(this);
}

NotesToPsgPlugin* NotesToPsgPluginUI::notesToPsgPlugin() const {
    return dynamic_cast<NotesToPsgPlugin*>(plugin.get());
}

bool NotesToPsgPluginUI::hasDeviceMenu() const {
    return notesToPsgPlugin() != nullptr;
}

void NotesToPsgPluginUI::populateDeviceMenu(juce::PopupMenu& menu) {
    if (notesToPsgPlugin() == nullptr) {
        return;
    }

    addMidiRangeMenu(menu, staticParams.baseMidiChannel, staticParams.baseMidiChannel.definition.description, 4);
}

void NotesToPsgPluginUI::paint(Graphics&) {
    // g.fillAll(Colors::Theme::backgroundAlt);
}

void NotesToPsgPluginUI::resized() {
    auto r = getLocalBounds().reduced(8, 4);

    tuning.resize(r);
    r.removeFromTop(spacing);
    tuningInfo.resize(r);
}

void NotesToPsgPluginUI::changeListenerCallback(ChangeBroadcaster* source) {
    ignoreUnused(source);
    tuning.update();
    tuningInfo.update();
}

REGISTER_PLUGIN_UI_ADAPTER(NotesToPsgPlugin, NotesToPsgPluginUI)

}  // namespace MoTool::uZX
