#pragma once

#include <JuceHeader.h>

namespace MoTool {

namespace te = tracktion;

class MidiParameterMapping : public ChangeBroadcaster {
public:
    MidiParameterMapping() = default;
    explicit MidiParameterMapping(te::AutomatableParameter::Ptr param);

    void setParameter(te::AutomatableParameter::Ptr param);
    void reset();

    // Core mapping functionality
    void learnMidiCC();
    void clearMapping();
    void mapToMidiCC(int controllerID, int channel = 1);
    bool isParameterMapped() const;
    String getMappingDescription() const;

    // Menu creation
    /** Shows a menu with its mapping, if it has a parameter, under what the menu has already. */
    void showMappingMenu(PopupMenu menu = {});
    static PopupMenu addMidiMappingSubmenusToMenu(PopupMenu& menu);

    // Static utility functions for MIDI controller formatting
    static String formatCCName(int ccNumber);
    static String formatControllerDescription(int controllerID, int channel);
    static PopupMenu createCCSubmenu(int startCC, int endCC);
    static PopupMenu createSpecialControllersSubmenu();

private:
    te::AutomatableParameter::Ptr parameter;

    void handleMenuResult(int result);

    JUCE_DECLARE_WEAK_REFERENCEABLE(MidiParameterMapping)
};

}  // namespace MoTool
