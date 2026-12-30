#pragma once

#include <JuceHeader.h>

#include <array>
#include <cmath>

#include "ChipInstrument.h"
#include "../../../gui/common/LookAndFeel.h"
#include "../../../gui/common/ParamBindings.h"
#include "../../../gui/common/ToggleButton.h"

namespace MoTool::uZX {

//==============================================================================
/** A layer's pan, a button for each place and the chosen one lit. Those a modifier takes it to are marked as moved;
    steps, which set it, have their word in place of the buttons. */
class LayerPanButtons : public Component
{
public:
    explicit LayerPanButtons(ParameterValue<LayerPan>& pan) : binding_(*this, pan) {
        for (size_t i = 0; i < buttons_.size(); ++i) {
            auto& button = buttons_[i];
            button.setButtonText(binding_.endpoint().stateToLabel((int) i));
            button.setTitle(LayerPan::getLongLabels()[i].data());
            button.setWantsKeyboardFocus(false);  // the keys stay with playback and the commands (docs/ux.md)
            button.onClick = [this, i] { binding_.set((int) i); };
            addAndMakeVisible(button);
        }
        takenOver_.setEnabled(false);
        MoLookAndFeel::setTakenOver(takenOver_, true);
        addChildComponent(takenOver_);
        refresh({});
    }

    WidgetParamEndpointBinding& getBinding() { return binding_; }

    static constexpr int getNeededWidth(int height) { return (height + gap) * (int) LayerPan::size() - gap; }

    void resized() override {
        auto area = getLocalBounds();
        takenOver_.setBounds(area);
        for (auto& button : buttons_) {
            button.setBounds(area.removeFromLeft(getHeight()));
            area.removeFromLeft(gap);
        }
    }

private:
    static constexpr int gap = 1;

    struct Binding : WidgetParamEndpointBinding
    {
        Binding(LayerPanButtons& buttons, ParameterValue<LayerPan>& pan)
            : WidgetParamEndpointBinding(buttons, pan), buttons_(buttons) {}

        void set(int pan) {
            endpoint().beginGesture();
            endpoint().setStoredFloatValue(endpoint().stateToFloat(pan));
            endpoint().endGesture();
        }
        void showDriver(const ParameterDriver& driver) override {
            driver_ = driver;
            refreshFromSource();
        }
        void refreshFromSource() override { buttons_.refresh(driver_); }

        LayerPanButtons& buttons_;
        ParameterDriver driver_;
    };

    void refresh(const ParameterDriver& driver) {
        const int pan = binding_.endpoint().floatToState(binding_.endpoint().getLiveFloatValue());
        const bool isTaken = driver.takenOverBy.isNotEmpty();
        takenOver_.setVisible(isTaken);
        takenOver_.setButtonText(driver.takenOverBy);
        takenOver_.setTooltip(WidgetParamEndpointBinding::describe(binding_.endpoint().getDescription(), driver));

        // As PatchPlayer moves it: from the centre where it is any, in whole places, no further than the sides
        const auto movedBy = [from = pan == LayerPan::Any ? (int) LayerPan::Centre : pan](float places) {
            return LayerPan::Left + (int) std::lround(jlimit(0.0f, 2.0f, (float) (from - LayerPan::Left) + places));
        };
        const bool isMoved = ! isTaken && ! driver.added.isEmpty();
        const Range<int> reached(movedBy(driver.added.getStart()), movedBy(driver.added.getEnd()) + 1);
        for (int i = 0; i < (int) buttons_.size(); ++i) {
            auto& button = buttons_[(size_t) i];
            button.setVisible(! isTaken);
            button.setToggleState(i == pan, dontSendNotification);
            button.setTooltip(WidgetParamEndpointBinding::describe(LayerPan::getLongLabels()[(size_t) i].data(), driver));
            MoLookAndFeel::setTakenOver(button, isMoved && i != pan && reached.contains(i));
        }
    }

    std::array<LeftClickButton, LayerPan::size()> buttons_;
    LeftClickButton takenOver_;
    Binding binding_;  // after the buttons, which it refreshes

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LayerPanButtons)
};

}  // namespace MoTool::uZX
