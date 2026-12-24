#include "DetailsPanelComponent.h"

#include "../common/LookAndFeel.h"
#include "PsgParamEditorComponent.h"
#include "TimelineGrid.h"
#include "../devices/TrackDevicesPanel.h"

namespace MoTool {

DetailsPanelComponent::DetailsPanelComponent(EditViewState& evs, TimelineGrid& g) : editViewState(evs) {
    tabbedComponent.setOutline(0);
    clipParameters = new PsgParamEditorWrapper(evs, g);
    tabbedComponent.addTab("Clip Parameters", Colors::Theme::background, clipParameters, true);
    devicesPanel = new TrackDevicesPanel(evs);
    tabbedComponent.addTab("Track Devices", Colors::Theme::background, devicesPanel, true);

    addAndMakeVisible(tabbedComponent);

    editViewState.selectionManager.addChangeListener(this);

    updateTabVisibility();
}

DetailsPanelComponent::~DetailsPanelComponent() {
    editViewState.selectionManager.removeChangeListener(this);
}

void DetailsPanelComponent::paint(Graphics& g) {
    g.fillAll(Colors::Theme::backgroundAlt);
}

void DetailsPanelComponent::resized() {
    const int leftMargin = 8;
    auto bounds = getLocalBounds();
    bounds.removeFromLeft(leftMargin);
    tabbedComponent.setBounds(bounds.reduced(0, 8));
    // EditComponent calls this when the timeline's left edge moves too: Clip Parameters starts its editor
    // there, after the margin, the tabs and its list, though the panel keeps its size
    clipParameters->setListWidth(editViewState.getTimelineLeft() - tabbedComponent.getTabBarDepth() - leftMargin);
}

void DetailsPanelComponent::changeListenerCallback(juce::ChangeBroadcaster* source) {
    if (source == &editViewState.selectionManager) {
        if (auto* track = editViewState.selectionManager.getFirstItemOfType<tracktion::Track>())
            devicesPanel->setCurrentTrack(track);
        // Clip Parameters keeps showing the last PSG clip while something else is selected
        if (auto* clip = editViewState.selectionManager.getFirstItemOfType<PsgClip>())
            clipParameters->setClip(clip);
        updateTabVisibility();
    }
}

void DetailsPanelComponent::updateTabVisibility() {
    auto* psgClip = editViewState.selectionManager.getFirstItemOfType<PsgClip>();
    auto* track = editViewState.selectionManager.getFirstItemOfType<tracktion::Track>();

    if (psgClip) {
        // auto parametersTabName = psgClip->getName().isNotEmpty() ? psgClip->getName() : "Clip Parameters";
        // tabbedComponent.setTabName(0, parametersTabName);
        tabbedComponent.setCurrentTabIndex(0, true);
    } else if (track) {
        // auto devicesTabName = track->getName().isNotEmpty() ? track->getName() : "Track Devices";
        // tabbedComponent.setTabName(1, devicesTabName);
        tabbedComponent.setCurrentTabIndex(1, true);
    }
}

}  // namespace MoTool