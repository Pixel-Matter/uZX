#pragma once

#include <JuceHeader.h>

#include <functional>
#include <vector>

#include "../common/Icons.h"
#include "../../viewmodels/InstrumentChoices.h"
#include "../../viewmodels/timeline/TrackNotes.h"

namespace MoTool {

namespace uZX { class ChipInstrumentPlugin; }

//==============================================================================
/** The project's instruments, a column beside a MIDI clip's notes: each with its colour, its slot and its name. The
    chosen one is the one the track's instrument device shows (uZX::ChipInstrumentPlugin::getShownSlot): new
    notes get it, and the buttons under the list give it to the selected notes or to the open clip. The row of the
    clip's own is marked. Without that device on the track there is nothing to choose. */
class InstrumentsPanel : public Component, private ListBoxModel
{
public:
    explicit InstrumentsPanel(tracktion::Edit&);
    ~InstrumentsPanel() override;

    /** The open clip and its track's notes, which outlive this or are set again. */
    void setClip(tracktion::MidiClip* clip, TrackNotes* notes);
    /** To call when the selection of the notes changed. */
    void selectionChanged();

    /** Shows the menu of a right click: PopupMenu's own way, unless a test has another. */
    std::function<void(PopupMenu)> showMenu = [](PopupMenu menu) { menu.showMenuAsync({}); };

    void paint(Graphics& g) override;
    void resized() override;

    static constexpr int width = 152;

private:
    int getNumRows() override { return static_cast<int>(rows.size()); }
    void paintListBoxItem(int row, Graphics& g, int rowWidth, int rowHeight, bool isSelected) override;
    void selectedRowsChanged(int lastRow) override;
    void listBoxItemClicked(int row, const MouseEvent& e) override;
    void listBoxItemDoubleClicked(int row, const MouseEvent&) override { editName(row); }

    void update();
    /** Lets the name of a row's instrument be typed over it. */
    void editName(int row);
    uZX::ChipInstrumentPlugin* getDevice() const;

    tracktion::Edit& edit;
    InstrumentChoices choices {edit};
    std::vector<InstrumentChoices::Choice> rows;
    tracktion::SafeSelectable<tracktion::MidiClip> openClip;
    juce::WeakReference<TrackNotes> trackNotes;

    IconButton addButton {"New Instrument", Icons::add()};
    ListBox list {{}, this};
    Label nameEditor;
    int renamedSlot = 0;  // while the name editor is there
    TextButton toNotes {"To Notes"}, toClip {"To Clip"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(InstrumentsPanel)
};

}  // namespace MoTool
