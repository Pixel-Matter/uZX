#include "PlayerController.h"
#include "App.h"
#include "EditState.h"

#include "../gui/main/PlayerDocument.h"
#include "../gui/common/Utilities.h"
#include "../models/PsgClip.h"
#include "../models/EditUtilities.h"
#include "../formats/psg/TurboSound.h"
#include "../plugins/uZX/aychip/AYPlugin.h"
#include "../util/FileOps.h"
#include "../util/Helpers.h"

using namespace MoTool::Helpers;

namespace MoTool {

static String makePlayerWindowTitle(const String& filename = {}) {
    auto appName = String::fromUTF8("μZX Player");
    if (filename.isEmpty())
        return appName;
    return filename + String::fromUTF8(" — ") + appName;
}

void PlayerController::initialize() {
    // The Player never records or routes hardware MIDI; skip the periodic device rescan.
    getEngine().getDeviceManager().setMidiDeviceScanIntervalSeconds(0);

    setMainWindowTitle(makePlayerWindowTitle());
    window_.setComponentID("player");

    #if !JUCE_MAC
    window_.setMenuBar(&MoToolApp::getAppController());
    #endif

    getAppSettings().addChangeListener(&appSettingsListener_);
    BaseController::initialize();
}

PlayerController::~PlayerController() {
    getAppSettings().removeChangeListener(&appSettingsListener_);
    #if !JUCE_MAC
    window_.setMenuBar(nullptr);
    #endif

    window_.clearContentComponent();
}

std::unique_ptr<te::Edit> PlayerController::createOrLoadStartupEdit() {
    return createOrLoadEdit(EditFileOps::getStartupEditFile(engine_.getPropertyStorage()));
}

void PlayerController::releaseEditDependents() {
    // The devices and scopes keep their widths in the next file
    keptVizScopesWidth_ = editViewState_ != nullptr ? editViewState_->vizScopesWidth.get() : 0;
    keptFootersWidth_ = editViewState_ != nullptr ? editViewState_->footersWidth.get() : 0;
    rememberedStereo_.reset();
}

void PlayerController::showEdit() {
    rememberedStereo_ = std::make_unique<RememberedStereo>(*edit_);
    editViewState_->showAsPlayer(vizMode_, VizOptions::load(getAppSettings()));
    if (keptVizScopesWidth_ > 0) {
        editViewState_->vizScopesWidth = keptVizScopesWidth_;
        editViewState_->footersWidth = keptFootersWidth_;
    }

    // The window keeps its size: fitted to the new document, made at 0 x 0, it would shrink and move
    window_.setContentOwned(new PlayerDocumentComponent(*edit_, *editViewState_), false);
    updateWindowTitle();
}

void PlayerController::setVizMode(bool on) {
    if (on == vizMode_ || edit_ == nullptr)
        return;

    vizMode_ = on;
    showView(VizOptions::load(getAppSettings()));
    window_.setFullScreen(on);
}

PropertiesFile& PlayerController::getAppSettings() {
    return getEngine().getPropertyStorage().getPropertiesFile();
}

void PlayerController::appSettingsChanged() {
    const auto options = VizOptions::load(getAppSettings());
    if (vizMode_ && editViewState_ != nullptr && options != editViewState_->vizOptions) {
        showView(options);
        MoToolApp::getCommandManager().commandStatusChanged();  // the menu ticks, and S only with scopes
    }
}

void PlayerController::showView(VizOptions options) {
    const auto& shown = *editViewState_;
    const bool newLayout = vizMode_
                           && (! shown.vizMode || options.layout != shown.vizOptions.layout
                               || options.scopes != shown.vizOptions.scopes);
    editViewState_->showAsPlayer(vizMode_, options);
    auto* document = new PlayerDocumentComponent(*edit_, *editViewState_);
    window_.setContentOwned(document, false);
    if (newLayout)
        document->showVizHint();
}

void PlayerController::updateWindowTitle() {
    setMainWindowTitle(makePlayerWindowTitle(edit_->editFileRetriever().getFileNameWithoutExtension()));
}

void PlayerController::handleSave() {
    if (edit_ == nullptr) return;

    if (EditFileOps::isWorkingEdit(*edit_))
        handleSaveAs();
    else
        EditFileOps::saveEdit(*edit_, true, true, false);
}

void PlayerController::handleSaveAs() {
    if (edit_ != nullptr && EditFileOps::saveEditAsWithDialog(*edit_))
        updateWindowTitle();
}

void PlayerController::handleOpen() {
    auto location = EditFileOps::getRecentEditsDirectory(engine_.getPropertyStorage());
    FileChooser fc("Open file", location, "*.uzx;" + Helpers::getTuneFileWildcard());
    if (fc.browseForMultipleFilesToOpen())
        handleOpenFiles(fc.getResults());
}

void PlayerController::handleOpenFiles(const Array<File>& files) {
    Array<File> psgs;
    for (const auto& f : files)
        if (Helpers::isTuneFile(f) && f.existsAsFile())
            psgs.add(f);

    if (! psgs.isEmpty()) {
        Helpers::withTurboSoundSet(psgs, [this](const Array<File>& set) { importPsgsToNewEdit(set); });
        return;
    }

    for (const auto& f : files) {
        if (f.hasFileExtension("uzx") && f.existsAsFile()) {
            EditFileOps::setRecentEditsDirectory(engine_.getPropertyStorage(), f);
            setEdit(createOrLoadEdit(f), true);
            return;
        }
    }
}

bool PlayerController::canOpen(const File& file) const {
    return Helpers::isTuneFile(file) || file.hasFileExtension("uzx");
}

void PlayerController::openFiles(const Array<File>& files) {
    handleOpenFiles(files);
}

void PlayerController::handleOpenRecent(int fileIndex) {
    auto recentFiles = EditFileOps::getRecentEdits(engine_.getPropertyStorage());
    if (fileIndex >= 0 && fileIndex < recentFiles.size()) {
        File selectedFile(recentFiles[fileIndex]);
        if (selectedFile.existsAsFile()) {
            auto newEdit = createOrLoadEdit(selectedFile);
            setEdit(std::move(newEdit), true);
        } else {
            AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,
                "File Not Found",
                "The file '" + selectedFile.getFileName() + "' could not be found.",
                "OK");
            MoToolApp::getCommandManager().commandStatusChanged();
        }
    }
}

void PlayerController::openDemo(const DemoTunes::Tune& tune) {
    const auto folder = DemoTunes::getFolder(engine_.getPropertyStorage());
    if (const auto file = DemoTunes::writeFile(tune, folder); file.existsAsFile())
        handleOpenFiles({file});
    else
        AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon, "Can't Open Demo",
            "'" + tune.fileName + "' could not be written to " + folder.getFullPathName() + ".", "OK");
}

void PlayerController::handleClearRecentFiles() {
    EditFileOps::clearRecentEdits(engine_.getPropertyStorage());
    MoToolApp::getCommandManager().commandStatusChanged();
}

std::unique_ptr<te::Edit> PlayerController::createTuneEdit(te::Engine& engine,
                                                          const Array<File>& files,
                                                          const File& editFile) {
    // A fresh edit has one empty track for the first file
    auto edit = te::createEmptyEdit(engine, editFile);
    const auto clips = Helpers::importPsgFiles(*edit, files, {}, te::getAudioTracks(*edit).getFirst());
    if (clips.isEmpty())
        return nullptr;

    for (auto* clip : clips) {
        auto& chip = Helpers::ensureAYPluginOnTrack(*clip->getAudioTrack());
        RememberedStereo::apply(chip);
        // A fitted tuning names the machine the tune was written for: the clock its file
        // states (a TAYM's), else a guess, as a PSG stores none. The opened tune plays at
        // that clock; a tracker table leaves the clock as it is: the module's own
        // (Vortex Tracker's) or the default.
        if (const auto& fit = clip->getTuning().fit)
            chip.staticParams.chipClock.setStoredValue(fit->chipClock / uZX::MHz);
    }

    EditFileOps::stampTuneFiles(*edit, files);
    return edit;
}

void PlayerController::importPsgsToNewEdit(const Array<File>& files) {
    const auto name = uZX::getSetName(files);
    const auto tuneEdit = EditFileOps::getTuneEditFile(engine_.getPropertyStorage(), files, name);

    // Opened before, and the tune files unchanged since: its copy keeps the stereo, mutes and clock
    if (EditFileOps::isTuneEditCurrent(tuneEdit, files)) {
        setEdit(createOrLoadEdit(tuneEdit), true);
        zoomToFitHorizontally(false);
        return;
    }

    // Not loaded from tuneEdit, which may hold an older import of the tune; saving replaces it.
    tuneEdit.getParentDirectory().createDirectory();
    auto newEdit = createTuneEdit(engine_, files, tuneEdit);
    if (newEdit == nullptr)
        return;

    edit_->getTransport().stop(false, false);

    setEdit(std::move(newEdit), true);
    zoomToFitHorizontally(false);
    EditFileOps::pruneTuneEdits(engine_.getPropertyStorage(), maxTuneEdits);
}

}  // namespace MoTool
