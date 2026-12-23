#include "ProgressDialog.h"

#include <JuceHeader.h>

#include <atomic>

namespace MoTool::Tests {

class ProgressDialogTest : public juce::UnitTest
{
public:
    ProgressDialogTest() : UnitTest("ProgressDialog", "MoTool") {}

    void runTest() override {
        beginTest("A launched job runs behind its dialog, then reports once");
        if (juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() == nullptr) {
            logMessage("no display: skipping");
            return;
        }

        auto& manager = tracktion::Engine::getEngines()[0]->getBackgroundJobs();
        auto& modals = *juce::ModalComponentManager::getInstance();
        {
            int reports = 0;
            auto job = std::make_shared<Job>(5);
            ProgressDialog::launch(job, manager, [&] { ++reports; });
            expectEquals(reports, 0, "returns before the job is done");
            expectEquals(modals.getNumModalComponents(), 1);
            expect(waitFor([&] { return reports > 0; }));
            expectEquals(reports, 1);
            expectEquals(job->steps.load(), 5);
            expectEquals(modals.getNumModalComponents(), 0);
        }

        beginTest("Launched from a file chooser's callback over a closing dialog, as Render Video is, and cancelled");
        {
            // On Windows JUCE calls the chooser back from its loop over the modal components. A modal loop in
            // there crashed once it ended, with that list empty
            juce::Component::SafePointer<juce::Component> options = new juce::Component();
            options->setVisible(true);
            options->enterModalState(false, nullptr, true);
            juce::Component chooser;
            chooser.setVisible(true);

            int reports = 0;
            bool returned = false;
            auto job = std::make_shared<Job>(1000000);
            chooser.enterModalState(false, juce::ModalCallbackFunction::create([&](int) {
                options->exitModalState(0);
                ProgressDialog::launch(job, manager, [&] { ++reports; });
                returned = true;
            }));
            chooser.exitModalState(1);

            expect(waitFor([&] { return job->steps > 2; }));
            expect(returned, "the callback doesn't wait for the job");
            expect(options == nullptr, "the dialog under it is gone while the job runs");
            expectEquals(modals.getNumModalComponents(), 1);

            auto* cancel = findButton(modals.getModalComponent(0), "Cancel");
            expect(cancel != nullptr && cancel->isEnabled());
            if (cancel != nullptr)
                cancel->triggerClick();
            expect(waitFor([&] { return reports > 0; }));
            expectEquals(reports, 1);
            expect(!manager.getPool().contains(job.get()));
            expectEquals(modals.getNumModalComponents(), 0);
        }

        beginTest("Closing every dialog, as quitting does, cancels the job and still waits for it to stop");
        {
            int reports = 0;
            auto job = std::make_shared<Job>(1000000);
            ProgressDialog::launch(job, manager, [&] {
                ++reports;
                expect(!manager.getPool().contains(job.get()));
            });
            expect(waitFor([&] { return job->steps > 2; }));
            modals.cancelAllModalComponents();
            expect(waitFor([&] { return reports > 0; }));
            expect(job->steps < job->total);
        }
    }

private:
    /** Needs the message thread for each step, as a video frame does. */
    struct Job : tracktion::ThreadPoolJobWithProgress
    {
        explicit Job(int numSteps) : ThreadPoolJobWithProgress("Test job"), total(numSteps) {}

        JobStatus runJob() override {
            if (!shouldExit())
                juce::MessageManager::callSync([this] { ++steps; });
            return shouldExit() || steps >= total ? jobHasFinished : jobNeedsRunningAgain;
        }
        float getCurrentTaskProgress() override { return (float) steps / (float) total; }
        bool canCancel() const override { return true; }

        const int total;
        std::atomic<int> steps{0};
    };

    template <typename Condition>
    static bool waitFor(Condition&& done) {
        for (int i = 0; i < 500 && !done(); ++i)
            juce::MessageManager::getInstance()->runDispatchLoopUntil(10);
        return done();
    }

    static juce::Button* findButton(juce::Component* parent, const juce::String& text) {
        if (auto* button = dynamic_cast<juce::Button*>(parent); button != nullptr && button->getButtonText() == text)
            return button;
        if (parent != nullptr)
            for (auto* child : parent->getChildren())
                if (auto* found = findButton(child, text))
                    return found;
        return nullptr;
    }
};

static ProgressDialogTest progressDialogTest;

}  // namespace MoTool::Tests
