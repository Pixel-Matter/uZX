#pragma once

#include <JuceHeader.h>

#include "TimelineGrid.h"
#include "../../controllers/EditState.h"
#include "../../models/PsgClip.h"


namespace MoTool {


class PsgParamList {
public:
    PsgParamList(const PsgClip& c, PsgParamType type);
    ~PsgParamList();

    int size() const;
    ParameterScale getScale() const;
    int findIndex(te::TimePosition pos) const;
    int findPrevActiveIndex(int idx) const;
    bool isActive(int idx) const;
    te::TimePosition getTime(int idx) const;
    float getValue(int idx) const;
    float getValueAt(te::TimePosition time) const;

private:
    const PsgClip& clip;
    const PsgParamType paramType;
    const Array<PsgParamFrame*>& frames;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PsgParamList)
};


/** Shows one parameter of a PSG clip as a stepped line. Display only: a click selects the clip. */
class PsgParamEditorComponent: public Component,
                               private ZoomViewState::Listener,
                               private TimelineGrid::Listener,
                               private ChangeListener
{
public:
    PsgParamEditorComponent(EditViewState& evs, TimelineGrid& g);
    ~PsgParamEditorComponent() override;

    /** Shows `clip` until another is set, whatever is selected; nullptr shows none. */
    void setClip(PsgClip* clip);
    void setCurrentParam(PsgParamType param);
    PsgParamType getCurrentParam() const { return currentParam; }
    /** False before a clip is set, and once the shown clip is deleted. */
    bool hasClip() const { return currentClip.get() != nullptr; }

    void paint(Graphics& g) override;
    bool hitTest(int x, int y) override;
    void mouseDown(const MouseEvent& e) override;
    void mouseEnter(const MouseEvent&) override { repaint(); }
    void mouseExit(const MouseEvent&) override { repaint(); }

private:
    void viewRangeChanged() override { repaint(); }
    void gridChanged() override { repaint(); }
    // The selection: the clip is drawn highlighted while it is selected
    void changeListenerCallback(ChangeBroadcaster*) override { repaint(); }

    float timeToX(te::TimePosition t) const;
    te::TimePosition xToTime(float x) const;
    float valueToY(float value) const;
    Point<float> getPosition(const PsgParamList& params, int idx) const;
    void paintGrid(Graphics& g);

    static constexpr float pointRadius = 5.0f;

    EditViewState& editViewState;
    TimelineGrid& grid;
    // Frames are read through the clip at each use, so a deleted clip leaves nothing dangling
    tracktion::SafeSelectable<PsgClip> currentClip;
    PsgParamType currentParam;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PsgParamEditorComponent)
};


/** Wrapper component that adds parameter type selector in the left padding. It starts on the parameter
    chosen last in this view (EditViewState::clipEditorPsgParameter), and a click on a row is the next choice. */
class PsgParamEditorWrapper : public Component,
                               private ListBoxModel {
public:
    PsgParamEditorWrapper(EditViewState& evs, TimelineGrid& g);
    ~PsgParamEditorWrapper() override;
    /** The clip whose parameters are shown: see PsgParamEditorComponent::setClip(). */
    void setClip(PsgClip* clip);
    /** The width of the parameter list. The editor takes the rest, so the owner gives the width that starts
        the editor at the timeline's left edge (EditViewState::getTimelineLeft). 0 until set. */
    void setListWidth(int width);
    void resized() override;
    void paint(Graphics& g) override;

    // ListBoxModel overrides
    int getNumRows() override;
    void paintListBoxItem(int rowNumber, Graphics& g, int width, int height, bool rowIsSelected) override;
    void listBoxItemClicked(int row, const MouseEvent&) override;

private:
    EditViewState& editViewState_;  // keeps the chosen parameter (clipEditorPsgParameter)
    PsgParamEditorComponent editor_;
    ListBox paramList_;
    int listWidth_ = 0;

    std::vector<PsgParamType::Enum> paramTypes_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PsgParamEditorWrapper)
};


}  // namespace MoTool