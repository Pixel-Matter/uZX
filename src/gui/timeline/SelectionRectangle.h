#pragma once

#include <JuceHeader.h>

namespace MoTool {

//==============================================================================
/** The rectangle of a rectangle selection, in a component's pixels: what a drag draws out, from where the
    button went down to where the pointer is. Its place and its look. What lies in it is its owner's to say. */

/** The rectangle between the press and the pointer, whichever way the pointer went, and no further than
    `within`: the area things are selected in, which the pointer can leave and a press may be outside of. It
    has no width, or no height, for a pointer straight above the press or beside it. */
Rectangle<float> getSelectionRectangle(Point<float> press, Point<float> pointer, Rectangle<float> within);

/** Draws it over what it selects, which shows through: a veil and its outline, a pixel wide. One without
    a width or a height is drawn as its outline alone, a line. */
void paintSelectionRectangle(Graphics& g, Rectangle<float> rectangle);

}  // namespace MoTool
