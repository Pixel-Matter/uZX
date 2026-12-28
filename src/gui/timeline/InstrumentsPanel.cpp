#include "InstrumentsPanel.h"

#include "../common/LookAndFeel.h"
#include "../../models/InstrumentPalette.h"
#include "../../plugins/uZX/instrument/ChipInstrumentPlugin.h"

namespace MoTool {

InstrumentsPanel::InstrumentsPanel(tracktion::Edit& e) : edit(e) {
    choices.onChange = [this] { update(); };

    list.setRowHeight(20);
    list.setOutlineThickness(0);
    // The keys stay with the notes, playback and the commands (docs/ux.md)
    for (auto* c : std::initializer_list<Component*> {&list, &addButton, &toNotes, &toClip})
        c->setWantsKeyboardFocus(false);

    addButton.setTooltip("Add a copy of the chosen instrument to the project");
    addButton.onClick = [this] {
        if (auto* device = getDevice())
            device->addInstrument();
    };
    toNotes.setTooltip("Have the selected notes play the chosen instrument");
    toNotes.onClick = [this] {
        if (auto* device = getDevice(); device != nullptr && trackNotes != nullptr)
            trackNotes->setSelectedInstruments(device->getShownSlot());
    };
    toClip.setTooltip("Have the clip's notes that have no instrument of their own play the chosen one");
    toClip.onClick = [this] {
        if (auto* device = getDevice(); device != nullptr && openClip.get() != nullptr)
            InstrumentPalette::setClipInstrument(*openClip.get(), device->getShownSlot());
    };

    nameEditor.setFont(Fonts::ui(Fonts::body));
    nameEditor.onTextChange = [this] { InstrumentPalette::rename(edit, renamedSlot, nameEditor.getText()); };
    nameEditor.onEditorHide = [this] { nameEditor.setVisible(false); };

    for (auto* c : std::initializer_list<Component*> {&list, &addButton, &toNotes, &toClip})
        addAndMakeVisible(c);
    addChildComponent(nameEditor);
    update();
}

InstrumentsPanel::~InstrumentsPanel() = default;

uZX::ChipInstrumentPlugin* InstrumentsPanel::getDevice() const {
    const auto* clip = openClip.get();
    const auto* track = clip != nullptr ? clip->getTrack() : nullptr;
    return track != nullptr ? uZX::findInstrument(*track) : nullptr;
}

void InstrumentsPanel::setClip(tracktion::MidiClip* clip, TrackNotes* notes) {
    openClip = clip;
    trackNotes = notes;
    update();
}

void InstrumentsPanel::selectionChanged() {
    toNotes.setEnabled(getDevice() != nullptr && trackNotes != nullptr && ! trackNotes->getSelectedNotes().empty());
}

void InstrumentsPanel::update() {
    const auto* device = getDevice();
    rows = device != nullptr ? choices.get() : std::vector<InstrumentChoices::Choice>();
    list.updateContent();
    SparseSet<int> chosen;
    for (int row = 0; row < getNumRows(); ++row)
        if (rows[static_cast<size_t>(row)].slot == device->getShownSlot())
            chosen.addRange({row, row + 1});
    list.setSelectedRows(chosen, dontSendNotification);
    if (! chosen.isEmpty())
        list.scrollToEnsureRowIsOnscreen(chosen[0]);
    addButton.setEnabled(device != nullptr);
    toClip.setEnabled(device != nullptr);
    selectionChanged();
    list.repaint();
    repaint();
}

void InstrumentsPanel::selectedRowsChanged(int lastRow) {
    if (auto* device = getDevice(); device != nullptr && isPositiveAndBelow(lastRow, getNumRows()))
        device->showSlot(rows[static_cast<size_t>(lastRow)].slot);
}

void InstrumentsPanel::listBoxItemClicked(int row, const MouseEvent& e) {
    if (! e.mods.isPopupMenu() || ! isPositiveAndBelow(row, getNumRows()))
        return;
    const int slot = rows[static_cast<size_t>(row)].slot;
    const bool isInPalette = slot != InstrumentPalette::ownSlot;
    PopupMenu menu;
    menu.addItem("Rename", isInPalette, false, [panel = SafePointer(this), row] {
        if (panel != nullptr)
            panel->editName(row);
    });
    menu.addItem("Delete", isInPalette, false, [panel = SafePointer(this), slot] {
        if (panel != nullptr)
            InstrumentPalette::remove(panel->edit, slot);
    });
    showMenu(std::move(menu));
}

void InstrumentsPanel::editName(int row) {
    if (! isPositiveAndBelow(row, getNumRows()) || rows[static_cast<size_t>(row)].slot == InstrumentPalette::ownSlot)
        return;
    renamedSlot = rows[static_cast<size_t>(row)].slot;
    nameEditor.setText(rows[static_cast<size_t>(row)].name, dontSendNotification);
    nameEditor.setBounds(getLocalArea(&list, list.getRowPosition(row, true)));
    nameEditor.setVisible(true);
    nameEditor.showEditor();
}

void InstrumentsPanel::paintListBoxItem(int row, Graphics& g, int rowWidth, int rowHeight, bool isSelected) {
    if (! isPositiveAndBelow(row, getNumRows()))
        return;
    const auto& [slot, name] = rows[static_cast<size_t>(row)];
    auto area = Rectangle<int>(rowWidth, rowHeight);
    if (isSelected) {
        g.setColour(Colors::Theme::primary);
        g.fillRect(area);
    }
    area.reduce(Space::inset, 0);

    constexpr int swatch = 10, number = 24;
    g.setColour(InstrumentPalette::getColour(slot));
    g.fillRect(area.removeFromLeft(swatch).withSizeKeepingCentre(swatch, swatch));

    const auto text = isSelected ? Colors::Theme::light : Colors::Theme::textPrimary;
    const auto* clip = openClip.get();
    if (clip != nullptr && InstrumentPalette::getClipInstrument(*clip) == slot) {
        g.setFont(Fonts::ui(Fonts::caption));
        g.setColour(isSelected ? text : Colors::Theme::textSecondary);
        g.drawText("clip", area.removeFromRight(24), Justification::centredRight, false);
    }
    g.setFont(Fonts::ui(Fonts::body));
    g.setColour(text);
    g.drawText(String(slot), area.removeFromLeft(number), Justification::centredRight, false);
    area.removeFromLeft(Space::tight);
    g.drawText(name, area, Justification::centredLeft, true);
}

void InstrumentsPanel::paint(Graphics& g) {
    g.fillAll(Colors::Theme::backgroundAlt);
    auto header = getLocalBounds().removeFromTop(Controls::height).withTrimmedLeft(Space::margin);
    g.setFont(Fonts::ui(Fonts::body));
    g.setColour(Colors::Theme::textPrimary);
    g.drawText("Instruments", header, Justification::centredLeft, true);
    if (rows.empty()) {
        g.setColour(Colors::Theme::textSecondary);
        g.drawFittedText(String::fromUTF8("The track has no μZX Instrument"), list.getBounds().reduced(Space::margin),
                         Justification::centredTop, 3);
    }
}

void InstrumentsPanel::resized() {
    auto area = getLocalBounds();
    addButton.setBounds(area.removeFromTop(Controls::height).removeFromRight(Controls::height).reduced(Space::inset));
    auto buttons = area.removeFromBottom(Controls::height + 2 * Space::inset).reduced(Space::inset);
    toNotes.setBounds(buttons.removeFromLeft((buttons.getWidth() - Space::inset) / 2));
    toClip.setBounds(buttons.withTrimmedLeft(Space::inset));
    list.setBounds(area);
}

}  // namespace MoTool
