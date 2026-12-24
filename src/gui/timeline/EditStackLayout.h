#pragma once

#include <JuceHeader.h>

#include "../common/LookAndFeel.h"

namespace MoTool {

//==============================================================================
/** The heights of the zones EditComponent stacks, from the top: the tracks with their ruler and time scroll
    bar, the clip editor under its divider, and Track Devices. They add up to the height they were computed
    for. */
struct EditStackLayout
{
    int tracks = 0;
    int divider = 0;  // dragged to resize the editor; 0 while the editor is hidden
    int editor = 0;   // 0 while hidden
    int devices = 0;

    static constexpr int devicesHeight = 300;
    static constexpr int dividerHeight = Space::margin;
    static constexpr int minEditorHeight = 120;
    /** What the tracks keep beside a shown editor: the ruler, a track row at its least height and the
        time scroll bar. */
    static constexpr int minTracksHeight = 88;

    bool operator==(const EditStackLayout&) const = default;
};

/** Shares `height` between the zones. Without `panels` (the Player, Viz mode, a video) the tracks take all
    of it. With them Track Devices take their height first, and the tracks the rest.

    An open clip editor then takes `wantedEditorHeight` from the tracks, no less than its minimum and no more
    than leaves the tracks theirs. A height with no room for both minimums hides the editor: the caller keeps
    the height it wanted, for a taller window. */
inline EditStackLayout computeEditStack(int height, bool panels, bool editorOpen, int wantedEditorHeight) {
    EditStackLayout stack;
    const int total = jmax(0, height);
    if (panels) {
        stack.devices = jmin(EditStackLayout::devicesHeight, total);
        const int editorRoom =
            total - stack.devices - EditStackLayout::minTracksHeight - EditStackLayout::dividerHeight;
        if (editorOpen && editorRoom >= EditStackLayout::minEditorHeight) {
            stack.divider = EditStackLayout::dividerHeight;
            stack.editor = jlimit(EditStackLayout::minEditorHeight, editorRoom, wantedEditorHeight);
        }
    }
    stack.tracks = total - stack.devices - stack.divider - stack.editor;
    return stack;
}

}  // namespace MoTool
