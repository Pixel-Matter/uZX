#pragma once

#include <JuceHeader.h>

#include "../models/Ids.h"
#include "../util/FileOps.h"

namespace MoTool {

/** How an edit's view stood when it was opened: its zoom and scroll, its panels, and the playhead. None of
    them is a change of the edit, so EditFileOps::autoSaveEdit() leaves a file alone when only they moved.
    This tells whether they did, for an app that keeps them. Create one per edit, once it is shown. */
class OpenedView
{
public:
    explicit OpenedView(tracktion::Edit& e)
        : edit_(e), opened_(read(e)), fileTime_(e.editFileRetriever().getLastModificationTime()) {}

    /** The save an app makes on its own when it lets the edit go: autoSaveEdit(), and also of a view that has
        moved. No alert says when a view can't be saved: the user has changed nothing. */
    void autoSave() const {
        if (! needsSaving() || ! EditFileOps::saveEdit(edit_, false, true, false))
            EditFileOps::autoSaveEdit(edit_);
    }

private:
    struct View
    {
        juce::ValueTree settings, zoom;
        double playhead = 0.0;
    };

    static View read(const tracktion::Edit& edit) {
        const auto copyOf = [&](const juce::Identifier& type) { return edit.state.getChildWithName(type).createCopy(); };
        return {copyOf(IDs::EDITVIEWSTATE), copyOf(IDs::ZOOMVIEWSTATE),
                edit.state.getChildWithName(tracktion::IDs::TRANSPORT)[tracktion::IDs::position]};
    }

    bool hasMoved() const {
        const auto now = read(edit_);
        return std::abs(now.playhead - opened_.playhead) > 1.0e-6 || ! now.settings.isEquivalentTo(opened_.settings)
            || ! now.zoom.isEquivalentTo(opened_.zoom);
    }

    bool needsSaving() const {
        const auto file = edit_.editFileRetriever();
        // An edit that changed, and a working one, is autoSaveEdit()'s
        return file.existsAsFile() && ! edit_.hasChangedSinceSaved() && ! EditFileOps::isWorkingEdit(edit_)
            && hasMoved() && file.hasWriteAccess() && isStillOurs(file);
    }

    /** Whether the file is in this build's format, and holds what the edit does but for the view: as it was
        opened, or as the edit was last saved. What another program wrote there since is not written over. */
    bool isStillOurs(const juce::File& file) const {
        const auto root = juce::XmlDocument(file).getDocumentElement(true);
        if (root == nullptr || EditFileOps::readEditFormatVersion(file) != EditFileOps::editFormatVersion)
            return false;
        const auto change = edit_.state[tracktion::IDs::lastSignificantChange].toString();
        return file.getLastModificationTime() == fileTime_
            || (change.isNotEmpty() && root->getStringAttribute(tracktion::IDs::lastSignificantChange) == change);
    }

    tracktion::Edit& edit_;
    const View opened_;
    const juce::Time fileTime_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OpenedView)
};

}  // namespace MoTool
