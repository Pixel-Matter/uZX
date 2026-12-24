#include <JuceHeader.h>

#include "EditComponent.h"
#include "ClipEditorPanel.h"
#include "EditStackLayout.h"
#include "TrackComponents.h"
#include "PlayheadComponent.h"
#include "PsgClipComponent.h"
#include "../devices/TrackDevicesPanel.h"
#include "../../controllers/App.h"
#include "../../controllers/MainCommands.h"
#include "../../models/EditUtilities.h"

namespace MoTool {

namespace {

/** What opens a file, as the menu shows it: "⌘O" on a Mac, "Ctrl+O" elsewhere. */
String describeOpenKey(te::Edit& edit) {
    if (auto* commands = edit.engine.getUIBehaviour().getApplicationCommandManager())
        if (auto keys = commands->getKeyMappings()->getKeyPressesAssignedToCommand(Commands::MainAppCommands::fileOpen);
            ! keys.isEmpty())
           #if JUCE_MAC
            return keys.getFirst().getTextDescriptionWithIcons();
           #else
            return keys.getFirst().getTextDescription().replace("ctrl", "Ctrl").removeCharacters(" ");
           #endif
    return "File > Open";
}

/** Whether a double-click with these buttons opens a clip: the left one, unless it is the menu's click, which
    is the right button and, on a Mac, the left one with Ctrl. */
bool opensClip(const ModifierKeys& mods) {
    return mods.isLeftButtonDown() && ! mods.isPopupMenu();
}

}  // namespace


//==============================================================================
EditComponent::EditComponent(te::Edit& e, EditViewState& evs, EditComponentOptions opts)
    : options(opts)
    , edit(e)
    , editViewState(evs)
{
    edit.state.addListener(this);  // view state, and clips for the scroll range
    editViewState.zoom.addListener(this);
    // View > Keys shows or hides the column of keys the timeline starts after
    edit.engine.getPropertyStorage().getPropertiesFile().addChangeListener(this);

    playhead.setAlwaysOnTop(true);

    editViewState.transparentClips = options.transparentClips;
    editViewState.disableClipSelection = options.disableClipSelection;
    tracksContainer.setAutoFitTrackHeights(options.autoFitTrackHeights);

    trackViewport.setViewedComponent(&tracksContainer, false);
    tracksContainer.addMouseListener(this, true);
    trackViewport.setScrollBarsShown(true, false);  // fitted tracks scroll only when they need more height
    trackViewport.fittedTracks = options.autoFitTrackHeights;
    tracksContainer.onRowsChanged = [this] { markAndUpdate(updateSizes); };

    addChildComponent(playhead);
    playhead.setVisible(editViewState.showsNotes());
    if (editViewState.areVizScopesUnderNotes())
        playhead.getCoveredAreas = [this] {
            auto areas = tracksContainer.getScopesBands();
            for (auto& area : areas)
                area = playhead.getLocalArea(&tracksContainer, area);
            return areas;
        };
    addAndMakeVisible(ruler);
    addAndMakeVisible(trackViewport);
    addChildComponent(loopLines);  // over the tracks; the legend and the playhead go over it
    loopLines.setVisible(! editViewState.vizMode);
    timeScrollBar.setAutoHide(false);
    timeScrollBar.addListener(this);
    addAndMakeVisible(timeScrollBar);
    ruler.setVisible(! editViewState.vizMode);
    timeScrollBar.setVisible(! editViewState.vizMode);
    if (options.showEditingPanels) {
        devicesPanel = std::make_unique<TrackDevicesPanel>(editViewState);
        addAndMakeVisible(*devicesPanel);
        editViewState.selectionManager.addChangeListener(this);
        showDevicesOfSelection();
        // The first click of a double-click on a clip's body moves the playhead there, and its line takes
        // the second: the clip is what is under the line
        playhead.onDoubleClick = [this](const MouseEvent& event) {
            if (opensClip(event.mods))
                openClipOf(trackViewport.getComponentAt(event.getEventRelativeTo(&trackViewport).getPosition()));
        };
        updateClipEditor();  // a project opens with the clip it was saved with
    }
    if (! editViewState.showClipHeaders && editViewState.showsNotes()) {
        legend = std::make_unique<PsgLegendComponent>();
        addAndMakeVisible(*legend);
    }
    if (! editViewState.showClipHeaders && ! editViewState.vizMode) {
        emptyHint = std::make_unique<Label>();
        emptyHint->setText("Drop a PSG file, a TAYM file or a tracker module here,\nor open one with "
                               + describeOpenKey(edit),
                           dontSendNotification);
        emptyHint->setJustificationType(Justification::centred);
        emptyHint->setFont(Fonts::ui(Fonts::title));
        emptyHint->setColour(Label::textColourId, Colors::Theme::textPrimary);
        emptyHint->setColour(Label::backgroundColourId, Colors::Theme::backgroundAlt);  // over the grid lines
        emptyHint->setInterceptsMouseClicks(false, false);
        addChildComponent(*emptyHint);
    }
    updateEmptyHint();
}

void EditComponent::updateEmptyHint() {
    const bool empty = ! Helpers::hasClips(edit);
    if (emptyHint != nullptr)
        emptyHint->setVisible(empty);
    if (legend != nullptr)
        legend->setVisible(! empty);  // no colours to explain yet
}

EditComponent::~EditComponent() {
    editViewState.selectionManager.removeChangeListener(this);
    tracksContainer.removeMouseListener(this);
    edit.engine.getPropertyStorage().getPropertiesFile().removeChangeListener(this);
    edit.state.removeListener(this);
    editViewState.zoom.removeListener(this);
}

void EditComponent::changeListenerCallback(ChangeBroadcaster* source) {
    if (source == &editViewState.selectionManager)
        showDevicesOfSelection();
    else
        markAndUpdate(updateSizes);  // the app's settings: View > Keys
}

void EditComponent::showDevicesOfSelection() {
    auto& selection = editViewState.selectionManager;
    te::Track* track = selection.getFirstItemOfType<te::Track>();
    if (track == nullptr)
        if (auto* clip = selection.getFirstItemOfType<te::Clip>())
            track = clip->getTrack();
    if (track != nullptr)
        devicesPanel->setCurrentTrack(track);
}

bool EditComponent::updateClipEditor() {
    const auto id = editViewState.clipEditorClip.get();
    auto* clip = id.isValid() ? te::findClipForID(edit, id) : nullptr;
    const bool wasOpen = clipEditor != nullptr;
    if (clip == nullptr || ! ClipEditorPanel::canEdit(*clip)) {
        clipEditor.reset();
        clipEditorDivider.reset();
    } else {
        if (clipEditor == nullptr) {
            clipEditor = std::make_unique<ClipEditorPanel>(editViewState, grid);
            addAndMakeVisible(*clipEditor);
            clipEditorDivider = std::make_unique<ClipEditorDivider>(editViewState);
            addAndMakeVisible(*clipEditorDivider);
        }
        clipEditor->setClip(*clip);  // again for the same id: undoing a deletion makes another object of the clip
    }
    return wasOpen != (clipEditor != nullptr);
}

void EditComponent::openClipOf(Component* c) {
    for (; c != nullptr && c != this; c = c->getParentComponent()) {
        te::Clip* clip = nullptr;
        if (auto* body = dynamic_cast<ClipComponent*>(c))
            clip = &body->getClip();
        else if (auto* header = dynamic_cast<ClipHeader*>(c))
            clip = &header->getClip();
        if (clip == nullptr)
            continue;
        if (ClipEditorPanel::canEdit(*clip)) {
            editViewState.clipEditorClip = clip->itemID;
            // The open clip is the selected one, as after a click on its header: Track Devices show its track
            if (! editViewState.disableClipSelection)
                editViewState.selectionManager.selectOnly(clip);
        }
        return;
    }
}

void EditComponent::valueTreePropertyChanged(juce::ValueTree& v, const juce::Identifier& i) {
    if (v.hasType(IDs::EDITVIEWSTATE)) {
        if (i == IDs::headersWidth || i == IDs::vizScopesWidth || i == IDs::footersWidth
            || i == IDs::clipEditorHeight) {
            markAndUpdate(updateSizes);
        } else if (i == IDs::vizScopesShare) {
            tracksContainer.resized();  // the rows keep their size, and share it anew
        } else if (i == IDs::clipEditorClip) {
            markAndUpdate(updateOpenClip);
        }
    } else if (v.hasType(IDs::VIEWSTATE) && i == IDs::paintMode) {
        markAndUpdate(updateSizes);  // a track showing notes, or no longer: the keys' column comes or goes
    } else if (te::Clip::isClipState(v) && (i == te::IDs::start || i == te::IDs::length)) {
        markAndUpdate(updateScrollRange);
    }
}

void EditComponent::valueTreeChildAdded(ValueTree&, ValueTree& c) {
    if (te::Clip::isClipState(c) || te::TrackList::isTrack(c)) {
        markAndUpdate(updateScrollRange);
        markAndUpdate(updateEmpty);
        markAndUpdate(updateSizes);  // the first PSG clip brings the keys' column
        markAndUpdate(updateOpenClip);  // undoing the open clip's deletion brings it back
    }
}

void EditComponent::valueTreeChildRemoved(ValueTree&, ValueTree& c, int) {
    if (te::Clip::isClipState(c) || te::TrackList::isTrack(c)) {
        markAndUpdate(updateScrollRange);
        markAndUpdate(updateEmpty);
        markAndUpdate(updateSizes);
        markAndUpdate(updateOpenClip);  // the open clip, or its track, may be the one deleted
    }
}

void EditComponent::viewRangeChanged() {
    updateScrollBar();
}

void EditComponent::updateScrollBar() {
    const auto view = editViewState.zoom.getRange();
    const auto end = jmax(te::toPosition(edit.getLength()), view.getEnd());
    timeScrollBar.setRangeLimits(0.0, end.inSeconds(), dontSendNotification);
    timeScrollBar.setCurrentRange(view.getStart().inSeconds(), view.getLength().inSeconds(), dontSendNotification);
}

void EditComponent::scrollBarMoved(ScrollBar*, double newRangeStart) {
    editViewState.zoom.setStart(te::TimePosition::fromSeconds(newRangeStart));
}

void EditComponent::handleAsyncUpdate() {
    if (compareAndReset(updateOpenClip) && options.showEditingPanels && updateClipEditor())
        updateSizes = true;
    if (compareAndReset(updateSizes)) {
        resized();
        tracksContainer.resized();  // its size may be the same, and the timeline's left edge in it not
    }
    if (compareAndReset(updateScrollRange))
        updateScrollBar();
    if (compareAndReset(updateEmpty))
        updateEmptyHint();
}

void EditComponent::paint(Graphics& g) {
    g.fillAll(editViewState.isVizClassic() ? Colors::VizClassic::background
                                           : getLookAndFeel().findColour(ResizableWindow::backgroundColourId));
}

void EditComponent::resized() {
    // also get called on updated zoom
    const int rulerHeight = editViewState.vizMode ? 0 : 24;
    const auto timelineLeft = editViewState.getTimelineLeft();
    const auto scrollbarWidth = getLookAndFeel().getDefaultScrollbarWidth();
    auto r = getLocalBounds();

    const auto stack = computeEditStack(getHeight(), options.showEditingPanels, clipEditor != nullptr,
                                        editViewState.clipEditorHeight);
    if (devicesPanel != nullptr)
        devicesPanel->setBounds(r.removeFromBottom(stack.devices));
    if (clipEditor != nullptr) {
        clipEditor->setVisible(stack.editor > 0);  // a window too short has no room for it
        clipEditor->setBounds(r.removeFromBottom(stack.editor));
        clipEditor->setLeftColumnWidth(timelineLeft);
        clipEditorDivider->setVisible(stack.editor > 0);
        clipEditorDivider->setBounds(r.removeFromBottom(stack.divider));
    }
    auto scrollBarArea = r.removeFromBottom(editViewState.vizMode ? 0 : scrollbarWidth);
    const int tracksHeight = r.getHeight() - rulerHeight;

    // fitted tracks below their minimum height scroll, and their scrollbar takes the right edge
    const bool fittedTracksScroll = options.autoFitTrackHeights && tracksContainer.getMinimumHeight() > tracksHeight;
    const auto footerWidth = editViewState.getTrackFooterWidth() + (fittedTracksScroll ? scrollbarWidth : 0);

    editViewState.zoom.setViewWidthPx(r.getWidth() - timelineLeft - footerWidth);
    const auto timeline = [=](Rectangle<int> b) {
        return b.withTrimmedLeft(timelineLeft).withTrimmedRight(footerWidth);
    };
    timeScrollBar.setBounds(timeline(scrollBarArea));
    playhead.setBounds(timeline(r));
    const auto rulerRow = r.removeFromTop(rulerHeight);
    ruler.setBounds(timeline(rulerRow));
    playhead.noGrabArea = playhead.getLocalArea(&ruler, ruler.getLoopStripBounds());
    loopLines.setBounds(timeline(r));
    if (legend != nullptr)
        legend->setTopRightPosition(timeline(r).getRight() - ClipHeader::padX,
                                    r.getY() + ClipComponent::ringWidth + ClipHeader::padY);
    if (emptyHint != nullptr) {
        const auto font = emptyHint->getFont();
        int textWidth = 0;
        for (const auto& line : StringArray::fromLines(emptyHint->getText()))
            textWidth = jmax(textWidth, GlyphArrangement::getStringWidthInt(font, line));
        emptyHint->setBounds(timeline(r).withSizeKeepingCentre(textWidth + 48, roundToInt(font.getHeight() * 2) + 32));
    }
    trackViewport.setBounds(r);
    if (options.autoFitTrackHeights)
        tracksContainer.setBounds(r.withTrimmedRight(fittedTracksScroll ? scrollbarWidth : 0)
                                   .withHeight(jmax(r.getHeight(), tracksContainer.getMinimumHeight())));
    else
        tracksContainer.setBounds(r.withHeight(jmax(tracksContainer.getIdealHeight(), r.getHeight())));
}

void EditComponent::mouseDown(const MouseEvent& e) {
    middleDragging = e.mods.isMiddleButtonDown();
    if (middleDragging)
        editViewState.zoom.beginDrag();
}

void EditComponent::mouseDrag(const MouseEvent& e) {
    if (middleDragging) {
        auto r = e.getEventRelativeTo(&ruler);  // ruler x is timeline x
        editViewState.zoom.dragBy(r.getMouseDownX(), r.getDistanceFromDragStartX(), r.getDistanceFromDragStartY());
    }
}

void EditComponent::mouseUp(const MouseEvent&) {
    if (middleDragging)  // whatever buttons are reported now, or following stays off
        editViewState.zoom.endDrag();
    middleDragging = false;
}

void EditComponent::mouseDoubleClick(const MouseEvent& e) {
    if (options.showEditingPanels && opensClip(e.mods))
        openClipOf(e.eventComponent);
}

void EditComponent::TimeScrollBar::mouseDown(const MouseEvent& e) {
    zoom.beginDrag();
    zoom.suspendFollow();  // grabbing the scrollbar takes the view by hand
    ScrollBar::mouseDown(e);
}

void EditComponent::TimeScrollBar::mouseUp(const MouseEvent& e) {
    ScrollBar::mouseUp(e);
    zoom.endDrag();
}

void EditComponent::TimeScrollBar::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) {
    ruler.mouseWheelMove(e.getEventRelativeTo(&ruler), wheel);  // same x as the ruler above
}

void EditComponent::TimeScrollBar::mouseMagnify(const MouseEvent& e, float scale) {
    ruler.mouseMagnify(e.getEventRelativeTo(&ruler), scale);
}

void EditComponent::ZoomableViewport::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) {
    if (e.mods.isCommandDown()) {
        editViewState.zoom.zoomAroundX(wheel.deltaY, e.x - editViewState.getTimelineLeft());
    } else if (e.mods.isShiftDown() || (fittedTracks && ! getVerticalScrollBar().isVisible())
               || std::abs(wheel.deltaX) > std::abs(wheel.deltaY)) {
        // sideways swipes, and any wheel over fitted tracks that don't scroll (Player), scroll the timeline
        editViewState.zoom.scrollByWheel(wheel);
    } else {
        Viewport::mouseWheelMove(e, wheel);
    }
}

void EditComponent::ZoomableViewport::mouseMagnify(const MouseEvent& e, float scale) {
    editViewState.zoom.magnifyAroundX(scale, e.x - editViewState.getTimelineLeft());
}

}  // namespace MoTool
