#pragma once

#include <JuceHeader.h>

#include <functional>
#include <vector>

namespace MoTool {

//==============================================================================
/** The instruments a device can show and a note can be given: the device's own, and those of the project's palette
    (InstrumentPalette). Tells when they, their layers or their modifiers change, or which of them a device shows or a
    clip plays. */
class InstrumentChoices : private juce::ValueTree::Listener, private juce::AsyncUpdater
{
public:
    explicit InstrumentChoices(tracktion::Edit&);
    ~InstrumentChoices() override;

    struct Choice
    {
        int slot = 0;
        juce::String name;
    };
    /** By slot, the device's own first. */
    std::vector<Choice> get() const;

    /** Called on the message thread, some time after a change. */
    std::function<void()> onChange;

private:
    void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeChildAdded(juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int) override;
    void handleAsyncUpdate() override;

    tracktion::Edit& edit_;
    juce::ValueTree editState_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(InstrumentChoices)
};

}  // namespace MoTool
