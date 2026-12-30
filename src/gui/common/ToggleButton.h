#pragma once

#include <JuceHeader.h>
#include "LookAndFeel.h"
#include "ParamBindings.h"
#include "../../controllers/Parameters.h"

namespace MoTool {

namespace te = tracktion;

/** A button whose right click is for a menu; JUCE's take it as any other. */
class LeftClickButton : public TextButton
{
public:
    using TextButton::TextButton;

    void mouseDown(const MouseEvent& e) override {
        if (! e.mods.isPopupMenu())
            TextButton::mouseDown(e);
    }
    void mouseDrag(const MouseEvent& e) override {
        if (! e.mods.isPopupMenu())
            TextButton::mouseDrag(e);
    }
    void mouseUp(const MouseEvent& e) override {
        if (! e.mods.isPopupMenu())
            TextButton::mouseUp(e);
    }
};

//==============================================================================
class ToggleButton : public LeftClickButton,
                     private ChangeListener  // MidiMapping change listener
{
public:
    ToggleButton(te::AutomatableEditItem& plugin, ParameterValue<bool>& value)
        : ToggleButton(value, plugin.getAutomatableParameterByID(value.definition.identifier))
    {}

    /** Sets the value through its automatable parameter, where it has one. */
    explicit ToggleButton(ParameterValue<bool>& value, te::AutomatableParameter::Ptr parameter = {})
        : binding(*this, makeResolveParamEndpoint(value, std::move(parameter)), value.definition.shortLabel)
    {
        binding.midiMapping.addChangeListener(this);
        setWantsKeyboardFocus(false);  // the keys stay with playback and the commands (docs/ux.md)
    }

    ~ToggleButton() override {
        binding.midiMapping.removeChangeListener(this);
    }

    WidgetParamEndpointBinding& getBinding() { return binding; }

private:
    void changeListenerCallback(ChangeBroadcaster* /*source*/) override {
        // TODO if mapped button should show different state
        // if (source == &binding.midiMapping) {
        //     repaint();
        // }
    }

    ToggleParamEndpointBinding binding;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ToggleButton)
};

//==============================================================================
/** A toggle as low as a line of small text, for a device's title bar or beside a group's title. Off, it is a dark
    slot; on, the app's lit button. */
class SmallToggleButton : public ToggleButton
{
public:
    template <typename... Args>
    explicit SmallToggleButton(Args&&... args) : ToggleButton(std::forward<Args>(args)...) {
        setColour(buttonColourId, Colors::Theme::backgroundAlt);
        setColour(textColourOffId, Colors::Theme::textSecondary);
    }

    void paintButton(Graphics& g, bool highlighted, bool down) override {
        const bool on = getToggleState();
        getLookAndFeel().drawButtonBackground(
            g, *this, findColour(on ? buttonOnColourId : buttonColourId), highlighted, down);
        // A text button's own font wants a taller button than this
        g.setFont(Font(Fonts::ui(Fonts::caption)).withStyle(Font::bold));
        g.setColour(findColour(on ? textColourOnId : textColourOffId));
        g.drawText(getButtonText(), getLocalBounds(), Justification::centred, false);
    }
};

}  // namespace MoTool
