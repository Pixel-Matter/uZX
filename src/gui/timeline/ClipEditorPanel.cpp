#include "ClipEditorPanel.h"

#include "../../models/PsgClip.h"

namespace MoTool {

ClipEditorPanel::ClipEditorPanel(EditViewState& evs, TimelineGrid& g)
    : editViewState(evs)
    , psgParameters(evs, g)
{
    closeButton.setTooltip("Close the clip editor");
    closeButton.setColour(TextButton::textColourOffId, Colors::Theme::textSecondary);
    // Its owner hears the change and takes the panel away, after this click has returned
    closeButton.onClick = [this] { editViewState.clipEditorClip = tracktion::EditItemID(); };
    addAndMakeVisible(closeButton);
    addAndMakeVisible(psgParameters);
}

bool ClipEditorPanel::canEdit(const tracktion::Clip& clip) {
    return dynamic_cast<const PsgClip*>(&clip) != nullptr;
}

void ClipEditorPanel::setClip(tracktion::Clip& clip) {
    jassert(canEdit(clip));
    clipName = clip.getName();
    psgParameters.setClip(dynamic_cast<PsgClip*>(&clip));
    repaint();
}

void ClipEditorPanel::setLeftColumnWidth(int width) {
    psgParameters.setListWidth(width);
}

void ClipEditorPanel::paint(Graphics& g) {
    g.fillAll(Colors::Theme::background);

    auto header = getLocalBounds().removeFromTop(headerHeight);
    g.setColour(Colors::Theme::backgroundAlt);
    g.fillRect(header);
    g.setColour(Colors::Theme::textPrimary);
    g.setFont(Fonts::ui(Fonts::body));
    g.drawText(clipName, header.withLeft(closeButton.getRight() + Space::tight).withTrimmedRight(Space::margin),
               Justification::centredLeft, true);
}

void ClipEditorPanel::resized() {
    auto r = getLocalBounds();
    auto header = r.removeFromTop(headerHeight);
    closeButton.setBounds(header.removeFromLeft(headerHeight).reduced(Space::inset));
    psgParameters.setBounds(r);
}

}  // namespace MoTool
