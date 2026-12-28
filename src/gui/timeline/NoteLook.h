#pragma once

#include <JuceHeader.h>

#include "ClipEditorContent.h"
#include "../common/LookAndFeel.h"
#include "../../controllers/EditState.h"
#include "../../models/InstrumentPalette.h"
#include "../../viewmodels/timeline/TrackNotes.h"

#include <cmath>

namespace MoTool {

//==============================================================================
/** What the clip editor draws of a note wherever it draws one: the note editor's rectangle, and a mark of
    the same note in a lane under it, on the same time axis. In one place, so a note and its marks begin on
    one pixel and have one colour. */
namespace NoteLook {

/** The x of the pixel column a note begins on: its start by `zoom`, on a time axis whose first pixel is at
    `axisLeft`. A whole pixel, as the grid's lines are on. */
inline float getStartX(const ZoomViewState& zoom, int axisLeft, tracktion::TimePosition start) {
    return std::round(static_cast<float>(axisLeft) + zoom.timeToX(start));
}

/** How much of its colour a note keeps: all of it in the open clip, and less in another clip of the track
    (ClipEditor::dimAlpha), as that clip's extent is dimmer too. */
constexpr float getAlpha(bool isInOpenClip) {
    return isInOpenClip ? 1.0f : ClipEditor::dimAlpha;
}

/** A note's colour: its instrument's, and the accent colour for a selected note; dim by getAlpha(). */
inline Colour getFill(const TrackNotes::Note& note, bool isInOpenClip) {
    return (note.selected ? Colors::Theme::primary : InstrumentPalette::getColour(note.instrument))
        .withAlpha(getAlpha(isInOpenClip));
}

}  // namespace NoteLook

}  // namespace MoTool
