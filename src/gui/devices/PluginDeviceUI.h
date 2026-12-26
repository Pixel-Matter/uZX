#pragma once

#include <JuceHeader.h>
#include <memory>

namespace MoTool {

template <typename T>
struct ParameterValue;

/**
 * Base class for plugin device UI components.
 * Provides a common interface for specialized plugin visualizations in Track Device Panel.
 */
class PluginDeviceUI: public juce::Component
{
public:
    PluginDeviceUI(tracktion::Plugin::Ptr plugin);
    ~PluginDeviceUI() override;

    tracktion::Plugin::Ptr getPlugin() const { return plugin; }

    virtual bool hasCustomDeviceUI() { return false; }
    /** Height below which the controls stop being usable; 0 when any height will do. */
    virtual int getMinimumHeight() const { return 0; }
    virtual bool canHasPlusButtonAfter() { return true; }
    virtual bool hasDeviceMenu() const { return false; }
    virtual void populateDeviceMenu(juce::PopupMenu& /*menu*/) {}
    /** A control of the device's own for its title bar, or nullptr. The device owns it and gives it its
        size, no taller than the bar. The title bar places it: beside its menu button, and under it, turned
        as the name is, while the device is collapsed. */
    virtual juce::Component* getTitleBarControl() { return nullptr; }
    /** Told in the Player's track devices, which can't be edited: the device leaves out what the
        Player's tracks don't have. */
    virtual void showForPlayer() {}

protected:
    tracktion::Plugin::Ptr plugin;
    static void addDiscreteIntegerParameterMenu(juce::PopupMenu& parentMenu,
                                                ParameterValue<int>& parameter,
                                                const juce::String& title);
    static void addMidiRangeMenu(juce::PopupMenu& parentMenu,
                                 ParameterValue<int>& midiParameter,
                                 const juce::String& title, int range);

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginDeviceUI)
};

}  // namespace MoTool
