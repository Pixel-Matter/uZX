# μZX Development TODO

Granular open tasks for μZX Studio and the shared engine. Player priorities are in [ROADMAP.md](ROADMAP.md). A finished task is deleted here; what it changed for users goes to [CHANGELOG.md](../CHANGELOG.md).

## Refactoring

Findings of the code quality review by their number in [refactoring.md](refactoring.md), which holds the evidence, the review's scope and its deferred notes.

Before Player 1.0:

- [ ] 26: file commands repeated by the Player and Studio

After Player 1.0:

- [ ] 27: just intonation, a note bent below MIDI note −1 can end the app
- [ ] 29: chip instrument state that outlives its notes
- [ ] 30: Render to PSG can start with a wrong recording
- [ ] 31: an automated MIDI plugin follows its curves once a block
- [ ] 32: memory allocation on the audio thread
- [ ] 33: shared code depends on the controllers and the GUI
- [ ] 34: files that do several jobs
- [ ] 35: small ones

## Design tokens

The Player draws with `Colors`, `Fonts` and `Space` from `src/gui/common/LookAndFeel.h`: colours by role, a type scale of point heights, gaps named by what they separate. Studio-only views and the dialogs still set their own numbers.

- [ ] Spacing in Studio's views to `Space`: Tempo Inspector, the tuning picker (`TuningPickerComponent`, about 15 layout numbers), the PSG parameter editor, the NotesToPsg, ChipInstrument and Scope plugin UIs, the generic plugin adapters
- [ ] Spacing and type in the dialogs and windows: Render Video, Audio Settings, Tuning (`TuningPreview`, `TuningPreviewGrid`), About, Update, Progress
- [ ] Labels and text editors that set no font get JUCE's height 15 (em 12.4, between `body` and `menu`): give them `Fonts::body` through `MoLookAndFeel`
- [ ] Fonts sized by layout instead of the scale: `LabeledSlider` and `ComboBox` labels (`withPointHeight(labelHeight)`), note-lane names (`jmin(11, noteHeight - 2)`, or 9), the progress bar's text (`height * 0.6`); snap them with `Fonts::fit` or give each a step
- [ ] Studio's track header: the name row's `8 + font height` and the 20 px buttons, on the grid
- [ ] Control heights: rows and buttons are 16, 18, 20, 24, 28, 32 or 40, chosen per file; name the few the UI needs next to `Space`
- [ ] `gui/nodes`, not compiled, draws with JUCE's named colours and literal sizes: move it to the tokens when it comes back

## Arranger mode

- [ ] Double timecode
- [ ] Double ruler (second is below the timeline)
- [ ] Virtual MIDI keyboard (see audio plugin host)
- [ ] Track level knob/slider
- [ ] Track devices intermediate level meters
- [ ] Zoom slider
- [ ] The zoom keys (`Cmd+1` to `Cmd+4`, in, out, **Previous Zoom**, to project, to selection) act on the time view used last, the timeline or the clip editor; `Home` and `End` scroll that view to the playhead. Today they are the timeline's alone. Not by JUCE's keyboard focus: the timeline takes none, and a text field, a menu or a plugin's window would take it away. One value in `EditViewState`, not saved: a press in the timeline or its ruler sets it to the timeline; a press in the editor, its ruler or the **Velocity** lane, and opening a clip, to the editor; closing the editor, or deleting its clip, back to the timeline. A press on devices, the transport bar or a menu, a wheel and a hover leave it. The active view needs a mark, such as a brighter ruler. In the editor **Zoom to Selection** fits the selected notes, or the open clip when none is
- [ ] Moving clips around
- [ ] Moving tracks around
- [ ] BPM automation
- [ ] Time sig automation

## Global

- [ ] Icons (fontaudio, Font Awesome, octicons, nerd-fonts)
- [ ] Undoing a plugin deletion loses its MIDI CC mappings: the deletion removes them from `ParameterControlMappings` in memory, the restored plugin is a new object that is not mapped again, and the next save drops them from the project
- [ ] Crash audit leftover, not exercised live: quit while a render progress dialog is up (Studio)
- [ ] Device UIs register themselves from static objects (`REGISTER_PLUGIN_UI_ADAPTER`), which the linker drops from the `motool_common` static library unless each platform links all of it (`-force_load`, `/WHOLEARCHIVE`, `--whole-archive`; Linux lacked it until the level meter showed as a generic plugin). Replace the three flags with one of:
  - an OBJECT library: every object is always linked, no platform flags
  - an explicit `registerDeviceUIs()` called at startup: nothing depends on the linker, at the price of one central list
- [ ] `Cmd` with the mouse flips playhead snapping, as in Ableton Live, Bitwig and Studio One: with **Snap Playhead to Grid** off it snaps to the grid, where it now does nothing (`TimelineGrid::playheadTimeAtX`)

## Windows

Found by hand on 2026-12-23 in Debug builds of `b8bfa3f`, on Windows 11 with a screen of about 1529 × 860 points.

- [ ] Messages hide behind the main window: **Can't Open File** and the like (`MainController`) pile up there unseen, and **Export Successful** after a CSV export (`TuningPreview`) also blocks the main window until it is found. Give each the window it belongs to
- [ ] The folder of the last CSV export is forgotten: its own settings file object is overwritten by the app's (35 in [refactoring.md](refactoring.md))
- [ ] Viz mode only maximises the window: the title bar, the menu and the taskbar stay, though the user guide says it fills the screen
- [ ] Tempo Inspector opens with its title bar above the top of a small screen: fit it to the display
- [ ] File dialogs suggest the name of a folder that doesn't exist, such as “μZX Studio”: `PropertyStorage`'s default `Documents\<app name>` is never made
- [ ] `taskkill` without `/F` leaves the Player running but dead; the close button and `Ctrl+Q` work. It probably closes JUCE's hidden message window too
- [ ] Look into: after two fast `Ctrl+Z` in the Player, channel A once stayed muted; not reproduced, and one undo at a time works
- [ ] Look into, not only on Windows: `uZXTuning` opens Studio's full window, titled “Unnamed” and with a generic icon

## Tracktion fork

Fixes in upstream [Tracktion Engine](https://github.com/Tracktion/tracktion_engine) that `Pixel-Matter/tracktion_engine`, based on `9d622faa`, lacks. Pick them one at a time: updating the whole fork also moves JUCE to its development version. Whether uZX meets these bugs was not checked.

- [ ] [#481](https://github.com/Tracktion/tracktion_engine/pull/481): a render could hang forever on an auto-tempo clip
- [ ] [#550](https://github.com/Tracktion/tracktion_engine/pull/550): a crash when an edit is closed while it loads
- [ ] [#493](https://github.com/Tracktion/tracktion_engine/pull/493): a clip's offset in beats was wrong in time signatures not in quarter notes
- [ ] [#485](https://github.com/Tracktion/tracktion_engine/pull/485): a Release build with GCC 15 fails, and with it the fork's Linux Release CI jobs

Not upstream either, to fix in the fork:

- [ ] A note that sounds while its MIDI clip is written hangs. Every write rebuilds the playback graph, and a `MidiNode` that replaces one of the old graph neither strikes what sounds nor ends what the old node struck (`tracktion_MidiNode.cpp`, `prepareToPlay`: `shouldCreateMessagesForTime`). An MPE clip also hands its notes other channels after a write. The fix: the new node ends the notes its sequence no longer holds, on the channels the old one played them on. `LoopingMidiNode` does end them, but reads an MPE sequence, which `MidiList` writes in seconds, as beats. Until then `EndEditedNotes` (`src/controllers/`) sends the clip's track an all-notes-off after each write in playback, which also cuts the clip's notes that should sound on; remove it with the fix
- [ ] Playback that starts or jumps inside the notes of an MPE clip strikes those on channels 2 to 14 only, while `MidiList` deals a clip's notes channels 2 to 16: `tracktion_EditNodeBuilder.cpp:685-686`, `juce::Range<int> (2, 15)`, an exclusive end, should be `(2, 17)`. A clip with 14 or more pitches before a long chord meets it. The test to add with the fix, kept out of the suite until then, is “A note the engine dealt channel 15 or 16 sounds when playback starts inside it”, with the harness of `src/controllers/SoundingNotesTestHelpers.h`: at 120 bpm sixteenths on the keys 40 to 52 from beat 0, then C4, E4 and G4 at beat 3.5 for four beats, which are dealt channels 15, 16 and 2; play from 2.5 s and read the chip at 3 s. All three should sound, and only G4 does
- [ ] Playback that starts, jumps or loops inside the notes of an MPE clip strikes those that sound there one channel after another, 0.1 ms into the first block: `MidiNodeHelpers::createMessagesForTime` (`tracktion_MidiNodeHelpers.h:39-47`), and its twin in `tracktion_LoopingMidiNode.cpp:499-527`. μZX Instrument takes them as struck at one time, after a note that starts right there. So of more than three the three highest play, where playback from the top has the three newest, and a note that starts where playback starts waits behind three that sound, on every pass of a loop from there. Where that place is on a frame of the instrument, as every beat is at 120 bpm, the note is heard for that one frame first. A note whose start is a rounding step before the place playback starts counts as one that sounds there. So with the playhead exactly on such a note, as on beat 1.5 at 100 bpm, it is struck 0.1 ms late and begins a frame later, 1/50 s, in that first pass only. The fix: strike them at the block's start, before the block's own events, in the order of their note-ons. With that and the sort in the next entry, μZX Instrument's own order by key (`VoiceManager::startNewMoment`) goes. The test “Where playback starts or a loop turns inside more than three notes, the highest play” in `NotePriority.test.cpp` holds what plays there today; its expectations change with the fix. At 120 bpm, the chip read at 2.2 s: (a) C4 at beat 0 for a quarter beat, then A4 from beat 2, F4 from 2.25, G4 from 2.5 and C4 from 3, all to beat 6: from the top the chip has C4, F4 and G4, and played from beat 4 it has F4, G4 and A4. (b) E3, G3 and B3 from beat 0 for 8 beats and C5 at beat 4 for one: from the top the chip has G3, B3 and C5, and played from beat 4, or in a loop from there, it has E3, G3 and B3. Both should play as from the top
- [ ] Playback that starts, jumps or loops inside a note of an MPE clip restates its timbre, pressure and bend and no other controller: `MPEStartTrimmer::reconstructExpression` (`tracktion_MPEStartTrimmer.h`). The palette's selector, controller 102, would be lost, and the note would play another instrument ([instruments.md](design/instruments.md#what-stands-in-the-way)). The fix: restate the last value of the channel's other controllers before the note on. Read in the code, not run
- [ ] A clip's notes of one start come in an order that changes with the clip: `MidiList::sortMidiEventsByTime` (`tracktion_MidiList.h:219-220`) is a `std::sort` on the start alone, which leaves equal starts in another order from 17 events on with GCC's library, and by other rules with Clang's and MSVC's. So which note of a chord is struck first changed when a note was added anywhere in the clip. The fix: `std::stable_sort`, or a comparator on the start, then the key. Until then μZX Instrument puts the notes of one time in the order of their keys (`VoiceManager::startNewMoment`); a clip that plays straight into MIDI to PSG is not put in order
- [ ] Live MIDI comes behind a clip's: `LiveMidiInjectingNode::process` (`tracktion_LiveMidiInjectingNode.cpp:63-87`) copies the block's messages and appends the live ones, which `injectMessage` gave the time 0, and nothing sorts the block. `PluginNode` then hands a plugin its messages in that order. Our MIDI effects put each block in order themselves (`fitToBlock`, `src/plugins/uZX/midi_effects/MidiEffect.h`), so this is for other plugins, and for what is left: a live message stays behind a clip's message of the block's first sample. After a write in playback `EndEditedNotes`' all-notes-off so ends a note of the clip that starts on that sample, which sounds for one frame only. The fix: merge the live messages in before the block's own
- [ ] A live message stamped with a block's whole length never reaches a plugin while the edit plays. `MidiInputDeviceNode::processSection` (`tracktion_MidiInputDeviceNode.cpp:161-169`) counts the times of the messages that came since the last block from the first of them, and limits them to the block's length, not to its last sample. `PluginNode::process` (`tracktion_PluginNode.cpp:243-245`) hands over what is before the end, and drops the rest after the last part. So of two keys that come a block's length or more apart, as when the audio callback is late, the second is lost: a silent key, or one that sounds on. That such a message is lost was measured, with a plugin that stamps one in front of μZX Instrument; how often a keyboard meets it was not. The fix: the last part of a block hands over all that is left (`fitToBlock` puts it on the last sample)
- [ ] With the transport stopped, an automated plugin gets all of a block's MIDI in its first part of 128 samples: `PluginNode::process` (`tracktion_PluginNode.cpp:238-249`) passes everything when the time range is empty. The AY chip then plays all of a block's frames within those samples, early by most of a block. It takes a curve on one of the chip's own parameters, such as **Timers on A/B/C enable**, and a note tried or a keyboard played while stopped. Seen in a test: the same note sounds otherwise with a flat curve on the chip than without one, at blocks of 512, 1024 and 2048. The fix: share the MIDI out among the parts by sample when the range is empty
- [ ] A track's first playback graph loses the live MIDI it has not played when a graph replaces it. `createNodeForAudioTrack` adds a `LiveMidiOutputNode` only if the track has listeners (`tracktion_EditNodeBuilder.cpp:1639`), and the first graph's `LiveMidiInjectingNode` becomes the first one. `LiveMidiOutputNode` changes the node ID under it (`tracktion_LiveMidiOutputNode.cpp:40-50`), so the second graph's injecting node has another ID, finds no node to take the messages from (`tracktion_LiveMidiInjectingNode.cpp:45-55`), and they are gone. Every later graph has the output node, and the ID stays. Seen in a test: in a new edit's first playback, a click on a note let go together with a write to the clip left the tried note sounding. Not checked in the app, where an edit's graph may be built more than once before the first Play. The fix: an ID made of the track's alone

## ChipInstrument plugin

- [ ] UI
  - [ ] MIDI learn to parameters
  - [ ] Labels for parameter groups
  - [ ] PlayRate (tempo sync, 1/4, 1/8., etc, frame sync, 25, 50, 100, 150, 200, 400Hz)
  - [ ] Shape params (tone, noise, env shapes)
  - [ ] Envelope visualization/editing (ADSR, Steps, LFO)
  - [ ] ampVelocity
  - [ ] Snap to envelope period (tune2env)
  - [ ] LFO for noise, shape (pitch and amp are the vibrato and the tremolo)
- [ ] Tests on the instrument's knobs and their groups (the voice, its patch, the plugin's MPE switch and its button are tested)
- [ ] Velocity and pressure sensitivity module (offset, gain, curve with plot)
- [ ] Render MIDI to another track
- [ ] Pitch bend sensitivity (RPN 0) at μZX Instrument: as MPE, one sent on the channels 2 to 16 is not followed, so an MPE controller must bend 48 semitones a note, as a clip's bends are written. Following it needs the instrument to tell a controller's notes from a clip's. No depth is saved with the project
- [ ] A pitch wheel at μZX Instrument reaches held notes only: a note in its release keeps the bend it was let go with. A wheel of a whole channel (channel 1 as MPE, any channel with MPE off) could bend the tails too; a wheel of the channels 2 to 16 as MPE must not, as a clip sends the next note's wheel before its note on
- [ ] Nothing returns a pitch wheel at μZX Instrument to its middle: not controller 121, an all-notes-off, a stop or the MPE button. A wheel that a clip's bent note left on a channel bends what plays there next without a wheel of its own
- [ ] More notes than the chip has channels: the note editor draws a note that waits for a chip channel like one that sounds, and lets two notes of one pitch lie on each other, where they take two chip channels. Draw the waiting notes dimmed, and refuse or join notes of one pitch
- [ ] Of more than three notes struck at one time the lowest wait: μZX Instrument puts them in the order of their keys (`VoiceManager::startNewMoment`), because the engine hands a clip's chord over in an order that a note added elsewhere changes (see the Tracktion fork list). Notes a few samples apart are still ranked by which came first. Another rule is the owner's to choose: the order drawn, or the bass kept
- [ ] A note that starts and ends between two frames of 1/50 s is silent: the instrument has no frame in it. The note editor makes none at 50 frames a second, as its finest step is a frame. A project at a higher frame rate could; not run
- [ ] A held note that has faded to silence still outranks a fading note that is heard. With decay and no sustain, a short note struck over three such notes plays, and its release is cut to silence when its key is let go: the held note that waited takes the chip channel back at level 0. MIDI to PSG asks whether a voice has tone, noise or envelope, never its level (`src/chip/ChipAllocator.cpp:20-22`). Whether a voice at level 0 is asked last among its priority is the owner's to say
- [ ] Polyphonic aftertouch at μZX Instrument is ignored (JUCE reads it on the first channel of its own MPE zone alone), while MIDI to PSG reads it as a note's level
- [ ] MPE's first channel at μZX Instrument beyond its wheel: its pressure, its pedals and its all-notes-off act on the notes of channel 1 alone, where the standard has them act on every note of the zone, and an MPE configuration message is ignored. Why JUCE's own zone is not used is in [midi-ay-pipeline.md](design/midi-ay-pipeline.md#the-wires)
- [ ] Controllers 70 and 102 at the instrument: JUCE's `MPEInstrument` reads 70 as pressure and 102 as its fine part, while the note wire has 70 as the envelope shape and [midi-editor.md](design/midi-editor.md) plans 102 as the palette's selector. Read in the code, not measured
- [ ] Modifiers: Steps, Random, MIDI CC, Keyfollow, Sidechain, and targets beyond pitch and level (ADSR and LFO are built); the design and what is left are in [chip-patch.md](design/chip-patch.md)
- [ ] Keyfollow modifier for pitchBendRange (chord starts out of tune, then goes to tune)

## MIDI to PSG Plugin

- [ ] UI for MIDI to PSG plugin with tuning editor button
- [ ] Sync tuning scale with Edit scales and keys

## PSG Clip / PSG data

- [ ] PSG export of PSG clips and whole projects (Track → Render to PSG covers a track with MIDI to PSG)
- [ ] Route every tempo change through `PsgTiming::setTempoBpmRetimingFrames` — today only `PsgTiming::setFramesPerBeat` / `setBpmSnappedToFrames` (the transport bar's FPB and BPM boxes) rescale `framesPerBeat`; tempo edits from any other path (Tracktion tempo editing, future tempo track/automation) skip preserve-timing compensation

## AY Chip Emulator plugin

- [ ] TAYM export, and timer effects as an instrument voice; what exists is in [timer-fx.md](design/timer-fx.md)
- [ ] TAYM stereo layouts: a chip's stated ABC, ACB or BAC sets the AY panel's Layout over the remembered one (the mirrored CBA, BCA, CAB map to the layout with the same centre channel); only MONO (0) and the Atari ST's mono (7) set Width 0 today, and 0 is also the TAYM default. Later, the Atari ST's shared non-linear DAC as a mixing mode of the chip

## Tuning System

- [ ] Snap notes to envelope periods (round periods to nearest integer divisible by 16)
- [ ] Tuning system store in ValueTree with name and id
- [ ] Add score points for TuningSystem (scale notes and all notes)
- [ ] Show defined notes in the grid
- [ ] Show VT tracker notes range
- [ ] Auto-tune to note (adjust A4 or clock frequency)
- [ ] Custom note tables from Vortex Tracker modules: a `.vt2` can carry its own table (`CustomNoteTable=`, 96 periods, as Bitphase reads it; Vortex loads custom tables in its options). `TuningTable` holds any periods, but an edit stores only a `BuiltinTuningType` name, so a clip's table must be serialised with the edit first; then import sets it as the clip's table instead of detecting one.

## PSG Param Editor

- [ ] Do not capture keyboard in PSG param list component (list focus is off since 2cc7588; recheck)
- [ ] Actual editing of PSG parameters
- [ ] Multiple selection of param points
- [ ] Copy/paste param curves
