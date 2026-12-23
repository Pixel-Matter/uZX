#pragma once

#include <JuceHeader.h>

#include <functional>
#include <memory>


namespace te = tracktion;

namespace MoTool {

/**
    A job's progress, with a Cancel button. Stays until the job has left the manager's pool, finished or
    cancelled, then ends its modal state.
*/
class ProgressDialog : public DialogWindow,
                       private te::BackgroundJobManager::Listener,
                       private Timer
{
public:
    ProgressDialog(const String& title,
                   te::ThreadPoolJobWithProgress& j,
                   te::BackgroundJobManager& jm);

    ~ProgressDialog() override;

    /** Runs the job on the manager's pool behind a dialog of its own, and returns at once. Then onFinished is
        called on the message thread, the job done or cancelled and the dialog gone; the job is released after
        it. Ending the dialog's modal state from outside, as quitting does, cancels the job.

        Not a modal loop: started from a dialog's or a menu's callback, that loop would hold back the messages
        queued behind the callback, on Windows those that repaint the windows, and return into JUCE's list of
        modal components with that list changed. */
    static void launch(std::shared_ptr<te::ThreadPoolJobWithProgress> job,
                       te::BackgroundJobManager& manager,
                       std::function<void()> onFinished);

    void closeButtonPressed() override;
    bool escapeKeyPressed() override;
    void backgroundJobsChanged() override;

private:
    class LaunchedJob;

    void timerCallback() override;
    void cancel();

    class ContentComponent : public Component {
    public:
        void resized() override;

        ProgressBar progressBar { progress };
        TextButton cancelButton;
        double progress = 0.0;
    };

    ContentComponent content;
    te::ThreadPoolJobWithProgress& job;
    te::BackgroundJobManager& jobManager;
};

} // namespace MoTool
