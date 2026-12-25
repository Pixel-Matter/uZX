#include <JuceHeader.h>

#include "NoteEdits.h"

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


/** The selected notes of a note editor: TrackNotes puts them in the SelectionManager. */
class SelectedMidiEventsSelectableClass : public SelectableClass {
public:
    void deleteSelected(const DeleteSelectedParams& params) override {
        for (auto* elem : params.items) {
            if (auto* events = dynamic_cast<SelectedMidiEvents*>(elem)) {
                // Copied first: a note that goes leaves the selection, and the last one takes it out of its manager
                std::vector<juce::ValueTree> notes;
                for (auto* note : events->getSelectedNotes())
                    notes.push_back(note->state);
                const auto clips = events->getClips();

                auto& undo = events->getEdit().getUndoManager();
                undo.beginNewTransaction("Delete Notes");
                for (auto* clip : clips)
                    NoteEdits::deleteNotes(*clip, notes, undo);
            }
        }
    }
};
DECLARE_SELECTABLE_CLASS(SelectedMidiEvents)

} // namespace MoTool
