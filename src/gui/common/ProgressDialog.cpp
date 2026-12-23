#include "ProgressDialog.h"
#include "LookAndFeel.h"

using namespace juce;
namespace te = tracktion;

namespace MoTool {

ProgressDialog::ProgressDialog(const String& title,
                               te::ThreadPoolJobWithProgress& j,
                               te::BackgroundJobManager& jm)
    : DialogWindow(title,
                   LookAndFeel::getDefaultLookAndFeel().findColour(ResizableWindow::backgroundColourId),
                   true)
    , job(j)
    , jobManager(jm) {
    content.cancelButton.setButtonText("Cancel");
    MoLookAndFeel::setLargeText(content.cancelButton);
    content.cancelButton.setEnabled(job.canCancel());
    content.cancelButton.onClick = [this] { cancel(); };

    content.addAndMakeVisible(content.progressBar);
    content.addAndMakeVisible(content.cancelButton);

    content.setSize(400, 2 * Space::dialog + Controls::height + Space::related + Controls::actionHeight);
    setUsingNativeTitleBar(true);  // as the other dialogs: the system's close button and corners
    setContentOwned(&content, true);
    centreAroundComponent(nullptr, getWidth(), getHeight());

    jobManager.addListener(this);

    startTimer(30);
}

ProgressDialog::~ProgressDialog() {
    jobManager.removeListener(this);
}

void ProgressDialog::cancel() {
    if (!job.canCancel())
        return;
    job.signalJobShouldExit();
    content.cancelButton.setEnabled(false);  // the dialog goes once the job has stopped
}

void ProgressDialog::closeButtonPressed() {
    cancel();
}

bool ProgressDialog::escapeKeyPressed() {
    cancel();
    return true;
}

void ProgressDialog::backgroundJobsChanged() {
    if (!jobManager.getPool().contains(&job)) {
        exitModalState(0);
        return;
    }
    content.progress = job.getCurrentTaskProgress();

    // The title is the job's first name; a job with stages renames itself for each, shown by the percentage
    const auto percent = String(roundToInt(content.progress * 100.0)) + "%";
    const auto stage = job.getJobName();
    content.progressBar.setTextToDisplay(stage == getName() ? percent : stage + "  " + percent);
}

void ProgressDialog::timerCallback() {
    backgroundJobsChanged();
}

void ProgressDialog::ContentComponent::resized() {
    auto bounds = getLocalBounds().reduced(Space::dialog);

    auto buttonArea = bounds.removeFromBottom(Controls::actionHeight);
    cancelButton.setBounds(buttonArea.removeFromRight(Controls::actionWidth));

    bounds.removeFromBottom(Space::related);
    progressBar.setBounds(bounds.removeFromBottom(Controls::height));
}

//==============================================================================
/** Keeps a launched job and its dialog until the job has left the pool, then deletes itself. */
class ProgressDialog::LaunchedJob : private Timer
{
public:
    LaunchedJob(std::shared_ptr<te::ThreadPoolJobWithProgress> j,
                te::BackgroundJobManager& m,
                std::function<void()> callback)
        : job(std::move(j)), manager(m), onFinished(std::move(callback)) {
        manager.addJob(job.get(), false);
        dialog = std::make_unique<ProgressDialog>(job->getJobName(), *job, manager);
        dialog->enterModalState(true);
        startTimer(30);
    }

private:
    void timerCallback() override {
        if (manager.getPool().contains(job.get())) {
            if (!dialog->isCurrentlyModal(false))  // ended from outside
                job->signalJobShouldExit();
            return;
        }

        stopTimer();
        job->prepareForJobDeletion();
        dialog.reset();
        const std::unique_ptr<LaunchedJob> deleter(this);
        onFinished();
    }

    std::shared_ptr<te::ThreadPoolJobWithProgress> job;
    te::BackgroundJobManager& manager;
    std::function<void()> onFinished;
    std::unique_ptr<ProgressDialog> dialog;  // after the job, which it reads

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LaunchedJob)
};

void ProgressDialog::launch(std::shared_ptr<te::ThreadPoolJobWithProgress> job,
                            te::BackgroundJobManager& manager,
                            std::function<void()> onFinished) {
    new LaunchedJob(std::move(job), manager, std::move(onFinished));  // deletes itself
}

} // namespace MoTool

