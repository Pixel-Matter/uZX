#include "ClipEditorPanel.h"

#include "ClipComponents.h"
#include "EditStackLayout.h"
#include "../../models/PsgClip.h"

namespace MoTool {

void paintTrackClipFrames(Graphics& g, Rectangle<int> area, const ZoomViewState& zoom,
                          const tracktion::ClipTrack& track, const tracktion::Clip* openClip,
                          const std::function<bool(const tracktion::Clip&)>& isDrawn) {
    const auto paintFrame = [&](const tracktion::Clip& clip) {
        const bool isOpen = &clip == openClip;
        const auto extent = clip.getEditTimeRange();
        const float start = (float) area.getX() + zoom.timeToX(extent.getStart());
        const float end = (float) area.getX() + zoom.timeToX(extent.getEnd());
        const auto band = Rectangle<float>::leftTopRightBottom(start, (float) area.getY(), end, (float) area.getBottom())
                              .getIntersection(area.toFloat());
        if (band.isEmpty())
            return;

        // The colour of the clip's header in the tracks
        const auto colour = ClipHeader::getFill(clip.getColour(), isOpen);
        g.setColour(colour.withAlpha(isOpen ? 0.12f : 0.05f));
        g.fillRect(band);
        g.setColour(colour.withAlpha(isOpen ? 1.0f : 0.4f));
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

ClipEditorPanel::ClipEditorPanel(EditViewState& evs)
    : editViewState(evs)
    , zoom(evs.edit, evs.getClipEditorZoomState())
{
    // A seek made in the arrangement while nothing plays leaves this view where it is
    zoom.setJumpsToStoppedPlayhead(false);
    // An edit that never had a clip editor has no view saved for it: the first clip it shows is fitted
    fitPending = ! evs.getClipEditorZoomState().hasProperty(IDs::viewTimePerPixel);
    copyFollow();
    arrangementHeld = editViewState.zoom.isFollowSuspended();
    editViewState.zoom.addListener(this);

    closeButton.setTooltip("Close the clip editor");
    closeButton.setColour(TextButton::textColourOffId, Colors::Theme::textSecondary);
    // Its owner hears the change and takes the panel away, after this click has returned
    closeButton.onClick = [this] { editViewState.clipEditorClip = tracktion::EditItemID(); };
    ruler.setMenuEnabled(false);  // its commands act on the arrangement
    playhead.setAlwaysOnTop(true);

    addAndMakeVisible(closeButton);
    addAndMakeVisible(ruler);
    addAndMakeVisible(psgParameters);
    addAndMakeVisible(timeScrollBar);
    addAndMakeVisible(playhead);
}

ClipEditorPanel::~ClipEditorPanel() {
    editViewState.zoom.removeListener(this);
}

bool ClipEditorPanel::canEdit(const tracktion::Clip& clip) {
    return dynamic_cast<const PsgClip*>(&clip) != nullptr;
}

bool ClipEditorPanel::opensClip(const ModifierKeys& mods) {
    return mods.isLeftButtonDown() && ! mods.isPopupMenu();
}

bool ClipEditorPanel::open(EditViewState& view, tracktion::Clip& clip) {
    if (! canEdit(clip))
        return false;
    view.clipEditorClip = clip.itemID;
    if (! view.disableClipSelection)
        view.selectionManager.selectOnly(clip);
    return true;
}

void ClipEditorPanel::setClip(tracktion::Clip& clip) {
    jassert(canEdit(clip));
    openClip = &clip;
    clipName = clip.getName();
    psgParameters.setClip(dynamic_cast<PsgClip*>(&clip));
    applyPendingFit();
    repaint();
}

void ClipEditorPanel::fitClip() {
    fitPending = true;
    applyPendingFit();
}

void ClipEditorPanel::applyPendingFit() {
    const auto* clip = openClip.get();
    const int width = ruler.getWidth();
    if (! fitPending || clip == nullptr || width <= 2 * fitMargin)
        return;
    fitPending = false;
    const auto extent = clip->getEditTimeRange();
    const auto timePerPixel = jlimit(ZoomViewState::MinTimePerPixel, ZoomViewState::MaxTimePerPixel,
                                     extent.getLength() / (double) (width - 2 * fitMargin));
    zoom.setRange({jmax(tracktion::TimePosition(), extent.getStart() - timePerPixel * (double) fitMargin),
                   timePerPixel * (double) zoom.getViewWidthPx()});
}

void ClipEditorPanel::followChanged() {
    copyFollow();
    // The Follow command lets an arrangement scrolled by hand follow again: this view with it
    const bool held = editViewState.zoom.isFollowSuspended();
    if (arrangementHeld && ! held)
        zoom.resumeFollow();
    arrangementHeld = held;
}

void ClipEditorPanel::copyFollow() {
    // Only when it differs: setting Follow also lets a view scrolled by hand follow again, and the
    // arrangement tells of its own holds here too
    if (const bool follows = editViewState.zoom.followsPlayback(); zoom.followsPlayback() != follows)
        zoom.setFollowsPlayback(follows);
}

void ClipEditorPanel::setLeftColumnWidth(int width) {
    if (leftColumnWidth == width)
        return;
    leftColumnWidth = width;
    psgParameters.setListWidth(width);
    resized();
    repaint();
}

void ClipEditorPanel::paint(Graphics& g) {
    g.fillAll(Colors::Theme::background);

    // The header's left part, over the left column: the ruler has the rest
    const auto header = getLocalBounds().removeFromTop(headerHeight).withWidth(leftColumnWidth);
    g.setColour(Colors::Theme::backgroundAlt);
    g.fillRect(header);
    g.setColour(Colors::Theme::textPrimary);
    g.setFont(Fonts::ui(Fonts::body));
    g.drawText(clipName, header.withLeft(closeButton.getRight() + Space::tight).withTrimmedRight(Space::margin),
               Justification::centredLeft, true);
}

void ClipEditorPanel::resized() {
    auto r = getLocalBounds();
    const auto header = r.removeFromTop(headerHeight);
    const auto scrollBarRow = r.removeFromBottom(getLookAndFeel().getDefaultScrollbarWidth());

    closeButton.setBounds(header.withWidth(headerHeight).reduced(Space::inset));
    ruler.setBounds(getTimeAxisArea(header));
    psgParameters.setBounds(r);
    timeScrollBar.setBounds(getTimeAxisArea(scrollBarRow));
    // The line runs down the ruler and the content, and is grabbed anywhere but on the loop strip
    playhead.setBounds(getTimeAxisArea(header.getUnion(r)));
    playhead.noGrabArea = playhead.getLocalArea(&ruler, ruler.getLoopStripBounds());

    zoom.setViewWidthPx(ruler.getWidth());
    applyPendingFit();
}

void ClipEditorPanel::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) {
    if (e.x >= leftColumnWidth)  // the left column's list scrolls by itself, and nothing else
        ruler.mouseWheelMove(e.getEventRelativeTo(&ruler), wheel);
}

void ClipEditorPanel::mouseMagnify(const MouseEvent& e, float scale) {
    if (e.x >= leftColumnWidth)
        ruler.mouseMagnify(e.getEventRelativeTo(&ruler), scale);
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
