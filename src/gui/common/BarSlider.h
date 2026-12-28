#pragma once

#include <JuceHeader.h>

#include "LookAndFeel.h"

namespace MoTool {

/** A slider as a bar from zero, with its value over it: for a row of text and boxes, where a knob has no room. */
struct BarSlider : Slider
{
    BarSlider() {
        setSliderStyle(RotaryHorizontalVerticalDrag);
        setTextBoxStyle(NoTextBox, false, 0, 0);
        setWantsKeyboardFocus(false);
    }

    void paint(Graphics& g) override {
        const auto area = getLocalBounds().toFloat();
        g.setColour(Colors::Theme::backgroundDark);
        g.fillRoundedRectangle(area, 2.0f);
        const auto xOf = [&](double value) { return (float) valueToProportionOfLength(value) * area.getWidth(); };
        const float zero = xOf(0.0), end = xOf(getValue());
        g.setColour(Colors::Theme::selection);
        g.fillRoundedRectangle(area.withX(jmin(zero, end)).withRight(jmax(zero, end)), 2.0f);
        g.setColour(Colors::Theme::textPrimary);
        g.setFont(Fonts::ui(Fonts::caption));
        g.drawText(caption + getTextFromValue(getValue()), getLocalBounds(), Justification::centred, false);
    }

    String caption;  ///< before the value
};

}  // namespace MoTool
