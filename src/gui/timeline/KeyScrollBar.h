#pragma once

#include <JuceHeader.h>

namespace MoTool {

class NoteEditorComponent;

//==============================================================================
/** The scroll bar beside the note editor: which of MIDI's keys it shows, the highest on top as the lanes are.
    Dragged, it scrolls the keys; it follows them however they are scrolled, and the editor's height.

    A wheel over it acts as over the keys. It stays in place while all the keys are in view. */
class KeyScrollBar : public ScrollBar,
                     private ScrollBar::Listener
{
public:
    /** The bar hears of the keys by the editor's onShownKeysChange, which is the bar's until it goes. */
    explicit KeyScrollBar(NoteEditorComponent& e);
    ~KeyScrollBar() override;

    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override;

private:
    void updateRange();
    void scrollBarMoved(ScrollBar*, double newRangeStart) override;

    NoteEditorComponent& editor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KeyScrollBar)
};

}  // namespace MoTool
