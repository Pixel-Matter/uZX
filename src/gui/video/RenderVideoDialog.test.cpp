#include "RenderVideoDialog.h"

#include <JuceHeader.h>

namespace MoTool::Tests {

class RenderVideoDialogTest : public juce::UnitTest
{
public:
    RenderVideoDialogTest() : UnitTest("RenderVideoDialog", "MoTool") {}

    void runTest() override {
        beginTest("Enter, which renders, works no other control, and Esc closes the dialog");
        if (juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() == nullptr) {
            logMessage("no display: skipping");
            return;
        }

        auto edit = tracktion::Edit::createSingleTrackEdit(*tracktion::Engine::getEngines()[0]);
        auto& modals = *juce::ModalComponentManager::getInstance();
        showRenderVideoDialog(*edit);

        juce::Component::SafePointer<juce::DialogWindow> dialog =
            dynamic_cast<juce::DialogWindow*>(modals.getModalComponent(0));
        expect(dialog != nullptr && dialog->getPeer() != nullptr);
        if (dialog == nullptr || dialog->getPeer() == nullptr)
            return;
        auto& peer = *dialog->getPeer();

        int controls = 0, clicks = 0;
        for (auto* child : dialog->getContentComponent()->getChildren()) {
            auto* button = dynamic_cast<juce::Button*>(child);
            auto* box = dynamic_cast<juce::ComboBox*>(child);
            if (button == nullptr && box == nullptr)
                continue;
            ++controls;
            const auto name = button != nullptr ? button->getButtonText() : box->getText();
            expect(!child->getWantsKeyboardFocus(), name + " takes the keyboard focus");

            // As after a click on it. Without the focus of the system, as on a CI machine, only the check above counts
            if (button != nullptr)
                button->onClick = [&clicks] { ++clicks; };
            child->grabKeyboardFocus();
            if (!peer.isFocused())
                logMessage(name + ": the window has no focus, Enter not tried");
            peer.handleKeyPress(juce::KeyPress(juce::KeyPress::returnKey));
            juce::MessageManager::getInstance()->runDispatchLoopUntil(20);
            expectEquals(clicks, 0, "Enter clicked " + name);
            clicks = 0;
            if (box != nullptr) {
                expect(!box->isPopupActive(), "Enter opened " + name);
                box->hidePopup();
            }
        }
        expectEquals(controls, 16);

        peer.handleKeyPress(juce::KeyPress(juce::KeyPress::escapeKey));
        for (int i = 0; i < 100 && dialog != nullptr; ++i)
            juce::MessageManager::getInstance()->runDispatchLoopUntil(10);
        expect(dialog == nullptr, "Esc closes the dialog");
        expectEquals(modals.getNumModalComponents(), 0);
    }
};

static RenderVideoDialogTest renderVideoDialogTest;

}  // namespace MoTool::Tests
