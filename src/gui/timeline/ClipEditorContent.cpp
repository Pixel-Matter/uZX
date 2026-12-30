#include "ClipEditorContent.h"

#include "ClipComponents.h"
#include "../common/LookAndFeel.h"
#include "../../util/Helpers.h"

namespace MoTool::ClipEditor {

bool canEdit(const tracktion::Clip& clip) {
    // A PSG clip is one too: the panel tells the two apart, and has a content for each
    return dynamic_cast<const tracktion::MidiClip*>(&clip) != nullptr;
}

bool opensClip(const ModifierKeys& mods) {
    return mods.isLeftButtonDown() && ! mods.isPopupMenu();
}

bool show(EditViewState& view, tracktion::Clip& clip) {
    if (! canEdit(clip))
        return false;
    view.clipEditorClip = clip.itemID;
    return true;
}

bool open(EditViewState& view, tracktion::Clip& clip) {
    if (! show(view, clip))
        return false;
    if (! view.disableClipSelection)
        view.selectionManager.selectOnly(clip);
    return true;
}

bool openFitted(EditViewState& view, tracktion::Clip& clip) {
    if (! open(view, clip))
        return false;
    view.clipEditorFitRequested = true;
    view.state.sendPropertyChangeMessage(IDs::clipEditorClip);  // the open clip asked for again is heard of too
    return true;
}

tracktion::MidiClip::Ptr addMidiClip(EditViewState& view) {
    auto clip = Helpers::addMidiClip(view.edit, view.selectionManager);
    if (clip != nullptr)
        openFitted(view, *clip);
    return clip;
}

void paintTrackClipFrames(Graphics& g, Rectangle<int> area, const ZoomViewState& zoom,
                          const tracktion::ClipTrack& track, const tracktion::Clip* openClip,
                          const std::function<bool(const tracktion::Clip&)>& isDrawn, bool filled) {
    const auto paintFrame = [&](const tracktion::Clip& clip) {
        const bool isOpen = &clip == openClip;
        const auto extent = clip.getEditTimeRange();
        const float start = (float) area.getX() + zoom.timeToX(extent.getStart());
        const float end = (float) area.getX() + zoom.timeToX(extent.getEnd());
        const auto band = Rectangle<float>::leftTopRightBottom(start, (float) area.getY(),
                                                               end, (float) area.getBottom())
                              .getIntersection(area.toFloat());
        if (band.isEmpty())
            return;

        // The colour of the clip's header in the tracks
        const auto colour = ClipHeader::getFill(clip.getColour(), isOpen);
        if (filled) {
            g.setColour(colour.withAlpha(isOpen ? 0.12f : 0.05f));
            g.fillRect(band);
        }
        g.setColour(colour.withAlpha(isOpen ? 1.0f : dimAlpha));
        for (const float edge : {std::floor(start), std::ceil(end) - 1.0f})
            if (edge >= (float) area.getX() && edge < (float) area.getRight())
                g.fillRect(edge, band.getY(), 1.0f, band.getHeight());

        if (! isDrawn(clip)) {
            g.setColour(Colors::Theme::textSecondary);
            g.setFont(Fonts::ui(Fonts::caption));
            g.drawText(clip.getName(), band.reduced((float) Space::inset, 0.0f), Justification::centredLeft, true);
        }
    };

    for (const auto* clip : track.getClips())
        if (clip != openClip)
            paintFrame(*clip);
    if (openClip != nullptr && openClip->getClipTrack() == &track)
        paintFrame(*openClip);  // last, over a clip that overlaps it
}

}  // namespace MoTool::ClipEditor
