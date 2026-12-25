#include "SelectionRectangle.h"

#include "../common/LookAndFeel.h"

namespace MoTool {

Rectangle<float> getSelectionRectangle(Point<float> press, Point<float> pointer, Rectangle<float> within) {
    return {within.getConstrainedPoint(press), within.getConstrainedPoint(pointer)};
}

void paintSelectionRectangle(Graphics& g, Rectangle<float> rectangle) {
    // Neutral, as what it lies over has colours of its own
    g.setColour(Colors::Theme::light.withAlpha(0.1f));
    g.fillRect(rectangle);
    g.setColour(Colors::Theme::light.withAlpha(0.6f));
    g.drawRect(rectangle.withSize(jmax(1.0f, rectangle.getWidth()), jmax(1.0f, rectangle.getHeight())), 1.0f);
}

}  // namespace MoTool
