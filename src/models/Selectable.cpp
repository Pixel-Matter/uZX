#include <JuceHeader.h>

#include "NoteEdits.h"

#include <algorithm>
#include <vector>

using namespace tracktion;

// Theese are classes for selectable objects
// see https://forum.juce.com/t/deleteselected-issues/53935

namespace MoTool {

class ClipSelectableClass : public SelectableClass{
public:
    void deleteSelected(const DeleteSelectedParams& params) override {
        for (auto* elem : params.items) {
            if (auto* clip = dynamic_cast<Clip*>(elem)) {
                if (auto* sm = params.selectionManager) {
                    sm->deselect(clip);
                    clip->removeFromParent();
                }
            }
        }
    }
};
DECLARE_SELECTABLE_CLASS(Clip)


class TrackSelectableClass : public SelectableClass {
public:
    void deleteSelected(const DeleteSelectedParams& params) override {
        for (auto* elem : params.items) {
            if (auto* track = dynamic_cast<Track*>(elem)) {
                if (!(track->isMarkerTrack() || track->isTempoTrack() || track->isChordTrack())) {
                    if (auto* sm = params.selectionManager) {
                        sm->deselect(track);
                        track->edit.deleteTrack(track);
                    }
                }
            }
        }
    }
};
DECLARE_SELECTABLE_CLASS(Track)


class PluginSelectableClass : public SelectableClass {
    public:
        void deleteSelected(const DeleteSelectedParams& params) override {
            for (auto* elem : params.items) {
                if (auto* plugin = dynamic_cast<Plugin*>(elem)) {
                    if (auto* sm = params.selectionManager) {
                        sm->deselect(plugin);
                        plugin->deleteFromParent();
                    }
                }
            }
        }
};
DECLARE_SELECTABLE_CLASS(Plugin)


/** The selected notes of a note editor: TrackNotes puts them in the SelectionManager, and holds their clips. */
class SelectedMidiEventsSelectableClass : public SelectableClass
{
public:
    void deleteSelected(const DeleteSelectedParams& params) override {
        for (auto* elem : params.items) {
            if (auto* events = dynamic_cast<SelectedMidiEvents*>(elem)) {
                // The selection's note pointers are looked up among the notes its clips have now, and not read:
                // the engine can free a note without a word to a selection (see TrackNotes)
                const auto& selectedNotes = events->getSelectedNotes();
                std::vector<const MidiNote*> selected(selectedNotes.begin(), selectedNotes.end());
                std::ranges::sort(selected);

                // The trees are copied first: a note that goes leaves the selection, and the last one takes it
                // out of its manager
                NoteEdits::Clips clips;
                std::vector<juce::ValueTree> notes;
                for (auto* clip : events->getClips()) {
                    if (! clip->hasValidSequence())
                        continue;
                    clips.push_back(clip);
                    for (const auto* note : clip->getSequence().getNotes())
                        if (std::ranges::binary_search(selected, note))
                            notes.push_back(note->state);
                }
                if (notes.empty())
                    continue;  // no step for nothing

                auto& undo = events->getEdit().getUndoManager();
                undo.beginNewTransaction("Delete Notes");
                NoteEdits::deleteNotes(clips, notes, undo);
            }
        }
    }
};
DECLARE_SELECTABLE_CLASS(SelectedMidiEvents)

} // namespace MoTool
