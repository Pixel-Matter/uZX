#pragma once

#include <JuceHeader.h>

#include "MainController.h"
#include "../viewmodels/tuning/TuningViewModel.h"
#include "../viewmodels/tuning/TuningPlayer.h"

namespace MoTool {


class TuningController : public BaseController {
public:
    using BaseController::BaseController;

    ~TuningController() override;

    void initialize() override;

    /** What the window opens on. Set before initialize(). */
    ProjectTuning openingTuning;
    /** Takes the window's tuning to the project. Set before initialize(); without it the window offers no sending. */
    std::function<void(const ProjectTuning&)> sendToProject;

private:
    std::unique_ptr<te::Edit> createOrLoadStartupEdit() override;
    /** Tuning edits are scratch: not saved, no shared selection or view state. */
    void setEdit(std::unique_ptr<te::Edit> edit, bool savePrev = false) override;
    void showEdit() override;
    void devicesChanged() override;

    std::unique_ptr<TuningViewModel> viewModel_;
    std::unique_ptr<TuningPlayer> tuningPlayer_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TuningController)
};

}  // namespace MoTool