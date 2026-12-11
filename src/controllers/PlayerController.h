#pragma once

#include <JuceHeader.h>

#include "MainController.h"
#include "RememberedStereo.h"
#include "../util/DemoTunes.h"

namespace MoTool {

class PlayerController : public BaseController {
public:
    using BaseController::BaseController;

    ~PlayerController() override;

    void initialize() override;

    void handleOpen();
    /** Opens the PSG files together in a new edit (offering a single PSG's Turbo Sound set),
        or else the first .uzx project. */
    void handleOpenFiles(const Array<File>& files);
    void handleOpenRecent(int fileIndex);
    /** Opens a tune the Player comes with as any tune file is, from its file in the demos folder: opened
        again, it brings back the changes made to it. */
    void openDemo(const DemoTunes::Tune& tune);
    void handleClearRecentFiles();
    /** Saves in place; a working copy of a tune goes through Save As. */
    void handleSave();
    void handleSaveAs();

    /** Viz mode: full screen with the notes and each chip's scopes, as the VizOptions in the app
        settings choose. An app state, not saved: it stays on for the next file opened. */
    void setVizMode(bool on);
    bool isVizMode() const noexcept { return vizMode_; }

    /** A new edit of the tune files, each on a track with its chip, at the remembered stereo and the clock
        its tuning fits; saved as editFile, once saved. Nullptr if none of them imports. */
    static std::unique_ptr<te::Edit> createTuneEdit(te::Engine&, const Array<File>& files, const File& editFile);

private:
    PropertiesFile& getAppSettings();
    std::unique_ptr<te::Edit> createOrLoadStartupEdit() override;
    void releaseEditDependents() override;
    void showEdit() override;
    bool canOpen(const File& file) const override;
    void openFiles(const Array<File>& files) override;
    void updateWindowTitle();
    /** Rebuilds the view for Viz mode or out of it, telling what Viz mode shows when its layout or
        scopes change. */
    void showView(VizOptions options);
    /** The app settings changed: maybe the Viz options, from the View menu, the V key or Render Video. */
    void appSettingsChanged();

    /** Opens the tune's working copy, or imports the tune into a new one when it has none or the
        tune files changed since. */
    void importPsgsToNewEdit(const Array<File>& files);
    /** Working copies of tunes kept; older ones are deleted, which forgets their stereo and mutes. */
    static constexpr int maxTuneEdits = 100;

    std::unique_ptr<RememberedStereo> rememberedStereo_;
    bool vizMode_ = false;
    int keptVizScopesWidth_ = 0, keptFootersWidth_ = 0;  // from the edit being replaced

    struct AppSettingsListener : juce::ChangeListener
    {
        explicit AppSettingsListener(PlayerController& p) : player(p) {}
        void changeListenerCallback(juce::ChangeBroadcaster*) override { player.appSettingsChanged(); }
        PlayerController& player;
    } appSettingsListener_ {*this};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PlayerController)
};

}  // namespace MoTool
