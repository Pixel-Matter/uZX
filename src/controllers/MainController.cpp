#include <JuceHeader.h>
#include <map>
#include <memory>

#include "MainController.h"
#include "EditState.h"
#include "MainCommands.h"
#include "UIBehavior.h"

#include "../gui/main/MainWindow.h"
#include "../gui/main/MainDocument.h"
#include "../gui/common/Utilities.h"
#include "../gui/main/AboutDialog.h"
#include "../gui/main/UpdateDialog.h"
#include "../gui/timeline/ClipEditorContent.h"
#include "../gui/timeline/NoteEditorComponent.h"
#include "../gui/timeline/NoteLanes.h"
#include "../gui/timeline/PsgClipComponent.h"
#include "../gui/timeline/TimelineGrid.h"
#include "../gui/main/ProjectInfoDialog.h"
#include "../gui/video/RenderVideoDialog.h"

#include "../models/Behavior.h"
#include "../models/EditUtilities.h"
#include "../models/Ids.h"
#include "../plugins/uZX/aychip/AYPlugin.h"
#include "../plugins/uZX/instrument/ChipInstrumentPlugin.h"
#include "../plugins/uZX/notes_to_psg/NotesToPsgPlugin.h"
#include "../plugins/uZX/midi_logger/MidiLoggerPlugin.h"
#include "../plugins/uZX/scope/ScopePlugin.h"

#include "../util/CommandLine.h"
#include "../util/DemoTunes.h"
#include "../util/FileOps.h"
#include "../util/Helpers.h"
#include "../util/UserGuide.h"
#include "controllers/App.h"
#include "controllers/TuningController.h"

#include <common/Utilities.h>  // from Tracktion

using namespace MoTool::Commands;
using namespace MoTool::Helpers;

namespace MoTool {

namespace {
/** View > Viz Options: what Viz mode, and a rendered video, show and in which colours. The Player
    shows a change as it is saved. */
PopupMenu buildVizOptionsMenu(ApplicationCommandManager& commands, PropertiesFile& settings) {
    const auto current = VizOptions::load(settings);
    auto choose = [&settings](std::function<void(VizOptions&)> change) {
        return [&settings, change] {
            auto options = VizOptions::load(settings);
            change(options);
            options.save(settings);
        };
    };

    PopupMenu menu;
    for (int i = 0; i < VizOptions::layoutNames.size(); ++i) {
        const auto layout = (VizOptions::Layout) i;
        menu.addItem(VizOptions::layoutNames[i], true, current.layout == layout,
                     choose([layout](VizOptions& o) { o.layout = layout; }));
    }
    menu.addCommandItem(&commands, MainAppCommands::viewNextVizLayout);
    menu.addSeparator();
    for (int i = 0; i < VizOptions::scopesNames.size(); ++i) {
        const auto scopes = (VizOptions::Scopes) i;
        menu.addItem(VizOptions::scopesNames[i], true, current.scopes == scopes,
                     choose([scopes](VizOptions& o) { o.scopes = scopes; }));
    }
    menu.addCommandItem(&commands, MainAppCommands::viewSwitchVizScopes);
    menu.addSeparator();
    for (int i = 0; i < VizOptions::colourNames.size(); ++i) {
        const auto colours = (VizOptions::Colours) i;
        menu.addItem(VizOptions::colourNames[i], true, current.colours == colours,
                     choose([colours](VizOptions& o) { o.colours = colours; }));
    }
    menu.addSeparator();
    PopupMenu decorations;
    for (int i = 0; i < VizOptions::decorationsNames.size(); ++i) {
        const auto choice = (VizOptions::Decorations) i;
        decorations.addItem(VizOptions::decorationsNames[i], true, current.decorations == choice,
                            choose([choice](VizOptions& o) { o.decorations = choice; }));
    }
    menu.addSubMenu("Note Decorations", decorations);
    return menu;
}
}  // namespace

void prepareOpenedEdit(te::Edit& edit) {
    migrateTimecodeDisplaySettings(edit);  // a new edit shows bars | beats | frames
    EditFileOps::convertOlderEditFormat(edit);
    EditFileOps::stampEditFormatVersion(edit);
    EditViewState::forgetMissingOpenClip(edit);
}

void registerPlugins(te::Engine& engine) {
    engine.getPluginManager().createBuiltInType<uZX::AYChipPlugin>();
    engine.getPluginManager().createBuiltInType<uZX::ChipInstrumentPlugin>();
    engine.getPluginManager().createBuiltInType<uZX::NotesToPsgPlugin>();
    engine.getPluginManager().createBuiltInType<uZX::MidiLoggerPlugin>();
    engine.getPluginManager().createBuiltInType<uZX::ScopePlugin>();
    uZX::playMidiEffectsInWholeBlocks(engine);
}

AppController::AppController()
    : engine_ {
        std::make_unique<PropertyStorage>(MoToolApp::getApp().getApplicationName()),
        std::make_unique<ExtUIBehaviour>(),
        std::make_unique<ExtEngineBehaviour>()
    }
{
    // engine_.getDeviceManager().initialise(engine_.getEngineBehaviour().shouldOpenAudioInputByDefault()
    //     ? te::DeviceManager::defaultNumChannelsToOpen : 0, te::DeviceManager::defaultNumChannelsToOpen);

    // Workaround for JUCE CoreAudio buffer overflow bug at low sample rates
    ensureMinimumSampleRate();

    // A previously-saved setup may pair a separate input device with the output device, which
    // freezes playback on macOS. Drop the mismatched input before the user hits an unplayable state.
    sanitizeAudioInputDevice();
}

void AppController::sanitizeAudioInputDevice() {
    auto& deviceManager = engine_.getDeviceManager().deviceManager;

    juce::AudioDeviceManager::AudioDeviceSetup setup;
    deviceManager.getAudioDeviceSetup(setup);

    if (setup.inputDeviceName.isNotEmpty() && setup.inputDeviceName != setup.outputDeviceName) {
        setup.inputDeviceName = {};
        setup.inputChannels.clear();
        setup.useDefaultInputChannels = true;
        deviceManager.setAudioDeviceSetup(setup, true);
    }
}

void AppController::initialize() {
    registerPlugins(engine_);

    engine_.getDeviceManager().addChangeListener(this);

    selectionManager_.addChangeListener(this);

    commandManager_.registerAllCommandsForTarget(this);
    commandManager_.setFirstCommandTarget(this);
    // Install key mappings
    commandManager_.getKeyMappings()->resetToDefaultMappings();

    // menuBarModel::
    setApplicationCommandManagerToWatch(&commandManager_);

    #if JUCE_MAC
    // macOS puts About and Settings in the app menu, next to the Quit item it adds itself
    PopupMenu appMenu;
    appMenu.addCommandItem(&commandManager_, MainAppCommands::helpAbout,
                           "About " + JUCEApplication::getInstance()->getApplicationName());
    appMenu.addCommandItem(&commandManager_, MainAppCommands::helpCheckForUpdates);
    appMenu.addSeparator();
    appMenu.addCommandItem(&commandManager_, MainAppCommands::settingsAudioMidi, "Settings...");
    setMacMainMenu(this, &appMenu);
    #else
    // Menu bar is set on the window in ArrangerController::initialize()
    #endif
}

AppController::~AppController() {
    engine_.getDeviceManager().removeChangeListener(this);
    engine_.getTemporaryFileManager().getTempDirectory().deleteRecursively();

    // commandManager_.setFirstCommandTarget(nullptr);
    selectionManager_.deselectAll();
    selectionManager_.removeChangeListener(this);

    commandManager_.setFirstCommandTarget(nullptr);
    setApplicationCommandManagerToWatch(nullptr);

    #if JUCE_MAC
        setMacMainMenu(nullptr);
    #else
    // Menu bar is cleared on the window in ArrangerController destructor
    #endif
}

te::SelectionManager& AppController::getSelectionManager() {
    return selectionManager_;
}

ApplicationCommandManager& AppController::getCommandManager() {
    return commandManager_;
}

void AppController::ensureMinimumSampleRate() {
    constexpr double MIN_SAMPLE_RATE = 44100.0;
    constexpr int MAX_BLOCK_SIZE = 256;

    auto& deviceManager = engine_.getDeviceManager().deviceManager;
    auto* currentDevice = deviceManager.getCurrentAudioDevice();

    String problem = "No audio output device is selected.";

    if (currentDevice != nullptr) {
        auto currentSampleRate = currentDevice->getCurrentSampleRate();
        problem = "The audio device \"" + currentDevice->getName() + "\" runs at "
                  + String(roundToInt(currentSampleRate)) + " Hz. Choose a sample rate of "
                  + String(roundToInt(MIN_SAMPLE_RATE)) + " Hz or more.";
        if (currentSampleRate < MIN_SAMPLE_RATE) {
            const auto currentBufferSize = currentDevice->getCurrentBufferSizeSamples();
            DBG("WARNING: Sample rate " << currentSampleRate << " Hz is below minimum " << MIN_SAMPLE_RATE << " Hz"
                << ", buffer size: " << currentBufferSize);
            auto desiredBlockSize = juce::jmin(currentBufferSize, MAX_BLOCK_SIZE);

            auto availableSizes = currentDevice->getAvailableBufferSizes();
            if (!availableSizes.isEmpty()) {
                int candidateSize = availableSizes.getLast();
                for (auto size : availableSizes) {
                    if (size >= MAX_BLOCK_SIZE) {
                        candidateSize = size;
                        break;
                    }
                }
                desiredBlockSize = juce::jmin(currentBufferSize, candidateSize);
            }

            if (currentBufferSize > desiredBlockSize) {
                juce::AudioDeviceManager::AudioDeviceSetup setup;
                deviceManager.getAudioDeviceSetup(setup);
                setup.bufferSize = desiredBlockSize;
                DBG("  Current buffer size: " << currentBufferSize << ", setting to " << desiredBlockSize);
                if (auto error = deviceManager.setAudioDeviceSetup(setup, false); error.isNotEmpty())
                    DBG("Failed to set audio block size: " << error);
            }

            deviceManager.restartLastAudioDevice();
            const auto newBufferSize = currentDevice->getCurrentBufferSizeSamples();
            DBG("  New buffer size: " << newBufferSize);
        } else {
            problem = {};
        }
    }
    if (problem.isNotEmpty())  // said, so the settings that open on their own don't puzzle
        MessageManager::callAsync([this, problem] { reportAudioDeviceProblem(problem); });
}

String AppController::getAudioDeviceError(bool requireRunning) const {
    auto& deviceManager = engine_.getDeviceManager().deviceManager;
    auto* device = deviceManager.getCurrentAudioDevice();

    if (device == nullptr)
        return "No audio output device is selected.";

    if (!device->isOpen())
        return "The audio device \"" + device->getName() + "\" could not be opened.";

    if (auto lastError = device->getLastError(); lastError.isNotEmpty())
        return "Audio device \"" + device->getName() + "\" error: " + lastError;

    if (device->getActiveOutputChannels().isZero())
        return "The audio device \"" + device->getName() + "\" has no active output channels.";

    // The device callback not running is the symptom behind the frozen playhead (e.g. a failed
    // input device). Only treat it as fatal when we're about to start playback, since at startup
    // the device may not have spun up yet.
    if (requireRunning && !device->isPlaying())
        return "The audio device \"" + device->getName() + "\" is not running.";

    return {};
}

void AppController::reportAudioDeviceProblem(const String& error) {
    AlertWindow::showMessageBoxAsync(
        AlertWindow::WarningIcon,
        "Audio Problem",
        error + "\n\nNothing plays until an audio device works.",
        "Open Audio Settings",
        nullptr,
        ModalCallbackFunction::create([](int) {
            te::AppFunctions::showSettingsScreen();
        }));
}

bool AppController::ensureAudioReadyForPlayback() {
    auto error = getAudioDeviceError(/* requireRunning */ true);
    if (error.isEmpty())
        return true;

    reportAudioDeviceProblem(error);
    return false;
}

void AppController::changeListenerCallback(ChangeBroadcaster* source) {
    if (source == &selectionManager_) {
        // Selection changed, update command status
        commandManager_.commandStatusChanged();
    }
    // Note: an invalid audio configuration is prevented at the source by AudioSettingsComponent,
    // and a leftover bad setup is caught by the play guard (ensureAudioReadyForPlayback).
}

void AppController::handlePluginManager() {
    DialogWindow::LaunchOptions o;
    o.dialogTitle                   = TRANS("Plugins");
    o.dialogBackgroundColour        = Colors::Theme::background;
    o.escapeKeyTriggersCloseButton  = true;
    o.useNativeTitleBar             = true;
    o.resizable                     = true;
    o.useBottomRightCornerResizer   = true;

    auto v = new PluginListComponent (engine_.getPluginManager().pluginFormatManager,
                                      engine_.getPluginManager().knownPluginList,
                                      engine_.getTemporaryFileManager().getTempFile("PluginScanDeadMansPedal"),
                                      std::addressof(engine_.getPropertyStorage().getPropertiesFile()));
    v->setSize(800, 600);
    o.content.setOwned(v);
    Helpers::launchDialogAsync(o);
}

/** Shows `content` in a dialog of its size, and returns when it is closed. */
static void runInfoDialog(const String& title, Component* content) {
    DialogWindow::LaunchOptions options;
    options.dialogTitle                  = title;
    options.dialogBackgroundColour       = Colors::Theme::backgroundAlt;
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar            = true;
    options.resizable                    = false;
    options.useBottomRightCornerResizer  = false;
    // TODO getCurrentFocusedDesktopWindow
    // options.componentToCentreAround      = &mainWindow_;
    options.content.setOwned(content);
    Helpers::launchDialogAsync(options)->runModalLoop();
}

void AppController::showAboutDialog() {
    runInfoDialog("About " + JUCEApplication::getInstance()->getApplicationName(), new AboutDialogComponent());
}

void AppController::showUpdateDialog() {
    runInfoDialog("Check for Updates",
                  new UpdateDialogComponent(JUCEApplication::getInstance()->getApplicationName(),
                                            MoToolApp::getReleaseTagPrefix(), MoToolApp::getReleaseVersion()));
}


// ==============================================================================
// MenuBarModel
//==============================================================================
StringArray AppController::getMenuBarNames() {
    const bool isPlayer = MoToolApp::getTarget() == MoToolApp::Target::uZXPlayer;
    auto names = isPlayer ? StringArray { "File", "Edit", "Transport", "View", "Settings", "Help" }
                          : MainAppCommands::getMenuBarNames();
   #if JUCE_MAC
    // About, Check for Updates and Audio Settings are in the app menu, see initialize(), so Studio's Help has nothing
    if (! isPlayer)
        names.removeString("Help");
   #endif
    return names;
}

/** The Player's demo tunes under a header for each format, as its file extension names it: PSG, PT3, TAYM, …,
    in alphabetical order. */
static PopupMenu buildDemoMenu() {
    std::map<String, std::vector<DemoTunes::Tune>> byFormat;
    for (const auto& tune : DemoTunes::getAll())
        byFormat[tune.fileName.fromLastOccurrenceOf(".", false, false).toUpperCase()].push_back(tune);

    PopupMenu menu;
    int id = 0;
    for (const auto& [format, tunes] : byFormat) {
        if (menu.getNumItems() > 0)
            menu.addSeparator();
        menu.addSectionHeader(format);
        for (const auto& tune : tunes) {
            PopupMenu::Item item(tune.fileName.upToLastOccurrenceOf(".", false, false));
            item.itemID = ++id;
            item.action = [tune] { MoToolApp::getPlayerController().openDemo(tune); };
            menu.addItem(std::move(item));
        }
    }
    return menu;
}

PopupMenu AppController::getMenuForIndex(int /* menuIndex */, const String& menuName) {
    bool isPlayer = MoToolApp::getTarget() == MoToolApp::Target::uZXPlayer;

    if (menuName == "File") {
        PopupMenu menu;

        menu.addCommandItem(&commandManager_, MainAppCommands::fileNew);
        menu.addCommandItem(&commandManager_, MainAppCommands::fileOpen);

        // Recent files submenu - populate dynamically
        auto recentFiles = EditFileOps::getRecentEdits(engine_.getPropertyStorage());
        if (recentFiles.size() > 0) {
            PopupMenu recentMenu;

            for (int i = 0; i < recentFiles.size() && i < 8; ++i) {
                File recentFile(recentFiles[i]);
                recentMenu.addCommandItem(&commandManager_, MainAppCommands::fileOpenRecent1 + i);
            }

            recentMenu.addSeparator();
            recentMenu.addCommandItem(&commandManager_, MainAppCommands::fileClearRecentFiles);
            menu.addSubMenu("Open Recent", recentMenu);
        }

        if (const auto demoMenu = buildDemoMenu(); demoMenu.getNumItems() > 0)
            menu.addSubMenu("Open Demo", demoMenu);

        menu.addSeparator();

        menu.addCommandItem(&commandManager_, MainAppCommands::fileSave);
        menu.addCommandItem(&commandManager_, MainAppCommands::fileSaveAs);
        menu.addCommandItem(&commandManager_, MainAppCommands::fileReveal);
        menu.addCommandItem(&commandManager_, MainAppCommands::fileProjectInfo);
        menu.addSeparator();

        menu.addCommandItem(&commandManager_, MainAppCommands::fileImportPsg);
        menu.addCommandItem(&commandManager_, MainAppCommands::fileImportAudio);
        menu.addSeparator();
        menu.addCommandItem(&commandManager_, MainAppCommands::fileRenderVideo);
       #if ! JUCE_MAC  // macOS has Quit in the app menu
        menu.addSeparator();
        menu.addCommandItem(&commandManager_, MainAppCommands::fileQuit);
       #endif

        return menu;
    }

    if (isPlayer) {
        // Reduced menu set for player
        PopupMenu menu;
        if (menuName == "Edit") {
            menu.addCommandItem(&commandManager_, MainAppCommands::editUndo);
            menu.addCommandItem(&commandManager_, MainAppCommands::editRedo);
        } else if (menuName == "Transport") {
            menu.addCommandItem(&commandManager_, MainAppCommands::transportPlay);
            menu.addCommandItem(&commandManager_, MainAppCommands::transportToStart);
            menu.addCommandItem(&commandManager_, MainAppCommands::transportToEnd);
            menu.addSeparator();
            // in a menu, the keys that do these show next to them
            menu.addCommandItem(&commandManager_, MainAppCommands::transportStepBack);
            menu.addCommandItem(&commandManager_, MainAppCommands::transportStepForward);
            menu.addCommandItem(&commandManager_, MainAppCommands::transportFrameBack);
            menu.addCommandItem(&commandManager_, MainAppCommands::transportFrameForward);
            menu.addSeparator();
            menu.addCommandItem(&commandManager_, MainAppCommands::transportLoop);
            menu.addCommandItem(&commandManager_, MainAppCommands::transportFollow);
            menu.addCommandItem(&commandManager_, MainAppCommands::transportFollowByPage);
            menu.addCommandItem(&commandManager_, MainAppCommands::transportFollowByScroll);
        } else if (menuName == "View") {
            menu.addSubMenu("Zoom", MainAppCommands::createZoomMenu(&commandManager_, false));
            menu.addSeparator();
            menu.addCommandItem(&commandManager_, MainAppCommands::viewSnapPlayheadToGrid);
            menu.addSubMenu("Note Lanes", buildNoteLanesMenu(engine_));
            menu.addSubMenu("Keys", buildNoteKeysMenu(engine_));
            menu.addSeparator();
            menu.addCommandItem(&commandManager_, MainAppCommands::viewVizMode);
            menu.addSubMenu("Viz Options",
                            buildVizOptionsMenu(commandManager_, engine_.getPropertyStorage().getPropertiesFile()));
            if (auto* edit = MoToolApp::getPlayerController().getEdit()) {
                menu.addSeparator();
                menu.addSubMenu("Timecode Format", Helpers::buildTimecodeFormatMenu(*edit));
            }
        } else if (menuName == "Settings") {
            return MainAppCommands::createMenu(&commandManager_, menuName);  // as Studio's, less what isn't registered
        } else if (menuName == "Help") {
            menu.addCommandItem(&commandManager_, MainAppCommands::helpUserGuide);
           #if ! JUCE_MAC  // in the app menu on macOS
            menu.addSeparator();
            menu.addCommandItem(&commandManager_, MainAppCommands::helpAbout);
            menu.addCommandItem(&commandManager_, MainAppCommands::helpCheckForUpdates);
           #endif
        }
        return menu;
    }

    auto menu = MainAppCommands::createMenu(&commandManager_, menuName);

    if (menuName == "View") {
        menu.addSubMenu("Note Lanes", buildNoteLanesMenu(engine_));  // after Snap Playhead to Grid, the last there
        menu.addSubMenu("Keys", buildNoteKeysMenu(engine_));
        if (auto* edit = MoToolApp::getArrangerController().getEdit()) {
            menu.addSeparator();
            menu.addSubMenu("Timecode Format", Helpers::buildTimecodeFormatMenu(*edit));
        }
    }

    return menu;
}

void AppController::menuItemSelected(int /* menuItemID */, int /* topLevelMenuIndex*/ ) {
    // handled by CommandManager
}

ApplicationCommandTarget* AppController::getNextCommandTarget() {
    return nullptr;
}

void AppController::getAllCommands(Array<CommandID>& commands) {
    commands.addArray(MainAppCommands::getCommandIDs(MoToolApp::getTarget() == MoToolApp::Target::uZXPlayer));
}

void AppController::getCommandInfo(CommandID commandID, ApplicationCommandInfo& result) {
    // DBG("MainWindow::getCommandInfo: " << commandID);
    // Get main command info, name, desc, keypresses
    MainAppCommands::getCommandInfo(commandID, result);

    bool isPlayer = MoToolApp::getTarget() == MoToolApp::Target::uZXPlayer;
    auto& controller = MoToolApp::getActiveController();
    auto* edit = controller.getEdit();

    // Update command status based on current state
    switch (commandID) {
        case MainAppCommands::fileSave:
            result.setActive(edit != nullptr);
            break;

        case MainAppCommands::fileSaveAs:
            result.setActive(edit != nullptr);
            break;

        case MainAppCommands::fileReveal:
            // the Player's opened tunes have only a working copy until saved
            result.setActive(edit != nullptr && (!isPlayer || !EditFileOps::isWorkingEdit(*edit)));
            break;

        case MainAppCommands::fileRenderVideo:
        case MainAppCommands::fileProjectInfo:
            result.setActive(edit != nullptr);
            break;

        case MainAppCommands::trackRenderToPsg:
            result.setActive(edit != nullptr && Helpers::canRenderSelectedTrackToPsg(selectionManager_));
            break;

        case MainAppCommands::addMidiClip:
            result.setActive(edit != nullptr && Helpers::canAddMidiClip(*edit, selectionManager_));
            break;

        case MainAppCommands::fileOpenRecent1:
        case MainAppCommands::fileOpenRecent2:
        case MainAppCommands::fileOpenRecent3:
        case MainAppCommands::fileOpenRecent4:
        case MainAppCommands::fileOpenRecent5:
        case MainAppCommands::fileOpenRecent6:
        case MainAppCommands::fileOpenRecent7:
        case MainAppCommands::fileOpenRecent8: {
            auto recentFiles = EditFileOps::getRecentEdits(engine_.getPropertyStorage());
            int fileIndex = commandID - MainAppCommands::fileOpenRecent1;
            if (fileIndex < recentFiles.size()) {
                File recentFile(recentFiles[fileIndex]);
                result.setInfo(recentFile.getFileNameWithoutExtension(),
                             "Open " + recentFile.getFullPathName(), "File", 0);
                result.setActive(true);
            } else {
                result.setActive(false);
            }
            break;
        }

        case MainAppCommands::fileClearRecentFiles: {
            auto recentFiles = EditFileOps::getRecentEdits(engine_.getPropertyStorage());
            result.setActive(recentFiles.size() > 0);
            break;
        }

        case MainAppCommands::editUndo:
            result.setActive(edit != nullptr && edit->getUndoManager().canUndo());
            break;

        case MainAppCommands::editRedo:
            result.setActive(edit != nullptr && edit->getUndoManager().canRedo());
            break;

        case MainAppCommands::editCut:
        case MainAppCommands::editCopy:
        case MainAppCommands::editDuplicate: {
            const auto* noteEditor = MoToolApp::getArrangerController().getNoteEditor();
            result.setActive(noteEditor != nullptr && noteEditor->hasSelectedNotes());
            break;
        }

        case MainAppCommands::editPaste: {
            const auto* noteEditor = MoToolApp::getArrangerController().getNoteEditor();
            result.setActive(noteEditor != nullptr && noteEditor->canPasteNotes());
            break;
        }

        // TODO  Theese commands are not being updated on selection change, only transportPlay and transportRecordStop are updated
        // case AppCommands::editDelete:
        //     if (edit_ != nullptr) {
        //         if (auto sm = edit_->engine.getUIBehaviour().getCurrentlyFocusedSelectionManager()) {
        //             DBG("Selected objects: " << sm->getSelectedObjects().size());
        //             result.setActive(!sm->getSelectedObjects().isEmpty());
        //             break;
        //         }
        //     }
        //     result.setActive(false);
        //     break;

        case MainAppCommands::transportPlay:
            result.setActive(edit != nullptr);
            break;

        case MainAppCommands::transportRecord:
            result.setActive(edit != nullptr && !edit->getTransport().isRecording());
            break;

        case MainAppCommands::transportRecordStop:
            result.setActive(edit != nullptr && edit->getTransport().isRecording());
            break;

        case MainAppCommands::transportToStart:
        case MainAppCommands::transportStepBack:
        case MainAppCommands::transportStepForward:
        case MainAppCommands::transportFrameBack:
        case MainAppCommands::transportFrameForward:
            result.setActive(edit != nullptr);
            break;

        case MainAppCommands::transportLoop:
            result.setTicked(edit != nullptr && edit->getTransport().looping);
            break;

        case MainAppCommands::transportFollow: {
            auto* view = controller.getEditViewState();
            result.setActive(view != nullptr);
            result.setTicked(view != nullptr && view->zoom.followsPlayback());
            break;
        }

        case MainAppCommands::transportFollowByPage:
        case MainAppCommands::transportFollowByScroll: {
            auto* view = controller.getEditViewState();
            result.setActive(view != nullptr);
            result.setTicked(view != nullptr
                             && view->zoom.followsByPage() == (commandID == MainAppCommands::transportFollowByPage));
            break;
        }

        case MainAppCommands::transportPreservePsgTiming:
            if (auto* editViewState = MoToolApp::getArrangerController().getEditViewState()) {
                result.setActive(true);
                result.setTicked(editViewState->shouldPreservePsgTimingOnTempoChange());
                break;
            }

            result.setActive(false);
            break;

        case MainAppCommands::viewZoomToSelection:
            result.setActive(edit != nullptr && selectionManager_.getSelectedObjects().size() > 0);
            break;

        case MainAppCommands::viewZoomFrames:
        case MainAppCommands::viewZoomRows:
        case MainAppCommands::viewZoomBeats:
        case MainAppCommands::viewZoomBars:
            result.setActive(controller.getEditViewState() != nullptr);
            break;

        case MainAppCommands::viewZoomBack: {
            auto* view = controller.getEditViewState();
            result.setActive(view != nullptr && view->zoom.canZoomBack());
            break;
        }

        case MainAppCommands::viewVizMode:
            // with no tune, Viz mode hides the empty tracks and shows only black; once on, it can be left
            result.setActive(edit != nullptr
                             && (Helpers::hasClips(*edit) || MoToolApp::getPlayerController().isVizMode()));
            result.setTicked(MoToolApp::getPlayerController().isVizMode());
            break;

        case MainAppCommands::viewExitVizMode:
        case MainAppCommands::viewNextVizLayout:
            result.setActive(MoToolApp::getPlayerController().isVizMode());
            break;

        case MainAppCommands::viewSwitchVizScopes:
            result.setActive(MoToolApp::getPlayerController().isVizMode()
                             && VizOptions::load(engine_.getPropertyStorage().getPropertiesFile()).showsScopes());
            break;

        case MainAppCommands::viewSnapPlayheadToGrid:
            if (auto* editViewState = controller.getEditViewState()) {
                result.setActive(true);
                result.setTicked(editViewState->shouldSnapPlayheadToGrid());
                break;
            }

            result.setActive(false);
            break;

        // Add more dynamic command states...
    }
}

void AppController::stepPlayhead(CommandID commandID) {
    auto* view = MoToolApp::getActiveController().getEditViewState();
    if (view == nullptr)
        return;
    const bool forward =
        commandID == MainAppCommands::transportStepForward || commandID == MainAppCommands::transportFrameForward;
    const bool byFrame =
        commandID == MainAppCommands::transportFrameBack || commandID == MainAppCommands::transportFrameForward;
    const TimelineGrid grid(*view);
    const auto from = view->zoom.getPlayheadPosition();  // where it is seen, also while playing
    const auto to = jmin(byFrame ? grid.stepByFrame(from, forward) : grid.stepOnVisibleGrid(from, forward),
                         PlayWholeEdit::getEnd(view->edit));

    auto& transport = view->edit.getTransport();
    if (transport.isPlaying()) {
        transport.setPosition(to);
        return;
    }
    // Dragged and stopped, the engine plays the block up to the cursor at each move (the uZX Tracktion fork)
    transport.setUserDragging(true);
    transport.setPosition(to);
    view->zoom.pageToPosition(to);  // the view doesn't follow a dragged playhead by itself
    arrowScrubRelease_.startTimer(150);  // after each step, so a tap sounds this long at least
}

void AppController::ArrowScrubRelease::timerCallback() {
    if (KeyPress::isKeyCurrentlyDown(KeyPress::leftKey) || KeyPress::isKeyCurrentlyDown(KeyPress::rightKey))
        return;
    stopTimer();
    if (auto* edit = MoToolApp::getActiveController().getEdit())  // looked up again: the edit may have changed
        edit->getTransport().setUserDragging(false);
}

bool AppController::perform(const InvocationInfo& info) {
    // DBG("MainWindow::perform: " << info.commandID);
    bool isPlayer = MoToolApp::getTarget() == MoToolApp::Target::uZXPlayer;

    switch (info.commandID) {
        case MainAppCommands::fileNew:
            MoToolApp::getArrangerController().handleNew();
            break;

        case MainAppCommands::fileOpen:
            if (isPlayer)
                MoToolApp::getPlayerController().handleOpen();
            else
                MoToolApp::getArrangerController().handleOpen();
            break;

        case MainAppCommands::fileOpenRecent1:
        case MainAppCommands::fileOpenRecent2:
        case MainAppCommands::fileOpenRecent3:
        case MainAppCommands::fileOpenRecent4:
        case MainAppCommands::fileOpenRecent5:
        case MainAppCommands::fileOpenRecent6:
        case MainAppCommands::fileOpenRecent7:
        case MainAppCommands::fileOpenRecent8:
            if (isPlayer)
                MoToolApp::getPlayerController().handleOpenRecent(info.commandID - MainAppCommands::fileOpenRecent1);
            else
                MoToolApp::getArrangerController().handleOpenRecent(info.commandID - MainAppCommands::fileOpenRecent1);
            break;

        case MainAppCommands::fileClearRecentFiles:
            if (isPlayer)
                MoToolApp::getPlayerController().handleClearRecentFiles();
            else
                MoToolApp::getArrangerController().handleClearRecentFiles();
            break;

        case MainAppCommands::fileSave:
            if (isPlayer)
                MoToolApp::getPlayerController().handleSave();
            else
                te::AppFunctions::saveEdit();
            break;

        case MainAppCommands::fileSaveAs:
            if (isPlayer)
                MoToolApp::getPlayerController().handleSaveAs();
            else
                MoToolApp::getArrangerController().handleSaveAs();
            break;

        case MainAppCommands::fileReveal:
            if (auto* edit = MoToolApp::getActiveController().getEdit()) {
                EditFileOps::autoSaveEdit(*edit);
                edit->editFileRetriever().revealToUser();
            }
            break;

        case MainAppCommands::fileImportPsg:
            if (auto* edit = MoToolApp::getArrangerController().getEdit())
                importPsgAsClip(*edit, selectionManager_);
            break;

        case MainAppCommands::fileImportAudio:
            if (auto* edit = MoToolApp::getArrangerController().getEdit())
                importAudioAsClip(*edit, selectionManager_);
            break;

        case MainAppCommands::fileRenderVideo:
            if (auto* edit = MoToolApp::getActiveController().getEdit())
                showRenderVideoDialog(*edit);
            break;

        case MainAppCommands::fileProjectInfo:
            if (auto* edit = MoToolApp::getActiveController().getEdit())
                showProjectInfoDialog(*edit);
            break;

        case MainAppCommands::fileQuit:
            JUCEApplication::getInstance()->systemRequestedQuit();
            break;

        case MainAppCommands::editUndo:
            te::AppFunctions::undo();
            break;

        case MainAppCommands::editRedo:
            te::AppFunctions::redo();
            break;

        case MainAppCommands::editCut:
            if (auto* noteEditor = MoToolApp::getArrangerController().getNoteEditor())
                noteEditor->cutSelectedNotes();
            break;

        case MainAppCommands::editCopy:
            if (auto* noteEditor = MoToolApp::getArrangerController().getNoteEditor())
                noteEditor->copySelectedNotes();
            break;

        case MainAppCommands::editPaste:
            if (auto* noteEditor = MoToolApp::getArrangerController().getNoteEditor())
                noteEditor->pasteNotes();
            break;

        case MainAppCommands::editDuplicate:
            if (auto* noteEditor = MoToolApp::getArrangerController().getNoteEditor())
                noteEditor->duplicateSelectedNotes();
            break;

        case MainAppCommands::editDelete:
            te::AppFunctions::deleteSelected();
            break;
        // Transport commands
        case MainAppCommands::transportPlay: {
            // Guard against a misconfigured audio device: starting playback with a broken
            // device leaves the audible time frozen and the playhead stuck (see getAudioDeviceError).
            auto* activeEdit = isPlayer ? MoToolApp::getPlayerController().getEdit()
                                        : MoToolApp::getArrangerController().getEdit();
            const bool isPlaying = activeEdit != nullptr && activeEdit->getTransport().isPlaying();
            if (!isPlaying && !ensureAudioReadyForPlayback())
                break;
            if (!isPlaying && activeEdit != nullptr)
                PlayWholeEdit::rewindIfAtEnd(*activeEdit);
            te::AppFunctions::startStopPlay();
            break;
        }

        case MainAppCommands::transportRecord:
        case MainAppCommands::transportRecordStop:
            MoToolApp::getArrangerController().handleRecord();
            break;

        case MainAppCommands::transportToStart:
            te::AppFunctions::goToStart();
            break;

        case MainAppCommands::transportToEnd:
            te::AppFunctions::goToEnd();
            break;

        case MainAppCommands::transportStepBack:
        case MainAppCommands::transportStepForward:
        case MainAppCommands::transportFrameBack:
        case MainAppCommands::transportFrameForward:
            stepPlayhead(info.commandID);
            break;

        case MainAppCommands::transportLoop:
            te::AppFunctions::toggleLoop();
            break;

        case MainAppCommands::transportFollow:
            if (auto* view = MoToolApp::getActiveController().getEditViewState()) {
                auto& zoom = view->zoom;
                if (zoom.isFollowSuspended())  // resumes rather than turning Follow off
                    zoom.resumeFollow();
                else
                    zoom.setFollowsPlayback(! zoom.followsPlayback());
                commandManager_.commandStatusChanged();
            }
            break;

        case MainAppCommands::transportFollowByPage:
        case MainAppCommands::transportFollowByScroll:
            if (auto* view = MoToolApp::getActiveController().getEditViewState()) {
                view->zoom.setFollowsByPage(info.commandID == MainAppCommands::transportFollowByPage);
                commandManager_.commandStatusChanged();
            }
            break;

        case MainAppCommands::transportPreservePsgTiming:
            if (auto* editViewState = MoToolApp::getArrangerController().getEditViewState()) {
                editViewState->setPreservePsgTimingOnTempoChange(
                    ! editViewState->shouldPreservePsgTimingOnTempoChange());
                commandManager_.commandStatusChanged();
            }
            break;

        // Add commands
        case MainAppCommands::addAudioTrack:
            if (auto* edit = MoToolApp::getArrangerController().getEdit())
                Helpers::addAndSelectAudioTrack(*edit, selectionManager_);
            break;

        case MainAppCommands::addMidiClip:
            // The new clip is there to get notes: it opens in the clip editor
            if (auto* view = MoToolApp::getArrangerController().getEditViewState())
                ClipEditor::addMidiClip(*view);
            break;

        // Track commands
        case MainAppCommands::trackRenderToAudio:
            if (auto* edit = MoToolApp::getArrangerController().getEdit())
                Helpers::renderSelectedTracksToAudioTrack(*edit, selectionManager_);
            break;

        case MainAppCommands::trackRenderToPsg:
            if (auto* edit = MoToolApp::getArrangerController().getEdit())
                Helpers::renderSelectedTrackToPsgTrack(*edit, selectionManager_);
            break;

        // View commands
        case MainAppCommands::viewZoomFrames:
        case MainAppCommands::viewZoomRows:
        case MainAppCommands::viewZoomBeats:
        case MainAppCommands::viewZoomBars:
            if (auto* view = MoToolApp::getActiveController().getEditViewState()) {
                static_assert(MainAppCommands::viewZoomBars - MainAppCommands::viewZoomFrames
                              == (int) ZoomViewState::ZoomLevel::bars, "zoom commands follow ZoomLevel order");
                const auto level =
                    static_cast<ZoomViewState::ZoomLevel>(info.commandID - MainAppCommands::viewZoomFrames);
                view->zoom.zoomToLevel(level);
                commandManager_.commandStatusChanged();
            }
            break;

        case MainAppCommands::viewZoomBack:
            if (auto* view = MoToolApp::getActiveController().getEditViewState()) {
                view->zoom.zoomBack();
                commandManager_.commandStatusChanged();
            }
            break;

        case MainAppCommands::viewZoomToProject:
            // TODO maybe invert this, put implementation here
            // and te::AppFunctions::zoomToFitHorizontally() invokes this command
            // rationale: what is zoom and how to zoom must be defined by the current controller
            te::AppFunctions::zoomToFitHorizontally();
            break;

        case MainAppCommands::viewZoomToSelection:
            te::AppFunctions::zoomToSelection();
            break;

        case MainAppCommands::viewZoomIn:
            te::AppFunctions::zoomIn();
            break;

        case MainAppCommands::viewZoomOut:
            te::AppFunctions::zoomOut();
            break;

        case MainAppCommands::viewSnapPlayheadToGrid:
            if (auto* editViewState = MoToolApp::getActiveController().getEditViewState()) {
                editViewState->setSnapPlayheadToGrid(! editViewState->shouldSnapPlayheadToGrid());
                commandManager_.commandStatusChanged();
            }
            break;

        case MainAppCommands::viewVizMode:
        case MainAppCommands::viewExitVizMode: {
            auto& player = MoToolApp::getPlayerController();
            player.setVizMode(info.commandID == MainAppCommands::viewVizMode && ! player.isVizMode());
            commandManager_.commandStatusChanged();
            break;
        }

        case MainAppCommands::viewNextVizLayout: {
            auto& settings = engine_.getPropertyStorage().getPropertiesFile();
            auto options = VizOptions::load(settings);
            options.layout = options.nextLayout();
            options.save(settings);  // the Player shows it
            break;
        }

        case MainAppCommands::viewSwitchVizScopes: {
            auto& settings = engine_.getPropertyStorage().getPropertiesFile();
            auto options = VizOptions::load(settings);
            options.scopes = options.otherScopes();
            options.save(settings);  // the Player shows it
            break;
        }

        // Settings commands
        case MainAppCommands::settingsAudioMidi:
            te::AppFunctions::showSettingsScreen();
            break;

        case MainAppCommands::settingsPlugins:
            handlePluginManager();
            break;

        case MainAppCommands::settingsTuningTables: {
            // Open the Tuning Tool in a new window
            openTuningWindow();
            break;
        }

        case MainAppCommands::helpUserGuide:
            UserGuide::open(engine_.getPropertyStorage());
            break;

        case MainAppCommands::helpAbout:
            showAboutDialog();
            break;

        case MainAppCommands::helpCheckForUpdates:
            showUpdateDialog();
            break;

        default:
            return false;
    }

    return true;
}

void AppController::openTuningWindow() {
    if (tuningController_ != nullptr) {
        tuningController_->bringWindowToFront();
    } else {
        tuningController_ = std::make_unique<TuningController>(getEngine());
        if (MoToolApp::getTarget() != MoToolApp::Target::uZXPlayer) {  // its tunes have tunings of their own
            if (auto* edit = MoToolApp::getArrangerController().getEdit())
                tuningController_->openingTuning = Helpers::getProjectTuning(*edit);
            tuningController_->sendToProject = [](const ProjectTuning& tuning) {
                if (auto* edit = MoToolApp::getArrangerController().getEdit()) {
                    edit->getUndoManager().beginNewTransaction();
                    Helpers::setProjectTuning(*edit, tuning);
                }
            };
        }
        tuningController_->initialize();
    }
}

void AppController::closeTuningWindow() {
    tuningController_.reset();
}

te::Engine& AppController::getEngine() {
    return engine_;
}

//============================================================================
BaseController::BaseController(te::Engine& e)
    : engine_ {e}
{}

BaseController::~BaseController() {
    engine_.getDeviceManager().removeChangeListener(this);

    window_.clearContentComponent();

    if (edit_ != nullptr) {
        autoSaveOnLeaving();
        edit_->getTempDirectory(false).deleteRecursively();
    }
}

void BaseController::autoSaveOnLeaving() {
    if (openedView_ != nullptr)
        openedView_->autoSave();
    else
        EditFileOps::autoSaveEdit(*edit_);
}

void BaseController::initialize() {
    engine_.getDeviceManager().addChangeListener(this);
    masterVolume_.addListener(this);

    auto edit = createOrLoadStartupEdit();
    if (edit == nullptr)  // the last project is unreadable: start with an empty one
        edit = createOrLoadEdit(EditFileOps::getUnnamedEditFile(engine_.getPropertyStorage()));
    setEdit(std::move(edit));

    window_.restoreWindowBounds();
    window_.addKeyListener(MoToolApp::getCommandManager().getKeyMappings());
}

static const char* const masterVolumeDbKey = "masterVolumeDb";

void BaseController::useGlobalMasterVolume() {
    auto& storage = dynamic_cast<PropertyStorage&>(engine_.getPropertyStorage());
    auto masterVolume = edit_->getMasterVolumePlugin();
    masterVolume->setVolumeDb(static_cast<float>(storage.getCustomProperty(masterVolumeDbKey, 0.0)));
    masterVolume_.referTo(masterVolume->state.getPropertyAsValue(te::IDs::volume, nullptr));
}

void BaseController::valueChanged(Value&) {
    auto& storage = dynamic_cast<PropertyStorage&>(engine_.getPropertyStorage());
    storage.setCustomProperty(masterVolumeDbKey, edit_->getMasterVolumePlugin()->getVolumeDb());
}

void BaseController::bringWindowToFront() {
    window_.toFront(true);
    window_.setVisible(true);
}

void BaseController::handleOpenCommandLine(const String& commandLine) {
    if (isRendering()) {
        Timer::callAfterDelay(200, [weakThis = WeakReference<BaseController>(this), commandLine] {
            if (weakThis != nullptr)
                weakThis->handleOpenCommandLine(commandLine);
        });
        return;
    }

    Array<File> openable;
    StringArray missing, unsupported;
    for (const auto& f : CommandLine::getFiles(commandLine)) {
        if (f.existsAsFile() && canOpen(f))
            openable.add(f);
        else if (f.existsAsFile())
            unsupported.add(f.getFileName());
        else if (canOpen(f))  // what the app doesn't open may be an option's value
            missing.add(f.getFullPathName());
    }

    if (! missing.isEmpty() || ! unsupported.isEmpty()) {
        StringArray lines;
        if (! missing.isEmpty())
            lines.add("Not found:\n" + missing.joinIntoString("\n"));
        if (! unsupported.isEmpty())
            lines.add(JUCEApplication::getInstance()->getApplicationName() + " doesn't open these files:\n"
                      + unsupported.joinIntoString("\n"));
        AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon, "Can't Open File", lines.joinIntoString("\n\n"),
                                         "OK");
    }
    if (! openable.isEmpty())
        openFiles(openable);
}

void BaseController::changeListenerCallback(ChangeBroadcaster* source) {
    if (source == &engine_.getDeviceManager()) {
        devicesChanged();
    }
}

void BaseController::setMainWindowTitle(const String& title) {
    window_.setTitle(title);
    window_.setName(title);
}

te::Edit* BaseController::getEdit() {
    return edit_.get();
}

void BaseController::zoomHorizontal(float increment) {
    if (editViewState_ != nullptr)
        editViewState_->zoom.zoomHorizontally(increment);
}

void BaseController::zoomToFitHorizontally(bool rememberZoom) {
    if (editViewState_ == nullptr)
        return;
    if (auto range = Helpers::getEffectiveClipsTimeRange(*edit_); !range.isEmpty()) {
        if (rememberZoom)
            editViewState_->zoom.zoomToRange(range);
        else
            editViewState_->zoom.setRange(range);
    }
}

te::Engine& BaseController::getEngine() {
    return engine_;
}

std::unique_ptr<te::Edit> BaseController::createOrLoadEdit(File editFile) {
    // Already open: a second copy would be saved over the first and lose its unsaved changes
    if (edit_ != nullptr && editFile == edit_->editFileRetriever())
        return nullptr;
    if (!editFile.existsAsFile())
        return te::createEmptyEdit(engine_, editFile);

    // Not even loaded: its next save would drop what this build doesn't know
    if (EditFileOps::readEditFormatVersion(editFile) > EditFileOps::editFormatVersion) {
        AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,
            "Can't Open Project",
            "'" + editFile.getFileName() + "' was saved by a newer " + String::fromUTF8("μZX")
                + ". Update this app to open it.",
            "OK");
        return nullptr;
    }

    auto edit = te::loadEditFromFile(engine_, editFile);
    if (edit == nullptr)
        AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,
            "Can't Open Project",
            "'" + editFile.getFileName() + "' is not a " + String::fromUTF8("μZX") + " project or is damaged.",
            "OK");
    return edit;
}

void BaseController::setEdit(std::unique_ptr<te::Edit> edit, bool savePrev) {
    if (edit == nullptr)  // unreadable file, already reported: keep the current edit
        return;

    if (savePrev && edit_ != nullptr)
        autoSaveOnLeaving();
    openedView_.reset();

    const auto w = window_.getWidth(), h = window_.getHeight();

    // Release everything referring to the old edit before destroying it
    window_.clearContentComponent();
    MoToolApp::getSelectionManager().deselectAll();
    releaseEditDependents();
    editViewState_.reset();
    playWholeEdit_.reset();
    endEditedNotes_.reset();

    if (edit_ != nullptr)
        edit_->getTempDirectory(false).deleteRecursively();

    edit_ = std::move(edit);

    prepareOpenedEdit(*edit_);
    edit_->playInStopEnabled = true;
    useGlobalMasterVolume();
    edit_->getTransport().ensureContextAllocated();
    edit_->ensureNumberOfAudioTracks(1);
    playWholeEdit_ = std::make_unique<PlayWholeEdit>(*edit_);
    endEditedNotes_ = std::make_unique<EndEditedNotes>(*edit_);
    // As opened, converted or not: only what the user changes from here makes a file worth writing
    edit_->resetChangedStatus();
    EditFileOps::autoSaveEdit(*edit_);

    editViewState_ = std::make_unique<EditViewState>(*edit_, MoToolApp::getSelectionManager());
    showEdit();
    window_.setSize(w, h);
    window_.repaint();
    if (keepsMovedView())  // from here on: showing the edit may have placed its view
        openedView_ = std::make_unique<OpenedView>(*edit_);
}

// ================================= MainController =============================================
void ArrangerController::initialize() {
    auto title = String::fromUTF8("Pixel Matter μZX Studio v") + MoToolApp::getApp().getApplicationVersion();
    setMainWindowTitle(title);
    window_.setComponentID("studio");

    #if !JUCE_MAC
    // Set menu bar on the window (macOS uses system menu bar set in AppController)
    window_.setMenuBar(&MoToolApp::getAppController());
    #endif

    BaseController::initialize();
}

ArrangerController::~ArrangerController() {
    #if !JUCE_MAC
    // Clear menu bar from the window
    window_.setMenuBar(nullptr);
    #endif

    // TODO actually we should clean up the render files when closing/destroying an edit, not when closing the app
    // We can subclass the edit and override destructor to do this
    if (edit_ != nullptr) {
        Helpers::removeUnusedRenderFiles(*edit_);
    }

    // Destroy UI components before editViewState_ is implicitly destroyed,
    // since components reference it in their destructors.
    window_.clearContentComponent();
}

bool ArrangerController::canOpen(const File& file) const {
    return file.hasFileExtension(EditFileOps::getDefaultEditFileSuffix());
}

void ArrangerController::openFiles(const Array<File>& files) {
    EditFileOps::setRecentEditsDirectory(engine_.getPropertyStorage(), files.getFirst());
    setEdit(createOrLoadEdit(files.getFirst()), true);
}

void ArrangerController::handleNew() {
    auto newEdit = createOrLoadEdit(EditFileOps::getUnnamedEditFile(engine_.getPropertyStorage()));
    setEdit(std::move(newEdit), true);
}

void ArrangerController::handleOpen() {
    auto location = EditFileOps::getRecentEditsDirectory(engine_.getPropertyStorage());
    FileChooser fc("Open file", location, EditFileOps::getAppFileGlob());
    if (fc.browseForFileToOpen()) {
        auto selectedFile = fc.getResult();
        if (selectedFile.existsAsFile()) {
            EditFileOps::setRecentEditsDirectory(engine_.getPropertyStorage(), selectedFile);
        }
        auto newEdit = createOrLoadEdit(selectedFile);
        setEdit(std::move(newEdit), true);
    }
}

void ArrangerController::handleOpenRecent(int fileIndex) {
    auto recentFiles = EditFileOps::getRecentEdits(engine_.getPropertyStorage());
    if (fileIndex >= 0 && fileIndex < recentFiles.size()) {
        File selectedFile(recentFiles[fileIndex]);
        if (selectedFile.existsAsFile()) {
            auto newEdit = createOrLoadEdit(selectedFile);
            setEdit(std::move(newEdit), true);
        } else {
            // File no longer exists, remove from recent files
            AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,
                "File Not Found",
                "The file '" + selectedFile.getFileName() + "' could not be found.",
                "OK");
            // The file will be automatically removed next time getRecentEdits() is called
            MoToolApp::getCommandManager().commandStatusChanged(); // Refresh menu
        }
    }
}

void ArrangerController::handleClearRecentFiles() {
    EditFileOps::clearRecentEdits(engine_.getPropertyStorage());
    MoToolApp::getCommandManager().commandStatusChanged(); // Refresh menu to show empty state
}

void ArrangerController::handleSaveAs() {
    if (edit_ == nullptr) return;

    if (EditFileOps::saveEditAsWithDialog(*edit_)) {
        // TODO use listener or callback to update title when edit file changes
        auto name = edit_->editFileRetriever().getFileNameWithoutExtension();
        setMainWindowTitle(name);
    }
}

void ArrangerController::handleRecord() {
    if (edit_ == nullptr) return;

    bool wasRecording = edit_->getTransport().isRecording();
    te::AppFunctions::record();
    if (wasRecording) {
        te::EditFileOperations(*edit_).save(true, true, false);
    }
}

std::unique_ptr<te::Edit> ArrangerController::createOrLoadStartupEdit() {
    return createOrLoadEdit(EditFileOps::getStartupEditFile(engine_.getPropertyStorage()));
}


void ArrangerController::showEdit() {
    // The window keeps its size: fitted to the new document, made at 0 x 0, it would shrink and move
    window_.setContentOwned(new MainDocumentComponent(*edit_, *editViewState_), false);
    setMainWindowTitle(edit_->editFileRetriever().getFileNameWithoutExtension());
}

NoteEditorComponent* ArrangerController::getNoteEditor() const {
    const auto* document = dynamic_cast<const MainDocumentComponent*>(window_.getContentComponent());
    return document != nullptr ? document->getNoteEditor() : nullptr;
}

void ArrangerController::zoomToSelection() {
    auto objects = MoToolApp::getSelectionManager().getSelectedObjects();
    objects = te::getClipSelectionWithCollectionClipContents(objects);
    auto range = te::getTimeRangeForSelectedItems(objects);
    auto viewState = getEditViewState();
    if (viewState != nullptr && !range.isEmpty()) {
        viewState->zoom.zoomToRange(range);
    }
}

}  // namespace MoTool
