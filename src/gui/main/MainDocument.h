#pragma once

#include <JuceHeader.h>

#include "../timeline/EditComponent.h"
#include "../common/MoTooltipWindow.h"
#include "../common/Transport.h"
#include "../../util/Helpers.h"


using namespace juce;

namespace MoTool {

//==============================================================================

class MainDocumentComponent: public Component,
                             public FileDragAndDropTarget {
public:

    explicit MainDocumentComponent(te::Edit& edit, EditViewState& evs)
        : edit_ {edit}
        , transportBar_ {evs}
        , editComponent_ {edit, evs}
        // , footer_        {edit_.engine,}
    {
        addAndMakeVisible(transportBar_);
        addAndMakeVisible(editComponent_);
        // addAndMakeVisible(footer_);
    }

    ~MainDocumentComponent() override {}

    /** The open MIDI clip's note editor; nullptr while there is none. */
    NoteEditorComponent* getNoteEditor() const { return editComponent_.getNoteEditor(); }

    void resized() override {
        auto r = getLocalBounds();
        transportBar_.setBounds(r.removeFromTop(TransportBar::height));
        editComponent_.setBounds(r);
    }

    bool isInterestedInFileDrag(const StringArray& paths) override {
        return std::ranges::any_of(paths, [](const String& path) { return Helpers::isTuneFile(File(path)); });
    }

    /** Adds the dropped PSG files and tracker modules on new tracks. */
    void filesDropped(const StringArray& paths, int /*x*/, int /*y*/) override {
        Array<File> files;
        for (auto& path : paths)
            if (Helpers::isTuneFile(File(path)))
                files.add(File(path));

        Helpers::withTurboSoundSet(files, [safeEdit = te::SafeSelectable<te::Edit>(edit_)](const Array<File>& set) {
            if (safeEdit != nullptr)
                Helpers::importPsgFiles(*safeEdit.get(), set);
        });
    }

private:
    te::Edit& edit_;
    TransportBar transportBar_;
    EditComponent editComponent_;  // former AudioTimeline
    MoTooltipWindow tooltips_ {this};  // without one in the window, no tooltip in it shows
    // FooterBar footer_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainDocumentComponent)
};

}  // namespace MoTool
