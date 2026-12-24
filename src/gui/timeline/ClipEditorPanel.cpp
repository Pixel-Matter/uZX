#include "ClipEditorPanel.h"

#include "EditStackLayout.h"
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

//==============================================================================
ClipEditorDivider::ClipEditorDivider(EditViewState& evs) : editViewState(evs) {
    setMouseCursor(MouseCursor::UpDownResizeCursor);
    setRepaintsOnMouseActivity(true);
}

void ClipEditorDivider::paint(Graphics& g) {
    // A grip in the middle of the strip, lighter under the pointer
    constexpr float gripWidth = 32.0f, gripHeight = 2.0f;
    g.setColour(isMouseOverOrDragging() ? Colors::Theme::borderLight : Colors::Theme::border);
    g.fillRoundedRectangle(getLocalBounds().toFloat().withSizeKeepingCentre(gripWidth, gripHeight), gripHeight / 2.0f);
}

void ClipEditorDivider::mouseDown(const MouseEvent& e) {
    grabbedY = e.y;
}

void ClipEditorDivider::mouseDrag(const MouseEvent& e) {
    // The editor takes what is between the strip and Track Devices; the owner lays the zones out again
    if (auto* owner = getParentComponent()) {
        const int total = owner->getHeight();
        // The strip stays under the pointer where it was grabbed; its bottom edge is the editor's top
        const int editorTop = e.getEventRelativeTo(owner).y - grabbedY + getHeight();
        const int devices = computeEditStack(total, true, false, 0).devices;
        const int height = computeEditStack(total, true, true, total - devices - editorTop).editor;
        if (height > 0)  // 0: the owner has no room for an editor, and shows none
            editViewState.clipEditorHeight = height;
    }
}

}  // namespace MoTool
