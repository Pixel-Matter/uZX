# Refactoring plan

Findings from two source-inspection reviews. The November 2026 one (findings 1–20) is done and deleted. The December 2026 one read the code added since commit `809b5eb` for bugs, and the whole tree for structure. Its findings 21–25, four bugs in the Player and dead code, were fixed right after it. Nothing here was established by running the app: each finding is read from the code, and a bug fix starts with a test that fails.

New findings go here with the next free number, and on the [TODO.md](TODO.md#refactoring) checklist. Numbers are stable IDs, not an order. A finished finding is deleted from both. The deferred notes at the end were inspected and not promoted to findings.

Keep each step small and behavior-preserving: establish the ownership boundary first, then change behavior separately. Do not introduce a general framework for these extractions. If a step changes anything users can see or do, update `user-guide.md` in the same commit.

## Before Player 1.0

Size: S is a local change with its test, M touches several files, L is a series of changes.

### 26. Player and Studio repeat the same file commands (M)

`AppController::perform` in [MainController.cpp](../src/controllers/MainController.cpp) asks `isPlayer` in five file commands to call a method of the same name on one controller or the other. `handleOpenRecent` and `handleClearRecentFiles` have the same body in `PlayerController` and `ArrangerController`.

Fix: put the two shared bodies in `BaseController`, make Open, Save and Save As its virtual methods, and call them on the app's current controller. Then move `BaseController` and `ArrangerController` to files of their own. Wait for the open spectrum analyzer and scenario render branches, which touch these files.

## After Player 1.0

### 27. Studio: a note bent below MIDI note −1 can end the app in just intonation (S)

`RationalTuning::midiNoteToFrequency` uses `midiNote / 12` and `midiNote % 12`, which round towards zero. With tonic B and note −2 the index is −1, `cachedRatios.at` throws, and the exception leaves a `noexcept` function on the audio thread. The pitch is the note plus its bend, limited nowhere. Fix: floor division and modulo.

### 29. Studio: chip instrument state that outlives its notes (S)

- The timbre, pan and priority controllers in `MPEInstrumentFx` survive all-notes-off and a transport jump; `NoteDecoder::reset` clears its own.
- CC 120 (All Sound Off) does nothing: JUCE's `MPEInstrument` handles only CC 121 and 123.
- Held notes keep their old pitch after `NotesToPsgMapper::setTuningSystem`, until the next MIDI event.

### 30. Studio: Render to PSG can start with a wrong recording (S)

`renderSelectedTrackToPsgTrack` attaches the `PsgRecorder` to the live mixer before `renderTrackToFile` stops the transport. A live block in between moves the recorder on, and it never goes back, so the start of the export is lost or shifted. Fix: stop the transports first. Also check the file stream's status after the last write, so a full disk is reported.

### 31. Studio: an automated MIDI plugin follows its curves once a block (S, engine fork)

With fine-grain automation, Tracktion's `PluginNode::process` splits a block and takes each part's start off the MIDI going in. It does not add it back to the MIDI coming out, so notes of the second part on would play up to a block early, and two frames of μZX Instrument in one block would reach MIDI to PSG out of order. `playMidiEffectsInWholeBlocks` in [MidiEffect.h](../src/plugins/uZX/midi_effects/MidiEffect.h) therefore turns fine-grain automation off for our MIDI plugins through `PluginManager::canUseFineGrainAutomation`.

Two things are left:

- μZX Instrument reads its parameters when a note starts, so a note takes a curve's value from the start of its audio block: up to 11 ms before it with blocks of 512 at 48 kHz, 43 ms with 2048, where it was 3 ms in parts. In a loop that is not a whole number of blocks a note close behind a step can change from pass to pass. Measured with 2048: a note 20 ms behind a step from 100 to 50 % had the old level on five passes of nine.
- The switch is for our plugins. A plugin of the engine or of another maker in front of ours still sends MIDI with wrong times when a parameter is automated. Measured with a flat curve on the engine's MIDI Modifier before μZX Instrument, blocks of 1024 and notes of one frame: notes silent, early and sounding on.

The fix belongs in the `Pixel-Matter/tracktion_engine` fork: add each part's start to the MIDI coming out. That cures both. Then remove the switch: the test “An automated instrument in audio blocks longer than its frame” in `SilentNotes.test.cpp` must pass without it.

### 32. Studio: memory allocation on the audio thread (S)

`VoiceManager::findVoiceToSteal` clears its array with `clear()`, which frees the storage `addVoice` reserved, and sorts it again for every voice added. Use `clearQuick()` and sort once. `MPEInstrumentFx` also builds a new `MidiMessageArray` each block; make it a member.

### 33. Shared code depends on the controllers and the GUI (M)

- Plugins and view models include `Parameters.h` and `BindedAutoParameter.h` from `controllers` (8 files); `FileOps.cpp` and `DemoTunes.cpp` include `PropertyStorage.h`. None of these three is a controller: move them below, by file moves alone.
- 14 GUI files include `EditState.h`, which holds zoom, viz, track and note-lane state together. Split it by class and move it to `viewmodels`.
- `UIBehavior.h` and `App.h` include GUI headers that every includer then gets; include them in the `.cpp` files.

### 34. Files that do several jobs (L, one at a time)

- `Helpers.cpp` (661 lines): tune import, track rendering, dialogs, chip setup, CSV settings. Split along those lines.
- `PsgClipComponent.cpp` (1,639): move out the hover text, the tile cache and the legend.
- `PsgTempoDetector.cpp` (1,195): move out the part that applies a tempo to the edit.
- `TrackHeaderComponent`'s constructor: about 100 lines of input routing.

Split a file when a change next needs it, not for its length. `TempoInspector.cpp` is long but does one thing; leave it.

### 35. Small ones

- `getLastCsvExportDirectory` and its setter open a settings file of their own instead of using `PropertyStorage`.
- Recent files are saved joined with `;`, so a path with a `;` in it is lost from the list.
- `PsgClip::getRegisterDump` sizes its array by a frame index read from the project, unchecked: a damaged `.uzx` can use up the memory.
- `BatchRender` repeats the version check and loading of `createOrLoadEdit`.
- `getRendersDirectory` cuts a project's name at its last dot: "song v1.2" and "song v1.3" share the folder `song v1.Renders`.
- Tests: `EndEditedNotes.test.cpp` has a `Song` of its own that makes the track, the clip and the devices and settles a write as `SoundingNotes::Song` (`src/controllers/SoundingNotesTestHelpers.h`) does. Let it use the harness.

## Deferred review notes

Two prototype test sources are commented out in `sources.cmake`: `CustomClip.test.cpp` and `PsgTrack.test.cpp`. Check their intent and what replaced them before deleting or re-enabling them. `PsgTrack.h` is used only by its test.

`src/gui/nodes` and `src/nodes`, about 1,900 lines, are not compiled. They are kept on purpose.

Static plugin parameters are read on the audio thread while the message thread writes their `CachedValue`. They are single small numbers, so a stale value lasts a block at most; this is formally a data race and not promoted to a finding.

A parameter live-reader slot also has implicit exclusive-ownership assumptions: `BindedAutoParameter` sets the slot of its `ParameterValue` in its constructor and clears it unconditionally in its destructor. Lifecycle tracing, including MIDI mapping, found no overlapping attachment or replacement, so this is not promoted to a refactoring task:

- `PluginBase::addParam` is the only place a `BindedAutoParameter` is created, once per `ParameterValue`, in the constructors of the AY and ChipInstrument plugins. Each `ParameterValue` is a member of one plugin instance, and no code rebuilds a plugin's parameter list.
- MIDI mapping creates no parameters. `MidiParameterMapping`, the widget endpoints, and Tracktion's `ParameterControlMappings` hold reference-counted pointers to the plugin's existing parameter and never write the slot.
- The mapping's reference does not let the parameter outlive the `ParameterValue` it refers to. The plugin destructors call `notifyListenersOfDeletion`, which reaches `AutomatableEditItem::deleteAutomatableParameters`; that removes the mapping and the plugin's own reference while the plugin's members are still alive. Device UIs hold a `Plugin::Ptr`, so their parameter pointers cannot outlive the plugin either.
- Mapped controller values are delivered on the message thread (`MidiInputDevice` posts them through an async updater), so they do not race the slot.

The `AYChipMappedParameter` tests cover the mapped case. The contract depends on every plugin with bound parameters calling `notifyListenersOfDeletion` in its destructor; a plugin that omits it would leave a mapped parameter clearing the slot of a destroyed `ParameterValue`.

The same tracing found a mapping defect unrelated to the slot, recorded in the Global TODO: deleting a plugin removes its controller mappings from `ParameterControlMappings` in memory, and undoing the deletion creates a new plugin object that is never mapped again, although the edit state still lists the mapping. The next save then rewrites the state from memory and drops it.

Async UI actions need a separate lifetime check: `TitleBar::showDeviceMenu` in [DevicePanelItem.cpp](../src/gui/devices/DevicePanelItem.cpp) captures `this` for Remove Device; the transport FPS menu does likewise, and file-chooser callbacks retain engine/controller references. Native menu/chooser cancellation guarantees on component destruction were not verified, so these captures alone are not reported as proven crashes. Trace dismissal and shutdown first; where an action should survive its view, capture the appropriate model owner, and where it should be cancelled, use a lifetime guard. Do not keep a whole edit alive accidentally just to preserve a menu action.

Audio-thread locking was reviewed and measured (finding 6, closed) without moving configuration to block boundaries. `AYChipPlugin` and `NotesToPsgMapper` each hold one lock across rendering. On the message thread, the clock, chip type, MIDI channel and tuning setters, `reset`, and register reads take it for O(1) work. `initialise` creates the chip and sizes the scope lanes under it, because the old graph may still be rendering. `deinitialise` runs only once no graph node holds the plugin. The replaced tuning is now freed after the mapper's lock is released. In a Debug build, about 3,300 chip setting changes a second left AY block times unchanged (p99 about 340 µs, the same as idle). About 14,000 retunes a second raised the mapper's p99.9 from 4–11 µs idle to 15 µs, or 20–25 µs before the tuning was freed outside the lock. The worst blocks were OS scheduling outliers, which also occur idle. Revisit only if a glitch is heard while settings change.

View-state validation was inspected but not promoted to another task. Gesture zoom paths clamp their scale, while persisted/direct zoom and track-height setters have weaker invariants. Verify supported load/caller inputs before treating malformed state as a current product failure; keep any later normalization at the owning state boundary rather than adding guards to every painter.
