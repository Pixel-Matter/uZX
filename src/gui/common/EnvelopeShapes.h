#pragma once

#include <JuceHeader.h>

#include "../../chip/EnvelopeShape.h"

namespace MoTool {

//==============================================================================
/** The line of an envelope's shape: two cycles of one that repeats, or as many as are asked for, and one of the others
    before what they stay at. For an icon it needs some 16 by 8. */
Path getEnvelopeShapePath(uZX::EnvelopeShapeEnum::Enum shape, Rectangle<float> area, int cycles = 2);

void drawEnvelopeShape(
    Graphics&, uZX::EnvelopeShapeEnum::Enum shape, Rectangle<float> area, Colour colour, int cycles = 2);

//==============================================================================
/** A box of the eight shapes. Its menu has their names, each with its icon; closed, it shows the icon, as the names do
    not fit. The items are its binding's: the shapes in their order. */
class EnvelopeShapeBox : public ComboBox
{
public:
    EnvelopeShapeBox();

    /** Puts the icons to the items there are. */
    void addIcons();

    void paint(Graphics&) override;
    String getTooltip() override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EnvelopeShapeBox)
};

}  // namespace MoTool
