#pragma once

#include <JuceHeader.h>

#include "../../controllers/EditState.h"

namespace MoTool {

class RulerComponent;

//==============================================================================
/** The scroll bar under a time view: where the view's range lies in the project, from 0 to the end of the
    last clip, or to the view's end when that is later. Dragged, it scrolls the view; it follows the view
    however that is moved, and the project as its clips change.

    It lies under the view's ruler, at the same x: wheel and pinch over it act as on the ruler, and a drag
    holds the view like a ruler drag. It stays in place while the whole project is in view. */
class TimeScrollBar : public ScrollBar,
                      private ScrollBar::Listener,
                      private ZoomViewState::Listener,
                      private ValueTree::Listener
{
public:
    /** `ruler` is the ruler of the bar's view: the bar shows and scrolls the time axis that ruler is on
        (RulerComponent::getZoom), so the two can't be of different views. */
    TimeScrollBar(tracktion::Edit& e, RulerComponent& r);
    ~TimeScrollBar() override;

    void mouseDown(const MouseEvent& e) override;
    void mouseUp(const MouseEvent& e) override;
    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override;
    void mouseMagnify(const MouseEvent& e, float scale) override;

private:
    /** Shows the view's range in the project, as both are now. */
    void updateRange();

    void scrollBarMoved(ScrollBar*, double newRangeStart) override;
    void viewRangeChanged() override;
    void valueTreePropertyChanged(ValueTree&, const Identifier&) override;
    void valueTreeChildAdded(ValueTree&, ValueTree&) override;
    void valueTreeChildRemoved(ValueTree&, ValueTree&, int) override;

    tracktion::Edit& edit;
    RulerComponent& ruler;
    ZoomViewState& zoom;  // the ruler's

    /** The project's length is read again once the message loop is back: by then the engine has the clip
        that came, went or moved, and a burst of such changes is one update. */
    struct LengthUpdate : public juce::AsyncUpdater
    {
        explicit LengthUpdate(TimeScrollBar& b) : bar(b) {}
        ~LengthUpdate() override { cancelPendingUpdate(); }
        void handleAsyncUpdate() override { bar.updateRange(); }
        TimeScrollBar& bar;
    };
    LengthUpdate lengthUpdate {*this};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TimeScrollBar)
};

}  // namespace MoTool
