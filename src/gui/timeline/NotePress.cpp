#include "NotePress.h"

#include "ClipEditorContent.h"

namespace MoTool::NotePress {

bool isForNotes(const ModifierKeys& mods) {
    return mods.isLeftButtonDown() && ! mods.isPopupMenu();
}

bool addsToSelection(const ModifierKeys& mods) {
    return mods.isShiftDown() || mods.isCommandDown();
}

Outcome begin(EditViewState& view, TrackNotes& notes, const TrackNotes::Note& note, const tracktion::Clip* openClip,
              const ModifierKeys& mods) {
    // The open clip follows the work. The notes stay selected: ClipEditor::open would select the clip
    if (note.clip != nullptr && note.clip.get() != openClip)
        ClipEditor::show(view, *note.clip);
    if (mods.isCommandDown()) {
        notes.toggle(note.state);
        return note.selected ? Outcome::deselected : Outcome::selected;
    }
    if (mods.isShiftDown()) {
        if (! note.selected)
            notes.toggle(note.state);
        return Outcome::selected;
    }
    // A selected note keeps the others selected with it, unless this is a click: a drag is theirs too
    if (! note.selected)
        notes.selectOnly(note.state);
    return Outcome::held;
}

void endAsClick(TrackNotes& notes, const ValueTree& heldNote) {
    notes.selectOnly(heldNote);
}

}  // namespace MoTool::NotePress
