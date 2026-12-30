# Source files used by both GUI app and tests
set(SHARED_SOURCES
    util/CommandLine.cpp
    util/Midi.cpp
    util/PipedProcess.cpp
    util/UpdateCheck.cpp

    formats/video/VideoExport.cpp

    formats/psg/TurboSound.cpp

    formats/TuneFile.cpp
    formats/tracker/TrackerModule.cpp
    formats/zxart/ZxArtName.cpp
    formats/taym/TaymFile.cpp
    formats/mtc/MtcFile.cpp
    formats/tuning/TuningCsv.cpp

    controllers/ParamEndpoint.cpp

    models/PsgCC.cpp
    models/TimerCC.cpp
    models/TimerBank.cpp
    models/TrackColour.cpp
    models/InstrumentPalette.cpp
    models/PsgList.cpp
    models/PsgRecorder.cpp
    models/PsgClip.cpp
    models/PsgSoundingStates.cpp
    models/ClipTimers.cpp
    models/TimerSpans.cpp
    models/PsgFrameRetimer.cpp
    models/PsgRowEvidence.cpp
    models/PsgTempoDetector.cpp
    models/Selectable.cpp
    models/EditUtilities.cpp
    models/ProjectMetadata.cpp
    models/SnapLadder.cpp
    models/GroupLimit.cpp
    models/NoteEdits.cpp

    models/tuning/Ratios.cpp
    models/tuning/Scales.cpp
    models/tuning/TuningRegistry.cpp
    models/tuning/TemperamentSystem.cpp
    models/tuning/TuningSystemBase.cpp
    models/tuning/AutoTuning.cpp
    models/tuning/TuningTable.cpp
    models/tuning/TuningDetector.cpp
    models/tuning/ProjectTuning.cpp

    viewmodels/tuning/TuningPlayer.cpp
    viewmodels/tuning/MultitrackMidiPreview.cpp
    viewmodels/timeline/TrackPitchAxis.cpp
    viewmodels/timeline/MidiPitchAxis.cpp
    viewmodels/timeline/TrackNotes.cpp
    viewmodels/timeline/NoteAudition.cpp

    plugins/uZX/aychip/aychip.cpp
    plugins/uZX/aychip/AYPlugin.cpp
    plugins/uZX/aychip/ChipTimers.cpp
    plugins/uZX/aychip/ChannelMuter.cpp
    plugins/uZX/midi_logger/MidiLoggerPlugin.cpp
    plugins/uZX/notes_to_psg/NotesToPsgMapper.cpp
    plugins/uZX/notes_to_psg/NotesToPsgPlugin.cpp
    plugins/uZX/midi_effects/NoteFrame.cpp
    plugins/uZX/midi_effects/PerformanceInput.cpp
    plugins/uZX/instrument/ChipInstrument.cpp
    plugins/uZX/instrument/ChipInstrumentPlugin.cpp
    plugins/uZX/instrument/InstrumentLayers.cpp
    plugins/uZX/instrument/InstrumentModifiers.cpp
    plugins/uZX/instrument/InstrumentSteps.cpp
    plugins/uZX/instrument/PaletteSounds.cpp
    plugins/uZX/scope/ScopePlugin.cpp
)

# GUI-specific files
set(GUI_SOURCES
    util/DemoTunes.cpp
    util/UserGuide.cpp
    util/FileOps.cpp
    util/Helpers.cpp

    gui/common/Utilities.cpp
    gui/common/ProgressDialog.cpp
    gui/common/ParamBindings.cpp
    gui/common/ComboBindingWithPresets.cpp
    gui/common/LookAndFeel.cpp
    gui/common/LabeledSlider.cpp
    gui/common/MidiParameterMapping.cpp
    gui/common/MouseListener.cpp
    gui/common/LevelMeter.cpp
    gui/common/EnvelopeShapes.cpp
    gui/common/Icons.cpp

    controllers/MainController.cpp
    controllers/TuningController.cpp
    controllers/PlayerController.cpp
    controllers/App.cpp
    controllers/BatchRender.cpp
    controllers/EditState.cpp
    controllers/EndEditedNotes.cpp
    controllers/PlayheadClock.cpp
    controllers/RememberedStereo.cpp

    # gui/nodes/GraphEditorPanel.cpp
    gui/common/KeyMenu.cpp
    gui/common/Transport.cpp
    gui/main/AboutDialog.cpp
    gui/main/UpdateDialog.cpp
    gui/main/ProjectInfoDialog.cpp
    gui/main/MainWindow.cpp
    gui/main/PlayerDocument.cpp
    gui/main/Footer.cpp
    gui/video/VideoRenderJob.cpp
    gui/video/RenderVideoDialog.cpp
    gui/tuning/TuningPreviewGrid.cpp
    gui/tuning/TuningPreview.cpp

    gui/timeline/PlayheadComponent.cpp
    gui/timeline/TimelineGrid.cpp
    gui/timeline/ClipComponents.cpp
    gui/timeline/TrackComponents.cpp
    gui/timeline/EditComponent.cpp
    gui/timeline/NoteLanes.cpp
    gui/timeline/PsgClipComponent.cpp
    gui/timeline/TempoInspector.cpp
    gui/timeline/TuningPickerComponent.cpp
    gui/timeline/PsgParamEditorComponent.cpp
    gui/timeline/DragGesture.cpp
    gui/timeline/SelectionRectangle.cpp
    gui/timeline/ArrowNudge.cpp
    gui/timeline/NotePress.cpp
    gui/timeline/KeyScrollBar.cpp
    gui/timeline/NoteEditorComponent.cpp
    gui/timeline/VelocityLaneComponent.cpp
    gui/timeline/InstrumentsPanel.cpp
    gui/timeline/Ruler.cpp
    gui/timeline/TimeScrollBar.cpp
    gui/timeline/ClipEditorContent.cpp
    gui/timeline/ClipEditorPanel.cpp

    viewmodels/InstrumentChoices.cpp

    gui/devices/PluginTree.cpp
    gui/devices/TrackDevicesPanel.cpp
    gui/devices/PluginDeviceUI.cpp
    gui/devices/PluginUIAdapterRegistry.cpp
    gui/devices/DevicePanelItem.cpp
    gui/devices/GenericPluginAdapters.cpp
    gui/devices/LevelMeterUI.cpp

    plugins/uZX/aychip/ChipClockPresets.cpp
    plugins/uZX/aychip/AYPluginEditor.cpp
    plugins/uZX/instrument/ChipOscillatorControls.cpp
    plugins/uZX/instrument/FramesView.cpp
    plugins/uZX/instrument/ModifierControls.cpp
    plugins/uZX/instrument/ChipInstrumentUI.cpp
    plugins/uZX/notes_to_psg/NotesToPsgPluginUI.cpp
    plugins/uZX/scope/ScopePluginUI.cpp
)

# Test-specific files to include in the test target
set(TEST_SOURCES
    ## models/PsgTrack.test.cpp
    ## models/CustomClip.test.cpp

    util/CommandLine.test.cpp
    util/enumchoice.test.cpp
    util/Oklch.test.cpp
    util/Helpers.test.cpp
    util/DemoTunes.test.cpp
    util/UserGuide.test.cpp
    util/FileOps.test.cpp
    util/PipedProcess.test.cpp
    util/UpdateCheck.test.cpp

    formats/video/VideoExport.test.cpp

    formats/psg/PsgFile.test.cpp
    formats/psg/TurboSound.test.cpp

    formats/tracker/TrackerModule.test.cpp
    formats/zxart/ZxArtName.test.cpp
    formats/taym/TaymFile.test.cpp
    formats/mtc/MtcFile.test.cpp
    formats/tuning/TuningCsv.test.cpp

    models/Behavior.test.cpp
    models/PsgCC.test.cpp
    models/TimerCC.test.cpp
    models/TrackColour.test.cpp
    models/InstrumentPalette.test.cpp
    models/ClipTimers.test.cpp
    models/PsgParameter.test.cpp
    models/PsgList.test.cpp
    models/PsgSoundingStates.test.cpp
    models/PsgRecorder.test.cpp
    models/PsgClipTuning.test.cpp
    models/PsgRowEvidence.test.cpp
    models/PsgTempoDetector.test.cpp
    models/ProjectFps.test.cpp
    models/ProjectMetadata.test.cpp
    models/SnapLadder.test.cpp
    models/GroupLimit.test.cpp
    models/NoteEdits.test.cpp
    models/tuning/Ratios.test.cpp
    models/tuning/TuningTable.test.cpp
    models/tuning/TuningDetector.test.cpp
    models/tuning/ProjectTuning.test.cpp
    models/tuning/EqualTemperamentTuning.test.cpp
    models/tuning/AutoTuning.test.cpp
    models/tuning/Scales.test.cpp
    models/tuning/RationalTuning.test.cpp

    controllers/BatchRender.test.cpp
    controllers/EditState.test.cpp
    controllers/EndEditedNotes.test.cpp
    controllers/SoundingNotesTestHelpers.h
    controllers/SoundingNotes.test.cpp
    controllers/StartInsideNote.test.cpp
    controllers/SilentNotes.test.cpp
    controllers/NotePriority.test.cpp
    controllers/MainCommands.test.cpp
    controllers/PlayHeadLoop.test.cpp
    controllers/PlayheadClock.test.cpp
    controllers/OpenedView.test.cpp
    controllers/PlayWholeEdit.test.cpp
    controllers/RememberedStereo.test.cpp
    controllers/Parameters.test.cpp

    viewmodels/tuning/TuningViewModel.test.cpp
    viewmodels/tuning/MultitrackMidiPreview.test.cpp
    viewmodels/timeline/TrackPitchAxis.test.cpp
    viewmodels/timeline/MidiPitchAxis.test.cpp
    viewmodels/timeline/TrackNotes.test.cpp
    viewmodels/timeline/NoteAudition.test.cpp

    gui/timeline/TimelineGrid.test.cpp
    gui/timeline/Ruler.test.cpp
    gui/timeline/PlayheadComponent.test.cpp
    gui/timeline/TimeScrollBar.test.cpp
    gui/timeline/ClipComponents.test.cpp
    gui/timeline/EditStackLayout.test.cpp
    gui/timeline/ClipEditorPanel.test.cpp
    gui/timeline/EditComponent.test.cpp
    gui/main/Documents.test.cpp
    gui/timeline/PsgClipComponent.test.cpp
    gui/timeline/TempoInspector.test.cpp
    gui/timeline/PsgParamEditorComponent.test.cpp
    gui/timeline/DragGesture.test.cpp
    gui/timeline/SelectionRectangle.test.cpp
    gui/timeline/ArrowNudge.test.cpp
    gui/timeline/NotePress.test.cpp
    gui/timeline/NoteEditorComponent.test.cpp
    gui/timeline/VelocityLaneComponent.test.cpp
    gui/timeline/InstrumentsPanel.test.cpp
    gui/timeline/PsgClipTestHelpers.h
    gui/timeline/ComponentTestHelpers.h
    gui/timeline/PsgVisualGuide.test.cpp
    gui/timeline/PsgPaintingBenchmark.test.cpp
    gui/video/VideoRenderJob.test.cpp
    gui/video/RenderVideoDialog.test.cpp
    gui/devices/DevicePanelItem.test.cpp
    gui/devices/TrackDevicesPanel.test.cpp

    plugins/uZX/aychip/AYChip.test.cpp
    plugins/uZX/aychip/AYPlugin.test.cpp
    plugins/uZX/aychip/ChipTimers.test.cpp
    plugins/uZX/aychip/ChannelMuter.test.cpp
    plugins/uZX/midi_effects/MidiEffect.test.cpp
    plugins/uZX/midi_effects/MPEInstrumentFx.test.cpp
    plugins/uZX/midi_effects/NoteFrame.test.cpp
    plugins/uZX/midi_effects/PerformanceInput.test.cpp
    plugins/uZX/instrument/ChipInstrument.test.cpp
    plugins/uZX/instrument/ChipInstrumentPlugin.test.cpp
    plugins/uZX/instrument/ChipInstrumentUI.test.cpp
    plugins/uZX/instrument/FramesView.test.cpp
    plugins/uZX/instrument/InstrumentModifiers.test.cpp
    plugins/uZX/instrument/ModifierControls.test.cpp
    plugins/uZX/midi_logger/MidiLoggerPlugin.test.cpp
    plugins/uZX/notes_to_psg/NotesToPsgMapper.test.cpp
    plugins/uZX/notes_to_psg/NotesToPsgPlugin.test.cpp
    plugins/uZX/scope/ScopeBuffer.test.cpp
    plugins/uZX/scope/ScopePluginUI.test.cpp


    gui/common/ParamBindings.test.cpp
    gui/common/LookAndFeel.test.cpp
    gui/common/Icons.test.cpp
    gui/common/KeyMenu.test.cpp
    gui/common/Transport.test.cpp
    gui/common/LevelMeter.test.cpp
    gui/common/ProgressDialog.test.cpp
)
