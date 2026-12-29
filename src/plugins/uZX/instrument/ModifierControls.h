#pragma once

#include <JuceHeader.h>

#include <functional>
#include <memory>
#include <vector>

#include "InstrumentModifiers.h"
#include "../../../gui/common/ParamBindings.h"
#include "../../../gui/devices/DevicePanelItem.h"

namespace MoTool::uZX {

//==============================================================================
/** The controls of a layer's parameters or of a modifier's: they show what else sets those, and send a modifier to one
    from its right-click menu. */
class ModulatedControls
{
public:
    /** `show` is to show a modifier, by its number: one that is chosen in a menu, which can outlive the controls. */
    ModulatedControls(UndoManager& undo, std::function<void(int)> show) : undo_(undo), show_(std::move(show)) {}

    void add(WidgetParamEndpointBinding&);
    /** Follows a change of the instrument, whose parameters the controls set. */
    void update(const ValueTree& instrument, const ValueTree& owner);

private:
    void addToMenu(PopupMenu&, const String& parameter) const;

    UndoManager& undo_;
    std::function<void(int)> show_;
    ValueTree instrument_, owner_;
    std::vector<WidgetParamEndpointBinding*> controls_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModulatedControls)
};

//==============================================================================
/** The modifiers of an instrument by their names, a button each, and one that adds another. */
class ModifierList : public Component
{
public:
    explicit ModifierList(UndoManager&);

    /** Shows an instrument's modifiers, one of them as chosen: 0 for none. */
    void show(const ValueTree& instrument, int chosen);

    /** A modifier's button is pressed, or it is added: its number. */
    std::function<void(int)> onChoose;
    /** Shows the menu of kinds: a test chooses from it instead. */
    std::function<void(PopupMenu)> showMenu = [](PopupMenu menu) { menu.showMenuAsync({}); };

    void resized() override;

private:
    PopupMenu makeMenu();

    UndoManager& undo_;
    ValueTree instrument_;
    std::vector<ValueTree> modifiers_;
    GroupComponent group_{{}, "Modifiers"};
    std::vector<std::unique_ptr<TextButton>> buttons_;  // of modifiers_
    TextButton add_{"+"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModifierList)
};

//==============================================================================
/**
    One modifier: its settings, and a row for each parameter it is sent to, with the amount and what scales that.
    A modifier that is removed leaves it empty, for its owner to close.
*/
class ModifierEditor : public Component, private ValueTree::Listener, private AsyncUpdater
{
public:
    /** `show` is to show a modifier in its place, by its number, or none for 0. */
    ModifierEditor(const ValueTree& modifier, UndoManager&, std::function<void(int)> show);
    ~ModifierEditor() override;

    static constexpr int getNeededWidth() {
        return targetWidth + amountWidth + scaleWidth + rowHeight + 3 * gap + scrollBarWidth;
    }

    void paint(Graphics&) override;
    void resized() override;

private:
    static constexpr int rowHeight = 18, gap = 4, scrollBarWidth = 8;
    static constexpr int targetWidth = 136, amountWidth = 60, scaleWidth = 94;
    static constexpr int boxWidth = 88, buttonWidth = 56, captionHeight = 14;

    struct Row;
    struct Settings;

    /** A parameter the modifier can be sent to: of the instrument, a layer or another modifier. */
    struct Choice
    {
        ValueTree owner;
        const RouteTarget* target;
    };

    /** Makes the rows anew, for the routes there are and the parameters there are to choose from. */
    void rebuild();
    /** Gives a box the parameters, their places in choices_ + 1 as ids. */
    void fill(ComboBox&) const;

    void valueTreePropertyChanged(ValueTree&, const Identifier&) override;
    void valueTreeChildAdded(ValueTree&, ValueTree&) override { triggerAsyncUpdate(); }
    void valueTreeChildRemoved(ValueTree&, ValueTree&, int) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override { rebuild(); }

    UndoManager& undo_;
    ValueTree modifier_, instrument_;
    std::vector<Choice> choices_;

    BackgroundlessIconButton remove_{"Remove Modifier", Icons::bin()}, close_{"Close Modifier", Icons::close()};
    std::unique_ptr<Settings> settings_;
    Rectangle<int> title_, about_, captions_;
    Viewport viewport_;
    Component content_;  // the rows, and under them the box that adds one
    std::vector<std::unique_ptr<Row>> rows_;
    ComboBox addTarget_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModifierEditor)
};

}  // namespace MoTool::uZX
