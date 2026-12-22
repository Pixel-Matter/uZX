#pragma once

#include <JuceHeader.h>

#include "MainController.h"
#include "PlayerController.h"
#include "ScenarioRecorder.h"
#include "../gui/common/LookAndFeel.h"

namespace MoTool {

class MoToolApp : public JUCEApplication {
public:

    enum Target {
        uZXStudio,
        uZXTuning,
        uZXPlayer,
        MoTool
    };

    MoToolApp();

    const String getApplicationName() override;
    const String getApplicationVersion() override;

    bool moreThanOneInstanceAllowed() override;

    void initialise(const String& commandLineParameters) override;

    void shutdown() override;

    void anotherInstanceStarted(const String& commandLine) override;

    void systemRequestedQuit() override;

    static MoToolApp& getApp();

    static AppController& getAppController();
    static ArrangerController& getArrangerController();
    static PlayerController& getPlayerController();
    /** The Player's controller in the Player, Studio's otherwise. */
    static BaseController& getActiveController();

    static ApplicationCommandManager& getCommandManager() {
        return getAppController().getCommandManager();
    }

    static te::SelectionManager& getSelectionManager() {
        return getAppController().getSelectionManager();
    }

    static Target getTarget();
    /** MIDI learn, CC mapping and MIDI channel choice; off in the Player, which only plays files. */
    static bool hasMidiControl();
    static const char* getTargetVersion();
    /** The target's version as its release tags have it, with the build's channel: "0.7.1-alpha". */
    static String getReleaseVersion();
    /** What the target's release tags put before the version: "player-v" for the Player, "v" for the rest. */
    static const char* getReleaseTagPrefix();

    const MoLookAndFeel& getLookAndFeel() const { return lookAndFeel_; }

private:
    static Target target_;          // defined in Main.cpp via MOTOOL_APP_TARGET
    static const char* targetVersion_;  // defined in Main.cpp via MOTOOL_TARGET_VERSION

    MoLookAndFeel lookAndFeel_;
    std::unique_ptr<AppController> appController_;
    std::unique_ptr<ArrangerController> arrangerController_;
    std::unique_ptr<PlayerController> playerController_;
    std::unique_ptr<ScenarioRecorder> scenarioRecorder_;  // UZX_RECORD_SCENARIO, in the Player
};

} // namespace MoTool
