#include "ProjectInfoDialog.h"

#include "../../models/ProjectMetadata.h"
#include "../common/LookAndFeel.h"
#include "../common/Utilities.h"

namespace MoTool {

namespace {

namespace PM = ProjectMetadata;

class ProjectInfoComponent : public juce::Component
{
public:
    explicit ProjectInfoComponent(tracktion::Edit& e) : edit(e) {
        const auto stored = PM::get(e);
        juce::StringPairArray others = stored;
        for (const auto& field : PM::fields) {
            auto* label = labels.add(new juce::Label({}, field.label));
            auto* editor = editors.add(new juce::TextEditor(field.key));
            setUp(*editor, isMultiLine(field));
            editor->setText(stored[field.key], false);
            others.remove(field.key);
            addAndMakeVisible(label);
            addAndMakeVisible(editor);
        }
        setUp(otherEditor, true);
        otherEditor.setText(PM::toLines(others), false);
        otherEditor.setTextToShowWhenEmpty("key=value, one per line", Colors::Theme::textSecondary);
        addAndMakeVisible(otherLabel);
        addAndMakeVisible(otherEditor);

        cancelButton.onClick = [this] { close(); };
        okButton.onClick = [this] { save(); };
        addAndMakeVisible(cancelButton);
        addAndMakeVisible(okButton);

        const int rows = (int) std::size(PM::fields) - 1;
        setSize(440,
                2 * Space::dialog + rows * (Controls::height + Space::related) + 2 * (textHeight + Space::related)
                    + Space::apart + Controls::actionHeight);
    }

    void resized() override {
        constexpr int labelWidth = 80;
        auto area = getLocalBounds().reduced(Space::dialog);
        auto place = [&](juce::Label& label, juce::Component& editor, int height) {
            auto r = area.removeFromTop(height);
            area.removeFromTop(Space::related);
            label.setBounds(r.removeFromLeft(labelWidth).withHeight(Controls::height));
            editor.setBounds(r);
        };
        for (int i = 0; i < editors.size(); ++i)
            place(*labels[i], *editors[i], isMultiLine(PM::fields[i]) ? textHeight : Controls::height);
        place(otherLabel, otherEditor, textHeight);

        auto buttons = area.removeFromBottom(Controls::actionHeight);
        okButton.setBounds(buttons.removeFromRight(Controls::actionWidth));
        buttons.removeFromRight(Space::related);
        cancelButton.setBounds(buttons.removeFromRight(Controls::actionWidth));
    }

private:
    static constexpr int textHeight = 3 * Controls::height;  // a box of a few lines

    static bool isMultiLine(const PM::Field& field) { return juce::String(field.key) == "comment"; }

    void setUp(juce::TextEditor& editor, bool multiLine) {
        editor.setFont(Fonts::ui(Fonts::body));
        editor.setMultiLine(multiLine);
        editor.setReturnKeyStartsNewLine(multiLine);
        editor.setScrollbarsShown(multiLine);
        if (!multiLine)
            editor.onReturnKey = [this] { save(); };
    }

    void save() {
        juce::StringPairArray pairs;
        for (int i = 0; i < editors.size(); ++i)
            pairs.set(PM::fields[i].key, editors[i]->getText().trim());
        if (const auto result = PM::parseLines(otherEditor.getText(), pairs); result.failed()) {
            auto options = juce::MessageBoxOptions()
                               .withIconType(juce::MessageBoxIconType::WarningIcon)
                               .withTitle("Project Info")
                               .withMessage(result.getErrorMessage())
                               .withButton("OK");
            juce::NativeMessageBox::showAsync(options, nullptr);
            return;
        }
        if (auto* e = edit.get())
            PM::set(*e, pairs);
        close();
    }

    void close() {
        if (auto* window = findParentComponentOfClass<juce::DialogWindow>())
            window->exitModalState(0);  // launchAsync windows delete themselves on exit
    }

    tracktion::SafeSelectable<tracktion::Edit> edit;
    juce::OwnedArray<juce::Label> labels;
    juce::OwnedArray<juce::TextEditor> editors;  // one per PM::fields, in its order
    juce::Label otherLabel{{}, "Other"};
    juce::TextEditor otherEditor;
    juce::TextButton cancelButton{"Cancel"}, okButton{"OK"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ProjectInfoComponent)
};

}  // namespace

void showProjectInfoDialog(tracktion::Edit& edit) {
    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = "Project Info";
    o.dialogBackgroundColour =
        juce::LookAndFeel::getDefaultLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId);
    o.content.setOwned(new ProjectInfoComponent(edit));
    o.useNativeTitleBar = true;
    o.escapeKeyTriggersCloseButton = true;
    o.resizable = false;
    Helpers::launchDialogAsync(o);
}

}  // namespace MoTool
