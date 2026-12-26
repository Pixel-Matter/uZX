#include "VelocityLaneComponent.h"

#include "NoteLook.h"
#include "../common/LookAndFeel.h"

#include <cmath>

namespace MoTool {

VelocityLaneComponent::VelocityLaneComponent(EditViewState& evs, TimelineGrid& g)
    : editViewState(evs)
    , grid(g)
    , zoom(g.getZoom())
{
    zoom.addListener(this);
    grid.addListener(this);
}

VelocityLaneComponent::~VelocityLaneComponent() {
    grid.removeListener(this);
    zoom.removeListener(this);
}

void VelocityLaneComponent::setNotes(TrackNotes* shown, tracktion::MidiClip* open) {
    notes = shown;
    openClip = open;
    repaint();
}

void VelocityLaneComponent::setLabelWidth(int width) {
    const int newWidth = jmax(0, width);
    if (labelWidth == newWidth)
        return;
    labelWidth = newWidth;
    repaint();
}

//==============================================================================
/** Bars */

float VelocityLaneComponent::getBarTop(int velocity) const {
    const float lift = static_cast<float>(velocity * valueHeight) / static_cast<float>(NoteEdits::highestVelocity);
    return static_cast<float>(getHeight() - headHeight) - std::round(lift);
}

Rectangle<float> VelocityLaneComponent::getBarBounds(const TrackNotes::Note& note) const {
    const float left = NoteLook::getStartX(zoom, getBarsArea().getX(), note.time.getStart());
    return Rectangle<float>::leftTopRightBottom(left, getBarTop(note.velocity), left + static_cast<float>(headWidth),
                                                static_cast<float>(getHeight()));
}

void VelocityLaneComponent::paintBar(Graphics& g, const TrackNotes::Note& note) const {
    const auto bar = getBarBounds(note);
    if (! g.getClipBounds().toFloat().intersects(bar))
        return;
    // The head, and the stem under it: no pixel twice, so a dim bar is as dim all over
    g.setColour(NoteLook::getFill(note.selected, note.clip.get() == openClip.get()));
    g.fillRect(bar.withHeight(static_cast<float>(headHeight)));
    g.fillRect(bar.withTrimmedTop(static_cast<float>(headHeight)).withWidth(static_cast<float>(stemWidth)));
}

//==============================================================================
/** Painting */

void VelocityLaneComponent::paint(Graphics& g) {
    // The left column, in the look of the header's over it
    const auto label = getLabelArea();
    g.setColour(Colors::Theme::backgroundAlt);
    g.fillRect(label);
    g.setColour(Colors::Theme::textPrimary);
    g.setFont(Fonts::ui(Fonts::body));
    g.drawText("Velocity", label.reduced(Space::margin, 0), Justification::centredLeft, true);

    // The bars, over the grid's lines, and nothing left of the time axis
    const auto area = getBarsArea();
    if (const Graphics::ScopedSaveState saved(g); g.reduceClipRegion(area)) {
        g.fillAll(Colors::Theme::background);
        MoLookAndFeel::drawTimelineGrid(g, area, grid.getTicks(), editViewState.getLineWidth());
        if (auto* shown = notes.get()) {
            // The selected notes' last: over a bar that stands where theirs does
            const auto rows = shown->getNotes();
            for (const bool selected : {false, true})
                for (const auto& note : rows)
                    if (note.selected == selected)
                        paintBar(g, note);
        }
    }

    // A line parts the lane from the notes over it
    g.setColour(Colors::Theme::border);
    g.fillRect(getLocalBounds().removeFromTop(1));
}

}  // namespace MoTool
