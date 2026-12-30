#pragma once

#include <JuceHeader.h>

namespace MoTool::Commands {

//==============================================================================
/**  Application commands and menus
*/

class MainAppCommands {
public:
    enum CommandIDs {
        // File Menu
        fileNew             = 1,
        fileOpen,
        fileOpenRecent1     = 10,
        fileOpenRecent2,
        fileOpenRecent3,
        fileOpenRecent4,
        fileOpenRecent5,
        fileOpenRecent6,
        fileOpenRecent7,
        fileOpenRecent8,
        fileClearRecentFiles = 19,
        fileSave            = 20,
        fileSaveAs,
        fileReveal,
        fileImportPsg,
        fileImportAudio,
        fileQuit,
        fileRenderVideo,
        fileProjectInfo,

        // Edit Menu
        editUndo             = 100,
        editRedo,
        editDelete,
        editCut,
        editCopy,
        editPaste,
        editDuplicate,

        // Transport Menu
        transportPlay        = 200,
        transportRecord,
        transportRecordStop,
        transportToStart,
        transportToEnd,
        transportLoop,
        transportPreservePsgTiming,
        transportFollow,
        transportFollowByPage,
        transportFollowByScroll,
        transportStepBack,
        transportStepForward,
        transportFrameBack,
        transportFrameForward,

        // Add Menu
        addAudioTrack        = 300,
        // addAutomationTrack,
        addMidiClip,

        // Track menu
        trackRenderToAudio   = 400,
        trackRenderToPsg,

        // View menu
        viewZoomToProject    = 500,
        viewZoomToSelection,
        viewZoomIn,
        viewZoomOut,
        viewSnapPlayheadToGrid,
        viewVizMode,
        viewExitVizMode,
        viewNextVizLayout,
        viewSwitchVizScopes,
        viewZoomFrames,
        viewZoomRows,
        viewZoomBeats,
        viewZoomBars,
        viewZoomBack,

        // Settings Menu
        settingsAudioMidi    = 600,
        settingsPlugins,
        settingsTuningTables, // Open Tuning Tables window

        // Help Menu
        helpAbout            = 1000,
        helpCheckForUpdates,
        helpUserGuide

        // Add more commands as needed...
    };

    static StringArray getMenuBarNames() {
        return { "File", "Edit", "Transport", "Add", "Track", "View", "Settings", "Help" };
    }

    // Get all commands
    static Array<CommandID> getCommandIDs() {
        CommandID ids[] = {
            fileNew, fileOpen,
            fileOpenRecent1, fileOpenRecent2, fileOpenRecent3, fileOpenRecent4,
            fileOpenRecent5, fileOpenRecent6, fileOpenRecent7, fileOpenRecent8,
            fileClearRecentFiles,
            fileSave, fileSaveAs, fileReveal, fileImportPsg, fileImportAudio, fileQuit, fileRenderVideo, fileProjectInfo,
            editUndo, editRedo, editCut, editCopy, editPaste, editDuplicate, editDelete,
            transportPlay, transportRecord, transportRecordStop, transportToStart, transportToEnd, transportLoop,
            transportPreservePsgTiming, transportFollow, transportFollowByPage, transportFollowByScroll,
            transportStepBack, transportStepForward, transportFrameBack, transportFrameForward,
            addAudioTrack,
            // addAutomationTrack,
            addMidiClip,
            trackRenderToAudio, trackRenderToPsg,
            viewZoomToProject, viewZoomToSelection, viewZoomIn, viewZoomOut,
            viewSnapPlayheadToGrid, viewVizMode, viewExitVizMode,
            viewNextVizLayout, viewSwitchVizScopes,
            viewZoomFrames, viewZoomRows, viewZoomBeats, viewZoomBars, viewZoomBack,
            settingsAudioMidi, settingsPlugins, settingsTuningTables,
            helpUserGuide, helpAbout, helpCheckForUpdates
        };

        return Array<CommandID>(ids, numElementsInArray(ids));
    }

    static PopupMenu createZoomMenu(ApplicationCommandManager* manager, bool includeSelection = true) {
        PopupMenu menu;
        menu.addCommandItem(manager, viewZoomFrames);
        menu.addCommandItem(manager, viewZoomRows);
        menu.addCommandItem(manager, viewZoomBeats);
        menu.addCommandItem(manager, viewZoomBars);
        menu.addSeparator();
        menu.addCommandItem(manager, viewZoomToProject);
        if (includeSelection)
            menu.addCommandItem(manager, viewZoomToSelection);
        menu.addCommandItem(manager, viewZoomBack);
        menu.addSeparator();
        menu.addCommandItem(manager, viewZoomIn);
        menu.addCommandItem(manager, viewZoomOut);
        return menu;
    }

    /** Whether the Player or Studio has the command. Only these are registered, so a command an app
        lacks has no shortcut, menu item, or handler there. */
    static bool isSupported(CommandID id, bool isPlayer) {
        switch (id) {
            case viewVizMode: case viewExitVizMode: case viewNextVizLayout: case viewSwitchVizScopes:
            // Studio keeps the plain arrows for editing
            case transportStepBack: case transportStepForward: case transportFrameBack: case transportFrameForward:
            case helpUserGuide:  // it is the Player's
                return isPlayer;

            // the Player can't add tracks or chips back (Open replaces the tune, so it has no Import), records nothing, and hosts no plugins
            case fileNew: case fileImportPsg: case fileImportAudio:
            case editCut: case editCopy: case editPaste: case editDuplicate: case editDelete:
            case transportRecord: case transportRecordStop: case transportPreservePsgTiming:
            case addAudioTrack: case addMidiClip:
            case trackRenderToAudio: case trackRenderToPsg: case viewZoomToSelection:
            case settingsPlugins:
                return ! isPlayer;

            default:
                return true;
        }
    }

    static Array<CommandID> getCommandIDs(bool isPlayer) {
        auto ids = getCommandIDs();
        ids.removeIf([isPlayer](CommandID id) { return ! isSupported(id, isPlayer); });
        return ids;
    }

    static PopupMenu createMenu(ApplicationCommandManager* manager, const String& menuName) {
        PopupMenu menu;
        if (menuName == "File") {
            menu.addCommandItem(manager, MainAppCommands::fileNew);
            menu.addCommandItem(manager, MainAppCommands::fileOpen);

            // Recent files submenu
            PopupMenu recentMenu;
            recentMenu.addCommandItem(manager, MainAppCommands::fileOpenRecent1);
            recentMenu.addCommandItem(manager, MainAppCommands::fileOpenRecent2);
            recentMenu.addCommandItem(manager, MainAppCommands::fileOpenRecent3);
            recentMenu.addCommandItem(manager, MainAppCommands::fileOpenRecent4);
            recentMenu.addCommandItem(manager, MainAppCommands::fileOpenRecent5);
            recentMenu.addCommandItem(manager, MainAppCommands::fileOpenRecent6);
            recentMenu.addCommandItem(manager, MainAppCommands::fileOpenRecent7);
            recentMenu.addCommandItem(manager, MainAppCommands::fileOpenRecent8);
            recentMenu.addSeparator();
            recentMenu.addCommandItem(manager, MainAppCommands::fileClearRecentFiles);
            menu.addSubMenu("Open Recent", recentMenu);

            menu.addSeparator();
            menu.addCommandItem(manager, MainAppCommands::fileSave);
            menu.addCommandItem(manager, MainAppCommands::fileSaveAs);
            menu.addCommandItem(manager, MainAppCommands::fileReveal);
            menu.addSeparator();
            menu.addCommandItem(manager, MainAppCommands::fileImportPsg);
            menu.addCommandItem(manager, MainAppCommands::fileImportAudio);
            menu.addSeparator();
            menu.addCommandItem(manager, MainAppCommands::settingsTuningTables); // Add Tuning Tool menu item
            menu.addSeparator();
            menu.addCommandItem(manager, MainAppCommands::fileQuit);
        } else if (menuName == "Edit") {
            menu.addCommandItem(manager, MainAppCommands::editUndo);
            menu.addCommandItem(manager, MainAppCommands::editRedo);
            menu.addSeparator();
            menu.addCommandItem(manager, MainAppCommands::editCut);
            menu.addCommandItem(manager, MainAppCommands::editCopy);
            menu.addCommandItem(manager, MainAppCommands::editPaste);
            menu.addCommandItem(manager, MainAppCommands::editDuplicate);
            menu.addCommandItem(manager, MainAppCommands::editDelete);
        } else if (menuName == "Transport") {
            menu.addCommandItem(manager, MainAppCommands::transportPlay);
            menu.addCommandItem(manager, MainAppCommands::transportRecord);
            menu.addCommandItem(manager, MainAppCommands::transportRecordStop);
            menu.addCommandItem(manager, MainAppCommands::transportToStart);
            menu.addCommandItem(manager, MainAppCommands::transportToEnd);
            menu.addSeparator();
            menu.addCommandItem(manager, MainAppCommands::transportLoop);
            menu.addCommandItem(manager, MainAppCommands::transportFollow);
            menu.addCommandItem(manager, MainAppCommands::transportFollowByPage);
            menu.addCommandItem(manager, MainAppCommands::transportFollowByScroll);
            menu.addSeparator();
            menu.addCommandItem(manager, MainAppCommands::transportPreservePsgTiming);
        } else if (menuName == "Add") {
            menu.addCommandItem(manager, MainAppCommands::addAudioTrack);
            // menu.addCommandItem(manager, AppCommands::addAutomationTrack);
            menu.addCommandItem(manager, MainAppCommands::addMidiClip);
        } else if (menuName == "Track") {
            menu.addCommandItem(manager, MainAppCommands::trackRenderToAudio);
            menu.addCommandItem(manager, MainAppCommands::trackRenderToPsg);
        } else if (menuName == "View") {
            menu.addSubMenu("Zoom", createZoomMenu(manager));
            menu.addSeparator();
            menu.addCommandItem(manager, MainAppCommands::viewSnapPlayheadToGrid);
        } else if (menuName == "Settings") {
           #if ! JUCE_MAC  // in the app menu on macOS
            menu.addCommandItem(manager, MainAppCommands::settingsAudioMidi);
           #endif
            menu.addCommandItem(manager, MainAppCommands::settingsPlugins);
            menu.addCommandItem(manager, MainAppCommands::settingsTuningTables);
        } else if (menuName == "Help") {
            menu.addCommandItem(manager, MainAppCommands::helpAbout);
            menu.addCommandItem(manager, MainAppCommands::helpCheckForUpdates);
        }
        return menu;
    }

    static void getCommandInfo(CommandID commandID, ApplicationCommandInfo& result) {
        // DBG("Appcommands::getCommandInfo: " << commandID);
        switch (commandID) {
            // File commands
            case fileNew:
                result.setInfo("New", "Create a new project", "File", 0);
                result.addDefaultKeypress('n', ModifierKeys::commandModifier);
                break;

            case fileOpen:
                result.setInfo("Open...", "Open an existing project", "File", 0);
                result.addDefaultKeypress('o', ModifierKeys::commandModifier);
                break;

            case fileOpenRecent1:
                result.setInfo("Recent File 1", "Open recent file 1", "File", 0);
                break;

            case fileOpenRecent2:
                result.setInfo("Recent File 2", "Open recent file 2", "File", 0);
                break;

            case fileOpenRecent3:
                result.setInfo("Recent File 3", "Open recent file 3", "File", 0);
                break;

            case fileOpenRecent4:
                result.setInfo("Recent File 4", "Open recent file 4", "File", 0);
                break;

            case fileOpenRecent5:
                result.setInfo("Recent File 5", "Open recent file 5", "File", 0);
                break;

            case fileOpenRecent6:
                result.setInfo("Recent File 6", "Open recent file 6", "File", 0);
                break;

            case fileOpenRecent7:
                result.setInfo("Recent File 7", "Open recent file 7", "File", 0);
                break;

            case fileOpenRecent8:
                result.setInfo("Recent File 8", "Open recent file 8", "File", 0);
                break;

            case fileClearRecentFiles:
                result.setInfo("Clear Recent Files", "Clear recent files list", "File", 0);
                break;

            case fileSave:
                result.setInfo("Save", "Save the current project", "File", 0);
                result.addDefaultKeypress('s', ModifierKeys::commandModifier);
                break;

            case fileSaveAs:
                result.setInfo("Save As...", "Save the current project with a new name", "File", 0);
                result.addDefaultKeypress('s', ModifierKeys::commandModifier | ModifierKeys::shiftModifier);
                break;

            case fileReveal:
               #if JUCE_MAC
                result.setInfo("Reveal in Finder", "Reveal the current project in Finder", "File", 0);
               #elif JUCE_WINDOWS
                result.setInfo("Show in Explorer", "Show the current project in Explorer", "File", 0);
               #else
                result.setInfo("Show in Folder", "Show the folder of the current project", "File", 0);
               #endif
                break;

            case fileImportPsg:
                result.setInfo("Import PSG...", "Import PSG file", "File", 0);
                result.addDefaultKeypress('i', ModifierKeys::commandModifier);
                break;

            case fileImportAudio:
                result.setInfo("Import Audio...", "Import audio file", "File", 0);
                break;

            case fileRenderVideo:
                result.setInfo("Render Video...", "Render the tune as a video of its notes and scopes", "File", 0);
                break;

            case fileProjectInfo:
                result.setInfo("Project Info...", "Edit the project's title, author and other metadata", "File", 0);
                break;

            case fileQuit:
                result.setInfo("Quit", "Quit the application", "File", 0);
                result.addDefaultKeypress('q', ModifierKeys::commandModifier);
                break;

            // Edit commands
            case editUndo:
                result.setInfo("Undo", "Undo the last action", "Edit", 0);
                result.addDefaultKeypress('z', ModifierKeys::commandModifier);
                break;

            case editRedo:
                result.setInfo("Redo", "Redo the last action", "Edit", 0);
                result.addDefaultKeypress('z', ModifierKeys::commandModifier | ModifierKeys::shiftModifier);
               #if ! JUCE_MAC
                result.addDefaultKeypress('y', ModifierKeys::commandModifier);
               #endif
                break;

            case editCut:
                result.setInfo("Cut", "Cut the selected notes", "Edit", 0);
                result.addDefaultKeypress('x', ModifierKeys::commandModifier);
                break;

            case editCopy:
                result.setInfo("Copy", "Copy the selected notes", "Edit", 0);
                result.addDefaultKeypress('c', ModifierKeys::commandModifier);
                break;

            case editPaste:
                result.setInfo("Paste", "Paste notes at the playhead", "Edit", 0);
                result.addDefaultKeypress('v', ModifierKeys::commandModifier);
                break;

            case editDuplicate:
                result.setInfo("Duplicate", "Repeat the selected notes right after them", "Edit", 0);
                result.addDefaultKeypress('d', ModifierKeys::commandModifier);
                break;

            case editDelete:
                result.setInfo("Delete", "Delete the selected item", "Edit", 0);
                result.addDefaultKeypress(KeyPress::deleteKey, 0);
                result.addDefaultKeypress(KeyPress::backspaceKey, 0);
                break;

            // Transport commands
            case transportPlay:
                result.setInfo("Play/Pause", "Start or pause playback", "Transport", 0);
                result.addDefaultKeypress(KeyPress::spaceKey, 0);
                break;

            case transportRecord:
                result.setInfo("Record", "Start recording", "Transport", 0);
                // result.addDefaultKeypress('r', 0);
                break;

            case transportRecordStop:
                result.setInfo("Stop Recording", "Stop recording", "Transport", 0);
                // result.addDefaultKeypress('r', 0);
                break;

            case transportToStart:
                result.setInfo("Rewind", "Rewind to the beginning", "Transport", 0);
                result.addDefaultKeypress(KeyPress::leftKey, ModifierKeys::commandModifier);
                result.addDefaultKeypress(KeyPress::homeKey, 0);
                break;

            case transportToEnd:
                result.setInfo("End", "Go to the end", "Transport", 0);
                result.addDefaultKeypress(KeyPress::rightKey, ModifierKeys::commandModifier);
                result.addDefaultKeypress(KeyPress::endKey, 0);
                break;

            case transportStepBack:
                result.setInfo("Step Back", "Move the playhead back to the previous grid line", "Transport", 0);
                result.addDefaultKeypress(KeyPress::leftKey, 0);
                break;

            case transportStepForward:
                result.setInfo("Step Forward", "Move the playhead on to the next grid line", "Transport", 0);
                result.addDefaultKeypress(KeyPress::rightKey, 0);
                break;

            case transportFrameBack:
                result.setInfo("Frame Back", "Move the playhead back one frame", "Transport", 0);
                result.addDefaultKeypress(KeyPress::leftKey, ModifierKeys::altModifier);
                break;

            case transportFrameForward:
                result.setInfo("Frame Forward", "Move the playhead on one frame", "Transport", 0);
                result.addDefaultKeypress(KeyPress::rightKey, ModifierKeys::altModifier);
                break;

            case transportLoop:
                result.setInfo("Loop", "Toggle loop playback", "Transport", 0);
                result.addDefaultKeypress('l', ModifierKeys::commandModifier);
                break;

            case transportFollow:
                result.setInfo("Follow", "Scroll the view to keep the playhead in sight during playback", "Transport", 0);
                result.addDefaultKeypress('f', ModifierKeys::commandModifier | ModifierKeys::shiftModifier);
                break;

            case transportFollowByPage:
                result.setInfo("Follow by Page",
                               "During playback, jump the view a screen on when the playhead reaches its edge",
                               "Transport", 0);
                break;

            case transportFollowByScroll:
                result.setInfo("Follow by Scroll",
                               "During playback, keep the playhead in the left third and scroll the tune under it",
                               "Transport", 0);
                break;

            case transportPreservePsgTiming:
                result.setInfo("Preserve PSG Timing While Changing Tempo",
                               "Keep imported PSG frame timing fixed while changing BPM or frames per beat",
                               "Transport", 0);
                break;

            // Add commands
            case addAudioTrack:
                result.setInfo("Audio Track", "Add a new audio track", "Add", 0);
                result.addDefaultKeypress('t', ModifierKeys::commandModifier);
                break;

            // case addAutomationTrack:
            //     result.setInfo("Automation Track", "Add a new automation track", "Add", 0);
            //     break;

            case addMidiClip:
                result.setInfo("MIDI Clip", "Add an empty MIDI clip to the selected track", "Add", 0);
                break;

            // Track commands
            case trackRenderToAudio:
                result.setInfo("Render to Audio", "Render track to audio track", "Track", 0);
                break;
            case trackRenderToPsg:
                result.setInfo("Render to PSG", "Render what the track's MIDI to PSG plays to a PSG clip and file", "Track", 0);
                break;

            // View commands
            case viewZoomFrames:
                result.setInfo("Frames", "Show each frame at 16 pixels", "View", 0);
                result.addDefaultKeypress('1', ModifierKeys::commandModifier);
                break;

            case viewZoomRows:
                result.setInfo("Groove Rows",
                               "Show an average groove row at 32 pixels, or a quarter beat without a groove",
                               "View",
                               0);
                result.addDefaultKeypress('2', ModifierKeys::commandModifier);
                break;

            case viewZoomBeats:
                result.setInfo("Beats", "Show each beat at 16 pixels", "View", 0);
                result.addDefaultKeypress('3', ModifierKeys::commandModifier);
                break;

            case viewZoomBars:
                result.setInfo("Bars", "Show each bar at 16 pixels", "View", 0);
                result.addDefaultKeypress('4', ModifierKeys::commandModifier);
                break;

            case viewZoomBack:
                result.setInfo("Previous Zoom", "Restore the previous timeline position and zoom", "View", 0);
                result.addDefaultKeypress('X', 0);
                break;

            case viewZoomToProject:
                result.setInfo("Zoom to Project", "Fit the whole project in the window", "View", 0);
                result.addDefaultKeypress('Z', ModifierKeys::shiftModifier);
                break;

            case viewZoomToSelection:
                result.setInfo("Zoom to Selection", "Fit the selection in the window", "View", 0);
                result.addDefaultKeypress('Z', 0);
                break;

            case viewZoomIn:
                result.setInfo("Zoom In", "Zoom in", "View", 0);
                result.addDefaultKeypress('=', 0);
                // keys arrive with their Shift: German = is Shift+0 and + has its own key, US + is Shift+=
                result.addDefaultKeypress('=', ModifierKeys::shiftModifier);
                result.addDefaultKeypress('+', 0);
                result.addDefaultKeypress('+', ModifierKeys::shiftModifier);
                break;

            case viewZoomOut:
                result.setInfo("Zoom Out", "Zoom out", "View", 0);
                result.addDefaultKeypress('-', 0);
                break;

            case viewSnapPlayheadToGrid:
                result.setInfo("Snap Playhead to Grid",
                               "Snap the playhead to the nearest visible grid line when you click or drag it",
                               "View", 0);
                break;

            case viewVizMode:
                result.setInfo("Viz Mode", "Full screen with only the notes and each chip's scopes", "View", 0);
                result.addDefaultKeypress('f', 0);
                break;

            case viewExitVizMode:
                result.setInfo("Exit Viz Mode", "Leave Viz mode", "View", 0);
                result.addDefaultKeypress(KeyPress::escapeKey, 0);
                break;

            case viewNextVizLayout:
                result.setInfo("Next Layout", "In Viz mode, show notes and scopes, then notes, then scopes", "View", 0);
                result.addDefaultKeypress('v', 0);
                break;

            case viewSwitchVizScopes:
                result.setInfo("Switch Scopes", "In Viz mode, stack the scopes or set them side by side", "View", 0);
                result.addDefaultKeypress('s', 0);
                break;

            // Settings commands
            case settingsAudioMidi:
                result.setInfo("Audio Settings...", "Open the audio and MIDI settings", "Settings", 0);
                result.addDefaultKeypress(',', ModifierKeys::commandModifier);
                break;

            case settingsPlugins:
                result.setInfo("Plugins...", "Open the plugin manager", "Settings", 0);
                break;

            case settingsTuningTables:
                result.setInfo("Tuning Tables...", "Open the tuning tables editor in a new window", "Settings", 0);
                result.addDefaultKeypress('T', ModifierKeys::commandModifier | ModifierKeys::shiftModifier);
                break;

            // Help commands
            case helpUserGuide:
                result.setInfo("User Guide", "Open the user guide in the browser", "Help", 0);
                break;

            case helpAbout:
                result.setInfo("About", "Show about dialog", "Help", 0);
                break;

            case helpCheckForUpdates:
                result.setInfo("Check for Updates...", "See whether a newer release is out", "Help", 0);
                break;

            // Add more command info...
        }
    }
};


} // namespace MoTool::Commands
