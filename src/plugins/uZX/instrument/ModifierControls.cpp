#include "ModifierControls.h"

#include "../../../gui/common/BarSlider.h"
#include "../../../gui/common/LabeledSlider.h"
#include "../../../gui/common/LookAndFeel.h"
#include "../../../gui/common/ToggleButton.h"
#include "../../../models/Ids.h"
#include "InstrumentLayers.h"

namespace MoTool::uZX {

namespace {

/** How much a route moves its parameter. */
struct AmountSlider : BarSlider
{
    AmountSlider() {
        setTitle("Amount");
        setTooltip("How far the parameter is moved. Double-click for the amount it started with");
    }

    void setTarget(const RouteTarget& target) {
        setRange(target.min, target.max, target.interval);
        if (target.interval < 1.0f)
            setSkewFactor(0.4, true);  // the most of the drag is for the small amounts
        setDoubleClickReturnValue(true, target.first);
        unit = target.unit;
    }

    String getTextFromValue(double value) override {
        auto text = String(value, 2);
        text = text.trimCharactersAtEnd("0").trimCharactersAtEnd(".");
        return (text.isEmpty() || text == "-" ? "0" : text) + (unit.isEmpty() || unit == "%" ? unit : " " + unit);
    }

    String unit;
};

void prepare(ComboBox& box, const String& title, const String& tooltip) {
    box.setTitle(title);
    box.setTooltip(tooltip);
    box.setWantsKeyboardFocus(false);  // the keys stay with playback and the commands (docs/ux.md)
}

}  // namespace

//==============================================================================
// ModulatedControls
//==============================================================================
void ModulatedControls::add(WidgetParamEndpointBinding& control) {
    controls_.push_back(&control);
    control.onMenu = [this, &control](PopupMenu& menu) { addToMenu(menu, control.endpoint().getId()); };
}

void ModulatedControls::addToMenu(PopupMenu& menu, const String& parameter) const {
    const auto* target = InstrumentModifiers::findTarget(owner_, parameter);
    if (target == nullptr)
        return;
    const bool hasRoom = InstrumentModifiers::canAddRoute(instrument_);
    PopupMenu by;
    for (const auto& modifier : InstrumentModifiers::get(instrument_)) {
        if (modifier == owner_)
            continue;
        const int number = InstrumentModifiers::getNumber(modifier);
        bool isSent = false;
        for (const auto& route : InstrumentModifiers::getRoutes(instrument_, number))
            isSent = isSent || (route.getParent() == owner_ && InstrumentModifiers::getTarget(route) == target);
        by.addItem(InstrumentModifiers::getName(modifier), isSent || hasRoom, isSent,
                   [owner = owner_, target, number, isSent, &undo = undo_, show = show_] {
                       if (! isSent) {
                           undo.beginNewTransaction("Add Modifier Target");
                           InstrumentModifiers::addRoute(owner, *target, number, undo);
                       }
                       show(number);
                   });
    }
    by.addSeparator();
    for (const auto& kind : modifierKinds)
        if (InstrumentModifiers::canAdd(instrument_, kind))
            by.addItem(kind.is<PlayedValue>() ? String(kind.name) : "New " + String(kind.name), hasRoom, false,
                       [instrument = instrument_, owner = owner_, target, &kind, &undo = undo_, show = show_] {
                           const auto added = InstrumentModifiers::add(instrument, kind, undo);
                           if (! added.isValid())
                               return;
                           // One undo step for both
                           const int number = InstrumentModifiers::getNumber(added);
                           InstrumentModifiers::addRoute(owner, *target, number, undo);
                           show(number);
                       });
    menu.addSubMenu("Modulate by", by);
}

void ModulatedControls::update(const ValueTree& instrument, const ValueTree& owner) {
    instrument_ = instrument;
    owner_ = owner;
    for (auto* control : controls_)
        control->showDriver(InstrumentModifiers::getDriver(instrument, owner, control->endpoint().getId()));
}

//==============================================================================
// ModifierList
//==============================================================================
ModifierList::ModifierList(UndoManager& undo) : undo_(undo) {
    addAndMakeVisible(group_);
    add_.setTooltip("Add a modifier, to send to any parameter");
    add_.setWantsKeyboardFocus(false);
    add_.onClick = [this] { showMenu(makeMenu()); };
    addAndMakeVisible(add_);
}

void ModifierList::show(const ValueTree& instrument, int chosen) {
    instrument_ = instrument;
    if (auto modifiers = InstrumentModifiers::get(instrument); modifiers != modifiers_) {
        modifiers_ = std::move(modifiers);
        buttons_.clear();
        for (const auto& modifier : modifiers_) {
            const auto name = InstrumentModifiers::getName(modifier);
            auto& button = *buttons_.emplace_back(std::make_unique<TextButton>(name));
            button.setWantsKeyboardFocus(false);
            button.onClick = [this, number = InstrumentModifiers::getNumber(modifier)] { onChoose(number); };
            addAndMakeVisible(button);
        }
        resized();
    }
    for (size_t i = 0; i < buttons_.size(); ++i) {
        auto& button = *buttons_[i];
        button.setToggleState(InstrumentModifiers::getNumber(modifiers_[i]) == chosen, dontSendNotification);
        const bool isUsed = InstrumentModifiers::isUsed(modifiers_[i]);
        button.setTooltip(isUsed ? "Show " + button.getButtonText() + " and what it moves"
                                 : button.getButtonText() + " moves nothing yet. Click to send it to a parameter");
        button.setColour(TextButton::textColourOffId, isUsed ? Colors::Theme::textPrimary : Colors::Theme::textSecondary);
    }
}

PopupMenu ModifierList::makeMenu() {
    PopupMenu menu;
    for (const auto& kind : modifierKinds)
        menu.addItem(kind.name,
                     InstrumentModifiers::canAdd(instrument_, kind),
                     false,
                     [list = SafePointer<ModifierList>(this), &kind] {
                         if (list == nullptr)
                             return;
                         const auto added = InstrumentModifiers::add(list->instrument_, kind, list->undo_);
                         if (added.isValid())
                             list->onChoose(InstrumentModifiers::getNumber(added));
                     });
    return menu;
}

void ModifierList::resized() {
    group_.setBounds(getLocalBounds());
    // A place for each there can be; the button that adds one has the first that is free
    constexpr int columns = 4, rows = (int) ChipPatch::maxAddedModifiers / columns, gap = 4;
    const auto area = getLocalBounds().reduced(8).withTrimmedTop(8);
    const auto placeOf = [&](size_t index) {
        const int width = (area.getWidth() - gap * (columns - 1)) / columns;
        const int height = (area.getHeight() - gap * (rows - 1)) / rows;
        const int column = (int) index % columns, row = (int) index / columns;
        return Rectangle<int>(width, height) + area.getPosition()
               + Point<int>(column * (width + gap), row * (height + gap));
    };
    for (size_t i = 0; i < buttons_.size(); ++i)
        buttons_[i]->setBounds(placeOf(i));
    add_.setVisible(buttons_.size() < ChipPatch::maxAddedModifiers);
    add_.setBounds(placeOf(buttons_.size()));
}

//==============================================================================
// ModifierEditor
//==============================================================================
/** The controls of a modifier that has settings, in a row. */
struct ModifierEditor::Settings
{
    Settings(ValueTree modifier, UndoManager& undo, std::function<void(int)> show) : modulated(undo, std::move(show)) {
        const auto& kind = InstrumentModifiers::getKind(modifier);
        const auto addControls = [&](auto& values) {
            values.referTo(modifier, &undo);
            values.visit([this](auto& value) { add(value); });
        };
        if (kind.is<Adsr>())
            addControls(adsr);
        else if (kind.is<Lfo>())
            addControls(lfo);
    }

    void add(ParameterValue<float>& value) {
        auto knob = std::make_unique<LabeledSlider>(value);
        modulated.add(knob->getBinding());
        controls.push_back(std::move(knob));
    }
    void add(ParameterValue<bool>& value) { controls.push_back(std::make_unique<ToggleButton>(value)); }
    template <Util::EnumChoiceConcept Choice>
    void add(ParameterValue<Choice>& value) {
        struct Box : ComboBox
        {
            explicit Box(ParameterValue<Choice>& of) : binding(*this, makeResolveParamEndpoint(of)) {
                setWantsKeyboardFocus(false);
            }
            ComboBoxParamEndpointBinding binding;
        };
        controls.push_back(std::make_unique<Box>(value));
    }

    static constexpr int knobSize = 32, height = knobSize + LabeledSlider::labelHeight - LabeledSlider::labelOverlap;

    void place(Rectangle<int> row) {
        for (auto& control : controls) {
            const bool isKnob = dynamic_cast<LabeledSlider*>(control.get()) != nullptr;
            const int width = isKnob                                              ? knobSize
                              : dynamic_cast<ComboBox*>(control.get()) != nullptr ? boxWidth
                                                                                  : buttonWidth;
            const auto area = row.removeFromLeft(width);
            // What is no knob is as tall as a button, level with the knobs' middles
            control->setBounds(isKnob ? area : area.withHeight(knobSize).withSizeKeepingCentre(width, rowHeight));
            row.removeFromLeft(2 * gap);
        }
    }

    AdsrValues adsr;
    LfoValues lfo;
    std::vector<std::unique_ptr<Component>> controls;  // after the values they refer to
    ModulatedControls modulated;
};

/** A parameter the modifier is sent to. */
struct ModifierEditor::Row : Component
{
    Row(ModifierEditor& editor, const ValueTree& of) : route(of) {
        prepare(target, "Target", "The parameter that is moved");
        editor.fill(target);
        for (size_t i = 0; i < editor.choices_.size(); ++i)
            if (editor.choices_[i].owner == route.getParent()
                && editor.choices_[i].target == InstrumentModifiers::getTarget(route))
                target.setSelectedId((int) i + 1, dontSendNotification);
        target.onChange = [this, &editor] {
            const auto& chosen = editor.choices_[(size_t) target.getSelectedId() - 1];
            editor.undo_.beginNewTransaction("Change Modifier Target");
            InstrumentModifiers::moveRoute(route, chosen.owner, *chosen.target, editor.undo_);
        };

        if (const auto* parameter = InstrumentModifiers::getTarget(route))
            amount.setTarget(*parameter);
        amount.onDragStart = [&editor] { editor.undo_.beginNewTransaction("Change Modifier Amount"); };
        amount.onValueChange = [this, &editor] {
            route.setProperty(MoTool::IDs::amount, amount.getValue(), &editor.undo_);
        };

        prepare(scale,
                "Scaled by",
                "Another modifier that scales this amount, such as a mod wheel that brings a vibrato in");
        scale.addItem(String::fromUTF8("–"), 1);
        for (const auto& other : InstrumentModifiers::get(editor.instrument_))
            if (other != editor.modifier_)
                scale.addItem(InstrumentModifiers::getName(other), InstrumentModifiers::getNumber(other) + 1);
        scale.onChange = [this, &editor] {
            editor.undo_.beginNewTransaction("Scale Modifier");
            if (const int number = scale.getSelectedId() - 1; number > 0)
                route.setProperty(MoTool::IDs::scaledBy, number, &editor.undo_);
            else
                route.removeProperty(MoTool::IDs::scaledBy, &editor.undo_);
        };

        remove.setTooltip("Stop moving this parameter");
        remove.setWantsKeyboardFocus(false);
        remove.onClick = [this, &editor] {
            editor.undo_.beginNewTransaction("Remove Modifier Target");
            route.getParent().removeChild(route, &editor.undo_);
        };
        for (auto* child : std::initializer_list<Component*>{&target, &amount, &scale, &remove})
            addAndMakeVisible(child);
        refresh();
    }

    void refresh() {
        amount.setValue(route[MoTool::IDs::amount], dontSendNotification);
        scale.setSelectedId((int) route[MoTool::IDs::scaledBy] + 1, dontSendNotification);
    }

    void resized() override {
        auto area = getLocalBounds();
        for (auto& [child, width] : std::initializer_list<std::pair<Component*, int>>{
                 {&target, targetWidth}, {&amount, amountWidth}, {&scale, scaleWidth}, {&remove, rowHeight}}) {
            child->setBounds(area.removeFromLeft(width));
            area.removeFromLeft(gap);
        }
    }

    ValueTree route;
    ComboBox target;
    AmountSlider amount;
    ComboBox scale;
    TextButton remove{String::fromUTF8("×")};
};

ModifierEditor::ModifierEditor(const ValueTree& modifier, UndoManager& undo, std::function<void(int)> show)
    : undo_(undo), modifier_(modifier), instrument_(modifier.getParent()),
      settings_(std::make_unique<Settings>(modifier, undo, show)) {
    remove_.setTooltip("Remove this modifier. What it moves goes back to its knobs");
    remove_.onClick = [this] { InstrumentModifiers::remove(modifier_, undo_); };
    close_.setTooltip("Close");
    close_.onClick = [show] { show(0); };
    for (auto* button : {&remove_, &close_}) {
        button->setWantsKeyboardFocus(false);
        addAndMakeVisible(button);
    }
    for (auto& control : settings_->controls)
        addAndMakeVisible(*control);

    prepare(addTarget_, "Add Target", "Send the modifier to one more parameter");
    addTarget_.setTextWhenNothingSelected("Add Target");
    addTarget_.onChange = [this] {
        if (addTarget_.getSelectedId() == 0)
            return;
        const auto& chosen = choices_[(size_t) addTarget_.getSelectedId() - 1];
        undo_.beginNewTransaction("Add Modifier Target");
        InstrumentModifiers::addRoute(chosen.owner, *chosen.target, InstrumentModifiers::getNumber(modifier_), undo_);
    };
    content_.addAndMakeVisible(addTarget_);
    viewport_.setViewedComponent(&content_, false);
    viewport_.setScrollBarsShown(true, false);
    viewport_.setScrollBarThickness(scrollBarWidth);
    viewport_.setWantsKeyboardFocus(false);
    addAndMakeVisible(viewport_);
    instrument_.addListener(this);
    rebuild();
}

ModifierEditor::~ModifierEditor() {
    instrument_.removeListener(this);
}

void ModifierEditor::fill(ComboBox& box) const {
    // Those of all the layers at the top, the others each under what has them
    auto& menu = *box.getRootMenu();
    PopupMenu under;
    String of;
    const auto addUnder = [&] {
        if (under.getNumItems() > 0)
            menu.addSubMenu(of, std::exchange(under, {}));
    };
    const RouteTarget* last = nullptr;
    for (size_t i = 0; i < choices_.size(); ++i) {
        const auto& [owner, target] = choices_[i];
        const auto name = InstrumentModifiers::getTargetName(owner, *target);
        if (target->owner == RouteOwner::Instrument) {
            menu.addItem((int) i + 1, name);
            continue;
        }
        const auto named = name.upToFirstOccurrenceOf(":", false, false);
        const auto title = owner.hasType(MoTool::IDs::MODIFIER) ? named : "Layer " + named;
        if (title != of) {
            addUnder();
            of = title;
        } else if (last != nullptr && StringRef(last->group) != StringRef(target->group)) {
            under.addSeparator();
        }
        under.addItem((int) i + 1, name);
        last = target;
    }
    addUnder();
}

void ModifierEditor::rebuild() {
    rows_.clear();
    choices_.clear();
    if (modifier_.getParent() != instrument_)
        return;  // it is removed
    for (const auto& owner : InstrumentModifiers::getOwners(instrument_))
        for (const auto& target : routeTargets)
            if (owner != modifier_ && InstrumentModifiers::has(owner, target))
                choices_.push_back({owner, &target});

    for (const auto& route : InstrumentModifiers::getRoutes(instrument_, InstrumentModifiers::getNumber(modifier_)))
        content_.addAndMakeVisible(*rows_.emplace_back(std::make_unique<Row>(*this, route)));
    addTarget_.clear(dontSendNotification);
    fill(addTarget_);
    addTarget_.setEnabled(InstrumentModifiers::canAddRoute(instrument_));
    settings_->modulated.update(instrument_, modifier_);
    resized();
    repaint();
}

void ModifierEditor::valueTreePropertyChanged(ValueTree& tree, const Identifier&) {
    for (auto& row : rows_)
        if (row->route == tree)
            row->refresh();
    if (tree != modifier_ && InstrumentLayers::isPart(tree))
        settings_->modulated.update(instrument_, modifier_);  // by how much another modifier moves this one
}

static Font getTitleFont() {
    return Font(Fonts::ui(Fonts::body)).withStyle(Font::bold);
}

void ModifierEditor::paint(Graphics& g) {
    if (modifier_.getParent() != instrument_)
        return;
    g.setColour(Colors::Theme::textPrimary);
    g.setFont(getTitleFont());
    g.drawText(InstrumentModifiers::getName(modifier_), title_, Justification::centredLeft, false);
    g.setColour(Colors::Theme::textSecondary);
    g.setFont(Fonts::ui(Fonts::caption));
    if (settings_->controls.empty())
        g.drawText(
            String::fromUTF8(InstrumentModifiers::getKind(modifier_).about), about_, Justification::centredLeft, true);
    auto captions = captions_;
    for (const auto& [caption, width] : std::initializer_list<std::pair<const char*, int>>{
             {"Target", targetWidth}, {"Amount", amountWidth}, {"Scaled by", scaleWidth}}) {
        g.drawText(caption, captions.removeFromLeft(width), Justification::centredLeft, false);
        captions.removeFromLeft(gap);
    }
}

void ModifierEditor::resized() {
    auto area = getLocalBounds();
    auto header = area.removeFromTop(20);
    close_.setBounds(header.removeFromRight(20));
    title_ = header.removeFromLeft(GlyphArrangement::getStringWidthInt(getTitleFont(), InstrumentModifiers::getName(modifier_)) + gap);
    remove_.setBounds(header.removeFromLeft(20));
    area.removeFromTop(gap);
    if (settings_->controls.empty())
        about_ = area.removeFromTop(captionHeight);
    else
        settings_->place(area.removeFromTop(Settings::height));
    area.removeFromTop(gap);
    captions_ = area.removeFromTop(captionHeight);
    viewport_.setBounds(area);

    int y = 0;
    for (auto& row : rows_) {
        row->setBounds(0, y, getNeededWidth() - scrollBarWidth, rowHeight);
        y += rowHeight + gap;
    }
    addTarget_.setBounds(0, y, targetWidth, rowHeight);
    content_.setSize(getNeededWidth() - scrollBarWidth, y + rowHeight);
}

}  // namespace MoTool::uZX
