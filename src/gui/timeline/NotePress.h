#pragma once

#include <JuceHeader.h>

#include "../../controllers/EditState.h"
#include "../../viewmodels/timeline/TrackNotes.h"

namespace MoTool {

//==============================================================================
/** A press of the mouse on a note, wherever the clip editor shows one to press: what it is to the selected
    notes and to the open clip, by the button and the keys held as the button goes down. In one place, so a
    note is pressed alike wherever it is shown. It knows the notes, the view and those keys, and no component:
    where a note is, and what a drag does to it, is the component's.

    - Without Shift or Cmd the press has hold of the note. A note that was not selected is selected alone.
      One that was keeps the others selected with it through the press, for a drag that is theirs too, and
      is selected alone when the press ends as a click: endAsClick().
    - With Cmd the note is added to the selected notes, or taken out of them when it is one.
    - With Shift it is added, and never taken out.
    - With Shift or Cmd the press has hold of no note: it changes what is selected, and that is all it does.

    The note's clip becomes the open one (ClipEditor::show), which leaves the notes selected: the open clip
    follows the work. */
namespace NotePress {

/** Whether a press with these buttons is for the notes: the left one, unless it is the menu's click, which
    is the right button and, on a Mac, the left one with Ctrl. */
bool isForNotes(const ModifierKeys& mods);

/** Whether a press with these keys adds to the selected notes, and leaves those selected already: with Shift
    or Cmd. */
bool addsToSelection(const ModifierKeys& mods);

/** What a press on a note came to. */
enum class Outcome
{
    held,       // the press has hold of the note, which is selected: alone, or with those selected before
    selected,   // with Shift or Cmd: the note is one of the selected notes, and the press holds none
    deselected  // with Cmd, on a selected note: it was taken out of the selected notes
};

/** A button went down on `note`, a row of `notes`, with `mods` held. Selects as said above, and makes the
    note's clip the view's open one where it is not `openClip`, the clip the notes are shown around. */
Outcome begin(EditViewState& view, TrackNotes& notes, const TrackNotes::Note& note, const tracktion::Clip* openClip,
              const ModifierKeys& mods);

/** The press that has hold of `heldNote` ended as a click: the note is selected alone. Nothing happens for a
    note that has gone since. */
void endAsClick(TrackNotes& notes, const ValueTree& heldNote);

}  // namespace NotePress

}  // namespace MoTool
