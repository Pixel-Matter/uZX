# Track types and several MIDI tracks on one chip

> **Status: design, not implemented.** Nothing of the design is in the code. [What the code has](#what-the-code-has) lists what it would be built on. Work on it starts only after the owner has tried the note editor and MIDI playback himself. Its place after the velocity lane of [midi-editor.md](midi-editor.md#order-of-work) and before the palette is a proposal. The first step is a measurement test, step 1 of [Order of work](#order-of-work). [Decided](#decided) lists what the owner settled. Everything else is a recommendation or a reading of the code, and [Open questions](#open-questions) lists what needs a measurement or his answer.

Which clips a track holds, how several MIDI tracks play one AY chip, and how Track Devices shows every device on a note's way to the chip. It builds on [midi-ay-pipeline.md](midi-ay-pipeline.md), which has the stages and the two wires between them, and on [midi-editor.md](midi-editor.md), which has the clip editor and Track Devices. [module-import.md](module-import.md) needs its result: a module is to open as a MIDI track per AY channel, all on one chip. Code it touches: `src/util/Helpers.*`, `src/controllers/MainCommands.h`, `src/gui/timeline/TrackComponents.*`, `src/gui/devices/`, `src/plugins/uZX/instrument/`, `src/plugins/uZX/midi_effects/`, `src/plugins/uZX/notes_to_psg/`.

## What it is for

- **Clips of different kinds on one track silence each other.** A PSG clip plays as register values for the AY chip. A MIDI clip plays as notes, through μZX Instrument and MIDI to PSG. The devices that play one kind silence the other, and an AY chip plays in place of a track's audio clips: [midi-editor.md](midi-editor.md#decided) has each case as it was measured. Today a track has no type. What it takes follows from its clips and devices, and a user learns the rule when a command refuses.
- **Four MIDI tracks must play one chip.** Today **Add → MIDI Clip** gives each track its own μZX Instrument, MIDI to PSG and AY chip. Four tracks are then four chips with twelve channels, and a chip tune has one chip with three.
- **The devices that make a note's sound are then on two tracks.** The instrument is on the MIDI track. MIDI to PSG and the chip are on the track the MIDI tracks share. Track Devices shows one track, so half of the chain would be out of view while notes are written.

## Decided

Settled by the owner: his statements, and the recommendations he accepted.

- **A PSG clip and a MIDI clip do not live on one track.** They are streams of different kinds and levels, and one track for both makes no sense.
- **Three track types that hold clips**: PSG, MIDI and audio. He finds three simpler and clearer, so nobody gets confused.
- **Several MIDI tracks play one chip.** Four MIDI tracks are mixed down to one chip.
- **The MIDI tracks of a chip are a folder with devices.** Membership is seen by the indent in the track list, and a track has no output selector. This was a recommendation, and he accepted it.
- **Track Devices shows the whole hierarchy** when a MIDI track is selected, left to right. First the MIDI track's devices: its instrument, then its effects, with VST MIDI effects at any place. Then the devices of the parent track, which he calls the parent submix PSG track: MIDI to PSG, the AY chip, and VST filters if there are any.
- **The track a render makes belongs in the chip's group.** A render of the PSG to WAV makes a track, and that track goes into the group too: as a freeze, or as a muted shadow track or a muted clip that updates itself in the background. By analogy, Render to PSG is to give a shadow PSG clip in the track, which shows what all the MIDI clips with their instruments turn into. How either behaves in the group is for later.
- **All of this is written down now and built later**, after he has checked the MIDI editor and MIDI playback himself.

## The track types

| | PSG track | MIDI track | Audio track |
| --- | --- | --- | --- |
| Holds | PSG clips, or MIDI tracks: see [The parent's type](#the-parents-type) | MIDI clips | Audio clips |
| Is made with | An AY chip, then Volume & Pan and Level Meter. With MIDI tracks, MIDI to PSG in front of the chip | μZX Instrument | Volume & Pan and Level Meter |
| The user may add | Audio effects after the chip | MIDI effects on either side of the instrument, chip effects after it | Audio effects |
| Refuses | A MIDI clip, an audio clip | A PSG clip, an audio clip | A PSG clip, a MIDI clip |
| Records | Nothing | A MIDI input | An audio input |
| Is made by | **Add → PSG Track**, **File → Import PSG...**, a dropped tune file, **Track → Render to PSG**, and **Add → MIDI Track** where there is no group to join | **Add → MIDI Track** | **Add → Audio Track**, **File → Import Audio...**, **Track → Render to Audio** |
| In the engine | A `tracktion::AudioTrack` with clips. A `tracktion::FolderTrack` with MIDI tracks | A `tracktion::AudioTrack` inside that folder | A `tracktion::AudioTrack` |

Volume & Pan is Tracktion's `VolumeAndPanPlugin`, which Track Devices hides.

- **A MIDI track is one part of the tune**, such as a lead or a bass. It can play chords. Which voices of all the tracks get the chip's three channels is decided in MIDI to PSG.
- **A MIDI track is one timbre today**, since μZX Instrument has one patch. Once the palette of [midi-editor.md](midi-editor.md#order-of-work) step 3 exists, one instrument is to play a slot per note, and a tune needs few tracks.
- **A track is made with the devices of its type** and never gets devices from a clip command. Today **Add → MIDI Clip** adds what a track lacks.
- **A command that cannot use the selected track** either goes to a new track of the right type, as **File → Import PSG...** does today, or is unavailable. [Adding tracks and clips](#adding-tracks-and-clips) says which.

### How a type is kept and shown

- **Kept as a property on the track's state.** The engine has no track kinds to use for it: `Edit::createTrack` makes a `tracktion::AudioTrack` for every `TRACK` element, and `EngineBehaviour` has a hook for custom clips and none for custom tracks. `PsgTrack` in `src/models/PsgTrack.h` is an unused class that the engine cannot create from a file. The engine keeps and saves what the app puts on a track's state, as it keeps the row height of `TrackViewState`.
- **Derived where the property is missing**, from the track's clips and devices by today's rules. Projects saved before this stage have no property. A track with no property and nothing to derive a type from has no type yet: see [Projects saved before this stage](#projects-saved-before-this-stage).
- **Shown in the track header** as a mark with the type's name, beside the track's name. A track without a type shows no mark. A MIDI track's header is indented under its PSG track.
- **The header's buttons follow the type.** A MIDI track and an audio track have R, M, S and I, and I lists the inputs of the track's kind. A PSG track has M and S, and neither R nor I: nothing records to a PSG clip. Today `TrackHeaderComponent` shows nothing that depends on what a track holds. Every `tracktion::AudioTrack` row has all four buttons, and I lists audio and MIDI inputs alike.
- **Checked wherever a clip reaches a track.** The app puts a clip on a track in five places, all in `src/util/Helpers.cpp`: **Add → MIDI Clip**, **File → Import PSG...**, **File → Import Audio...**, and the results of **Track → Render to Audio** and **Track → Render to PSG**. Recording is the sixth: a track with an input chosen under I and armed with R gets a clip. With types, a MIDI input records on a MIDI track only, and an audio input on an audio track only. Moving and pasting clips do not exist yet. Once built, they check the type.

### Today's rules as types

The rules are the functions under "Which clips and devices share a track" in `src/util/Helpers.cpp`. They were measured in offline playback, and tests hold them.

| Today | Becomes |
| --- | --- |
| A track that `takesPsgClips`: no MIDI to PSG, no instrument, and an AY chip or no audio clip | A PSG track |
| A track with no PSG clip that `playsMidiClips` through MIDI to PSG, or that `ensureMidiDevicesOnTrack` can complete | A MIDI track. Its MIDI to PSG and AY chip are on its PSG track. [Projects saved before this stage](#projects-saved-before-this-stage) has the tracks that keep them |
| A track that `playsMidiClips` through an instrument that is no AY chip, such as Tracktion's Sampler or 4OSC | Open: see [Open questions](#open-questions) |
| A track with audio clips and no AY chip | An audio track |
| An empty track with the default devices, which takes all three kinds until the first command | Does not occur for a new track: every track is made with a type. An older project's empty track is under [Projects saved before this stage](#projects-saved-before-this-stage) |
| `getMidiClipRefusal`: a PSG clip on the track, a chip that would silence audio clips, or no room for the devices | The first two: the track is of another type. The third goes away, since a clip command adds no devices |
| **File → Import Audio...**, which checks nothing and can put an audio clip under a chip | Takes an audio track |
| Track Devices' **+** and **Remove Device**, which check nothing | Follow [Which device may stand where](#which-device-may-stand-where) |

### The parent's type

The owner calls the track that holds the MIDI tracks the parent submix PSG track. Whether it is a PSG track on screen, or a kind of row of its own, is open. Either way it is a folder in the engine.

**One type.** A PSG track is the track that owns a chip. Its registers come from its PSG clips, or from its MIDI tracks through MIDI to PSG.

- Three names on screen, in the Add menu and in every refusal.
- In a project made from this stage on, a chip is always on a PSG track, with its clock, its layout and its scopes. The one-track MIDI chains of older projects keep theirs.
- One name covers two engine classes. A `tracktion::FolderTrack` holds no clips, and a track's class follows from its element in the file. So a PSG track with clips takes no MIDI tracks, and a PSG track with MIDI tracks takes no clips. [Adding tracks and clips](#adding-tracks-and-clips) has what an empty one takes.
- The shadow PSG clip of [Later, not in this stage](#later-not-in-this-stage) joins the two forms: a PSG track with MIDI tracks then shows its registers as a PSG clip.

**A type of its own.** A PSG track plays PSG clips only. The parent is a group, a kind of row that holds MIDI tracks and a chip.

- The types that hold clips stay three, since a group holds none. On screen there is a fourth kind of row, with a fourth name in the Add menu and in every refusal.
- Each kind is one engine class, and no kind has two forms.
- It takes nothing more in the plugins or the engine. Once the shadow PSG clip exists, the group holds PSG data as well, and the two kinds differ only in where their registers come from.

**Recommended: one type.** The owner called the parent a PSG track twice: when he asked whether a group is a PSG track with MIDI tracks tied to it, and in his statement on Track Devices. The shadow PSG clip he plans lies in a track, and under one type that track is the PSG track itself. A user learns the two forms as one rule: a PSG track plays clips or MIDI tracks. The rest of this document says "PSG track" for the parent. For the owner to confirm.

## Several MIDI tracks, one chip

**A group** is a PSG track with the MIDI tracks nested in it. The PSG track has no clips and holds the devices the MIDI tracks share.

```
MIDI track  Lead    clips ─► MIDI effects ─► μZX Instrument ─► effects ──────┐
MIDI track  Bass    clips ─────────────────► μZX Instrument ─────────────────┤  the chip notes of
MIDI track  Arp     clips ─► MIDI effects ─► μZX Instrument ─────────────────┤  every track, summed
MIDI track  Drums   clips ─────────────────► μZX Instrument ─────────────────┤  by the engine
                    ┌────────────────────────────────────────────────────────┘
                    ▼
PSG track   Chip 1  MIDI to PSG ═══════► AY chip ─────► audio effects ─► Level Meter
no clips            voices to A, B, C    registers      filters
                    priority, tuning     to audio
```

MIDI to PSG is the chip mixer of [midi-ay-pipeline.md](midi-ay-pipeline.md#the-chip-mixer). Below it is called the mixer.

In the track list the group is read by its indent:

```
┌────────────────┬──────────────────────────────────────────────┐
│ PSG   Chip 1   │                                              │  the chip's track: no clips
│ M S            │                                              │
├────────────────┼──────────────────────────────────────────────┤
│   MIDI  Lead   │▒ Verse ▒▒▒▒▒▒▒▒▒▒▒▒▒▒│▒ Chorus ▒▒▒▒▒▒▒▒▒▒▒▒▒▒│  its MIDI tracks, indented
│   R M S I      │ ▬▬ ▬  ▬▬▬   ▬        │ ▬ ▬▬▬  ▬▬   ▬▬▬       │
├────────────────┼──────────────────────────────────────────────┤
│   MIDI  Bass   │▒ Bass ▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒│
│   R M S I      │ ▬▬▬▬▬    ▬▬▬▬▬    ▬▬▬▬▬    ▬▬▬▬▬             │
├────────────────┼──────────────────────────────────────────────┤
│ PSG   Intro    │▒ Intro ▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒               │  a PSG track that plays a clip
│ M S            │                                              │
├────────────────┼──────────────────────────────────────────────┤
│ Audio Vocal    │▒ Vocal ▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒   │  an audio track
│ R M S I        │                                              │
└────────────────┴──────────────────────────────────────────────┘
```

**Grouping in Tracktion.** The engine has one kind of track that holds other tracks, the folder track. A folder whose only device is a VCA groups tracks in the list and offsets their faders, and each track still plays by itself. A folder that holds any other device is a **submix**: the engine sums its tracks and plays the sum through the folder's devices. The group is a submix. The engine's other way to join tracks is a track's output set to another track. That is the output selector the owner turned down, and it is what [module-import.md](module-import.md#target-shape) draws.

### What Tracktion gives

All of this is read in the engine's source. No app code or test uses a folder track yet.

- **Summing.** For a submix, `createNodeForSubmixTrack` in `tracktion_EditNodeBuilder.cpp` builds each nested `tracktion::AudioTrack` whole: its clips, its live and guide-note input, its devices, its mute. It sums the tracks' audio and MIDI in one `SummingNode` and runs the folder's devices on the sum.
- **Timing.** A summed message keeps its time. Tracks with less latency are delayed to match the others.
- **Mute and solo.** A muted folder mutes its tracks. A soloed track keeps its folder audible, and a soloed folder keeps its tracks audible. A muted track, or one silenced by another's solo, sends no MIDI on.
- **Editing.** Inserting, moving and deleting tracks are undoable. Deleting the folder deletes its tracks in one undo step.
- **Input.** A nested track takes a MIDI input and a recording as any track does, and what it receives reaches the folder's devices through its own.
- **Rendering.** A render of the folder alone includes its tracks, through the folder's devices. A nested track rendered alone goes without the folder's devices.

What a folder lacks, also read:

- It holds no clips, takes no live or guide-note MIDI itself, and cannot be frozen.
- It is a submix only while it holds a device other than a VCA or a Text plugin. Nothing stores that. The PSG track's Volume & Pan keeps it one, and Track Devices offers no way to remove Volume & Pan.
- **It is played only while one of its tracks is.** The engine builds a nested track only if it has a clip or a live input, and builds nothing for a submix with nothing to sum. A track without clips is not played today either. So until a group's first clip its chip does not run, its scopes stand still and a guide note is not taken. Not measured.
- Its output is the output of its first nested track.
- **Made device by device, it shows a message.** `Edit::insertNewFolderTrack` inserts the default devices one at a time, and `FolderTrack::willAcceptPlugin` shows the engine's "Converted to submix track" as the first goes in. [Adding tracks and clips](#adding-tracks-and-clips) has how a group is made without it.

What has to be built on this is the list of [Order of work](#order-of-work). The sections below take its parts in turn.

### Instruments that share a mixer

This part does not work today, and it is measured first.

- Every μZX Instrument sends its voices on MIDI channels 2 to 16, and every instance starts at channel 2. The mixer tells voices apart by channel and key, and keeps the pitch wheel, the level and the controllers per channel. [The wires](midi-ay-pipeline.md#the-wires) has the note wire in full. A message carries no mark of its sender.
- So in a summed stream the first notes of two tracks share channel 2. One track's wheel bends the other's note, its pressure sets the level of both, and the reset at its voice's start resets the other's controllers. Two tracks that play the same key on the same channel are one voice. Read; not measured.

| Option | Changes | Limit |
| --- | --- | --- |
| **A mark of the sender, and new channels in front of the decoder.** Each instrument writes an id of its own into `tracktion::MidiMessageWithSource::mpeSourceID` of what it sends. A stage in front of `NoteDecoder` moves each pair of sender and channel onto a free channel | `NoteEncoder` writes the id. One small stage, which every reader of the note wire puts in front of its decoder. `NoteDecoder`, `NoteFrame` and `ChipAllocator` do not change | Fifteen voices at once in a group, release tails included. One more is dropped |
| The sender as a field of a voice | The same id, and a sender field through `NoteVoice`, `NoteFrame`, `NoteDecoder` and `ChipAllocator` in `src/chip/` | A frame holds sixteen voices and drops by arrival |
| A channel range per track | `NoteEncoder` takes its range, as refactoring step 3 of [module-import.md](module-import.md#order-of-work) has it. Something gives out ranges as tracks join and leave, and they are stored | Fifteen channels to share: three voices each for four tracks, one each for eight to fifteen, and no room for a sixteenth |
| A mixer per track, and a merge of PSG streams | A new merging device and a wider PSG wire | Four tracks. No stage can then choose the three best voices |

**Recommended: the mark of the sender, with new channels in front of the decoder.** It is the smallest change, and it leaves the decoder, the allocator and later chip effects alone. Tracks join and leave with no ranges to give out and nothing to store. The mixer has to keep streams apart and never has to know which track a voice is from, because priority and pan already travel with each voice.

The stage does two things for every reader of the note wire. It moves each sender's channels to free ones. It also orders the messages of one time: note offs, then resets, then the rest, with the senders in the order of their ids.

The option depends on the engine carrying a device's id from a nested track to the folder's devices. That is read for every node on the way: `PluginNode`, Volume & Pan, the Level Meter's node, `TrackMutingNode` and `SummingNode`. It is not measured. If step 1 of [Order of work](#order-of-work) shows the id does not arrive, the channel range per track is the fallback.

- **The id is the app's own**, made from the instrument's item id in the edit. It is then the same in playback, in a render and after a reload. It lies in a range apart from 0 and from the engine's ids, which count up from 1.
- **The engine's ids name no track.** A clip's node gets a new one each time the graph is rebuilt, and a guide note carries 0. `createUniqueMPESourceID` counts per translation unit, by reading, so two of the engine's ids can be equal. The mixer never looks a track up by an id.
- **A hosted external plugin after the instrument** replaces every id with its own, and is then the sender for its track. No external format is built into the app today.

Two more things break in a summed stream, whichever option is taken. Both are read and not measured.

**The order inside one time.** `SummingNode` sorts the merged messages by time with `std::sort`, which puts note offs first and keeps no other order. The note wire needs one: a voice starts with a reset of its channel's controllers, and its controllers and wheel follow. The stage in front of the decoder gives it, as said above. `NotesToPsgMapper` already reads all the messages of one time before it renders.

**All notes off is one flag for a whole buffer.** `tracktion::MidiMessageArray::isAllNotesOff` has no channel and no sender, and the sum passes it on if any track raised it. `NotesToPsgMapper` forgets every note on the flag, and `NoteEncoder` sends only changes, so a sounding note is not sent again. Two things raise the flag:

- **A mute.** In the block a track is muted, or silenced by another's solo, each `PluginNode` of that track raises the flag for its plugin. So muting one track would silence the sounding notes of all the others until their next note on.
- **A playhead jump**, such as a locate or a loop's return. Every `PluginNode` raises the flag then, the PSG track's among them. Every instrument ends its voices and the shared mixer resets, for all tracks at once, as one track does today. Nothing changes here.

The answer for the mute:

- The encoder ends its voices with note offs in the block the flag arrives. Today an instrument ends them at its next frame, which can come in a block the mute has already cleared.
- The flag stays on its track: the encoder turns it into those note offs and does not pass it on. On one track nothing is heard of that change, by reading: the node of each later device raises the flag for its own plugin.
- This holds while the last device with a `PluginNode` on a MIDI track is one of μZX's own. The node of an engine device or of a hosted plugin raises the flag again for a track just muted. With such a device after the instrument, a mute of that track still resets the shared mixer.
- A bypassed μZX Instrument passes its clip's notes and the flag straight to the shared mixer. It is the case of a MIDI track without an instrument, under [Open questions](#open-questions).
- If the flag cannot be kept on the track, the fallback is a mixer that keeps its notes on the flag and lets them end by their note offs.

### Priority and pan of a track

The note wire already carries both per voice: controller 86 is a voice's priority, and controller 10 its pan. `ChipAllocator` already ranks by priority, gives a voice with a pan the chip channel that sounds nearest to it, and gives a waiting voice a channel when one frees. See [The chip mixer](midi-ay-pipeline.md#the-chip-mixer). Nothing in the mixer changes.

What is missing is a value per track. Today μZX Instrument gives every note it is played as MPE one priority, 64, until controller 86 sets another. With MPE off, and for a clip that plays straight into MIDI to PSG, a voice's priority is the number of its MIDI channel. So the notes of every track rank alike. A pan is each layer's of an instrument, not the track's.

- **μZX Instrument gets a priority and a pan.** It gives them to every voice it sends, unless a controller on the note's channel set another. They are the track's: one instrument, one track. [module-import.md](module-import.md#order-of-work) already asks for a priority on the instrument.
- **A pan is left, centre or right.** The chip's **Layout** says which of A, B and C sounds there. The instrument's panel reads the Layout of its PSG track's chip and names the chip channel beside each pan. What the instrument sends stays a pan, so it stays in the note domain. Two tracks on one pan: the better voice plays and the other is silent.
- **The default priority follows the track's position in its group**, the upper track higher, one step a track. The instrument derives it while the user has set none, and nothing is stored for it. So the defaults of a group never tie, and a track added between two needs no renumbering. A priority the user set is stored and sent as it is. On a track outside a group every note played as MPE keeps the one priority it has today, and the newer note wins.
- **Two tracks with one priority tie.** A tie goes to the later voice in the frame, which is the newer note. For notes of two tracks that start at one time, that is the order of the sum, which is not fixed and may differ between playback and a render. The stage in front of the decoder passes the senders of one time in the order of their ids, so such a tie has the same winner every time. Which track wins is fixed and means nothing to the user: tracks that must not tie get different priorities. Not measured.
- **The chip's A, B and C switches and scopes show chip channels.** With tracks that have no pan, channel A is whichever voice won it.

### Adding tracks and clips

| Command | Does |
| --- | --- |
| **Add → MIDI Track** | With a PSG track that holds MIDI tracks or is empty, one of its MIDI tracks, or a clip on one selected: a new MIDI track in that group, after the selected track, or last in the group when the PSG track is selected. Otherwise: a new PSG track with MIDI to PSG and an AY chip, and one MIDI track in it. The new MIDI track is selected. One undo step either way |
| **Add → PSG Track** | A new PSG track with an AY chip, for PSG clips |
| **Add → Audio Track** | A new audio track, which now refuses PSG and MIDI clips |
| **Add → MIDI Clip** | On a MIDI track, or with a clip on one selected: the clip, as [midi-editor.md](midi-editor.md#decided) has it. No device is added. Unavailable on any other selection |
| **File → Import PSG...** | One file goes on the selected PSG track if that holds no MIDI tracks, else on a new PSG track. Several files and dropped files go on new PSG tracks, as today |
| **File → Import Audio...** | The selected audio track, else a new audio track |
| `Delete` on a PSG track | Deletes its MIDI tracks with it, in one undo step |
| `Delete` on a MIDI track | Deletes the track. The last one of a group leaves its PSG track, empty |

- **Repeating Add → MIDI Track fills one group.** The command selects the new MIDI track, as **Add → Audio Track** selects its track today, so the next use adds to the same group. Four uses in a row give the owner's four tracks on one chip.
- **With another track or nothing selected it makes a new group**, with a chip of its own, also when a group exists. A project may hold several groups, one per chip, as a Turbo Sound tune needs.
- **A selected clip counts as its track** in every command of the table. Today the imports read the first selected object, and with a clip selected a one-file import makes a new track.
- **A PSG or audio track made while a nested track is selected** goes after the whole group, at the top level. Every track the app makes today goes to the top level through `Helpers::addAudioTrackAfter`. Next to a nested track that function would put the new track at the top of the list, by reading.
- **A group is made whole.** The command builds one `FOLDERTRACK` state that already holds its devices and its first `TRACK` with a μZX Instrument, and adds it with `Edit::insertTrack (juce::ValueTree, parent, preceding, ...)`. That is one undoable change, and no device goes through `FolderTrack::willAcceptPlugin`, so the engine's message is not shown. A later MIDI track is made with `Edit::insertNewAudioTrack (..., false)`, which leaves out the default devices. Read, not tried.
- **A new project in Studio** starts with one PSG track that holds one MIDI track, so **Add → MIDI Clip** works at once. Its chip runs from its first clip. Today the engine gives a new edit one typeless track, and `BaseController::setEdit` makes sure of one at every open through `Edit::ensureNumberOfAudioTracks (1)`. Studio's new project gets the group in place of that track, and the call goes: an opened project keeps the tracks it has. With the call, a project whose only track is an empty PSG track of the folder form would get a typeless track at its next open.
- **Deleting the last MIDI track leaves its PSG track**, with its chip and its settings. Recommended over deleting the PSG track with it, which would delete a chip the user did not select, and over refusing the deletion.
- **An empty PSG track takes clips or MIDI tracks.** It has two forms in the engine: a `TRACK` after **Add → PSG Track**, and a `FOLDERTRACK` after its last MIDI track was deleted. Neither can hold what the other holds. Recommended: a command that needs the other form replaces an empty PSG track with it, in the command's undo step, and keeps its name, its chip and its audio effects. The cheaper answer leaves the forms alone and sends the command to a new track. The two empty forms then look the same in the header and take different things. Under a type of its own for the parent the question does not arise.
- **A MIDI track cannot be dragged into or out of a group.** No track can be moved at all yet: "Moving tracks around" is open in [TODO.md](../TODO.md).

### Mute, solo and volume

- **Mute** of a MIDI track is the engine's. Once the instruments keep the flag on their track, at step 3, its notes leave the mixer and waiting voices of other tracks take the chip channels they held. The chip's own A, B and C switches silence a chip channel whatever plays on it.
- **Solo** of a MIDI track silences every other track, the other MIDI tracks of its group among them. Its PSG track stays audible, so the soloed track still reaches the chip. The chip's channel solo solos the chip's track, as today: on a PSG track with MIDI tracks that keeps all of them audible.
- **Mute and solo are not undoable**, for any track, as today.
- **Volume.** A MIDI track has no audio, so it has no fader. Its loudness is the **Level** of its μZX Instrument, 0 to 100 %, read when a note starts. The chip plays it in its sixteen volume steps, and it has no effect on a voice whose envelope is on. The fader and the meter of the whole chip are the PSG track's Volume & Pan and Level Meter, after the chip.
- **A MIDI track is made without Volume & Pan and Level Meter.** By reading, Volume & Pan changes audio only unless its MIDI option is on, which scales note velocities. As an engine device after the instrument it would also raise the all-notes-off flag again: see [Instruments that share a mixer](#instruments-that-share-a-mixer). A Level Meter there would show note starts and nothing else. Not tried.

### Audition

`NoteAudition`, which [midi-editor.md](midi-editor.md) plans, plays a clicked note with `tracktion::AudioTrack::playGuideNote` on the MIDI track. By reading, on a MIDI track that has at least one clip the note enters in front of the track's devices, passes its instrument, and reaches the PSG track's devices through the sum. So a note clicked in an open clip sounds on the group's chip with no work here. Not tried.

- A track without clips takes no guide note, in a group as on one track today.
- A note on a muted track, or on one silenced by another's solo, is cleared at that track's mute and does not sound.
- Whether a guide note sounds with the transport stopped is an open question of [midi-editor.md](midi-editor.md#open-questions), for a group as for one track.

## Track Devices over the hierarchy

Track Devices is to follow the work as [midi-editor.md](midi-editor.md) has it: the selected track, else the selected clip's track, else the track of the selected notes. Today it follows the first two. What changes here is what it shows for a MIDI track.

```
┌ Track Devices ───────────────────────────────────────────────────────────────────────────────────────┐
│  Lead                                        ┃  Chip 1                                               │
│ + ┌────────┐ + ┌────────────┐ + ┌────────┐ + ┃  ┌────────────┐ ┌─────────┐ + ┌────────┐ + ┌───────┐  │
│   │ MIDI   │   │ μZX        │   │ MIDI   │   ┃  │ MIDI       │ │ AY chip │   │ Filter │   │ Level │  │
│   │ effect │   │ Instrument │   │ effect │   ┃  │ to PSG     │ │         │   │        │   │ Meter │  │
│   └────────┘   └────────────┘   └────────┘   ┃  └────────────┘ └─────────┘   └────────┘   └───────┘  │
└──────────────────────────────────────────────────────────────────────────────────────────────────────┘
    the MIDI track's devices: its instrument      the devices of its PSG track:
    with effects on either side of it             chip notes in, registers to the chip, audio out
```

| Selected | The strip shows |
| --- | --- |
| A MIDI track in a group, a clip on it, or its notes | The track's devices in their order, a boundary, then the devices of its PSG track in their order |
| A PSG track with MIDI tracks | Its own devices: MIDI to PSG, the AY chip, audio effects, Level Meter. The panel does this today for any track it is given |
| A PSG track with clips | Its own devices: the AY chip, audio effects, Level Meter, as today |
| An audio track | Its own devices, as today |
| A MIDI track of an older project with its own MIDI to PSG and chip | Its own devices as one list, as today |

- **The boundary** is a narrow item between the two lists. It names the PSG track.
- **Each + belongs to one list.** Left of the boundary it adds to the MIDI track's devices, right of it to the PSG track's. A place where nothing may stand has no **+**.
- **Both sides can be edited** while a MIDI track is selected: knobs, **+**, **Remove Device**. The instrument and the chip are then worked on with the notes in view, which is what the strip is for.
- **A change in either list rebuilds the strip.** The panel listens to one track's state today, so it would miss a device added to the PSG track.
- **Volume & Pan stays hidden**, in each list. A list holds at most sixteen devices, the engine's limit per track, so each side has its own sixteen.

### Which device may stand where

What a place carries decides what may stand there. The three stretches of the chain are those of [midi-ay-pipeline.md](midi-ay-pipeline.md#the-wires), now over two tracks.

| Place | Carries | May stand there | Refused |
| --- | --- | --- | --- |
| MIDI track, before μZX Instrument | Notes: performance MIDI | MIDI effects: today Tracktion's MIDI Modifier and MIDI Patch Bay, and VST MIDI effects once a plugin format is hosted | An AY chip, MIDI to PSG, another instrument, audio effects |
| MIDI track, after μZX Instrument | Chip notes of that track | Chip effects, of which none exist yet. MIDI effects, the same as before the instrument, at the user's risk: the effect has to pass the chip notes whole. See the bullets below. Open for the owner | An AY chip, MIDI to PSG, another instrument, audio effects |
| PSG track, before MIDI to PSG | Chip notes of every track | Nothing in this stage | Everything |
| PSG track, in front of the AY chip: after MIDI to PSG, or after the track's clips | The PSG wire | Nothing | Everything |
| PSG track, after the AY chip | Audio | Audio effects: Tracktion's 4-Band Equaliser, Low/High-Pass Filter, Compressor/Limiter, Reverb, Delay, Chorus, Phaser, Pitch Shifter and Patch Bay, μZX's Scope, and VST audio effects once hosted | Instruments, MIDI effects |
| Audio track | Audio | The same audio effects | An AY chip, MIDI to PSG, instruments, MIDI effects |
| A MIDI track outside a group, with an older project's chain | All three stretches on one list | What each stretch takes, in the same order: MIDI effects around the instrument, audio effects after the chip | What each stretch refuses. Its MIDI to PSG and chip can be removed, as today |

- **The + menu offers what may stand at its place.** It has no filter today: `PluginTreeGroup` lists every plugin at every place.
- **The rest of today's menu.** μZX MIDI Logger, which only debug builds list, may stand wherever MIDI passes, the two places of a PSG track that refuse everything else included. Plugin racks are not offered on a MIDI track or a PSG track in this stage: a rack can hold any plugin, and the rules here do not see inside it. Sampler and 4OSC are the open question of an instrument that is no chip instrument.
- **The devices a group needs cannot be removed**: MIDI to PSG and the AY chip of a PSG track with MIDI tracks. Without MIDI to PSG the tracks' chip notes reach the chip as register and timer writes, by reading.
- **VST effects.** No external plugin format is built into any of the apps: `src/CMakeLists.txt` turns AU, VST3 and LADSPA hosting off. Turning one on is a build decision of its own, outside this stage. The places above allow for it, and an unknown plugin already gets a generic box in the strip.
- **A VST filter after the chip** is an ordinary audio effect and needs nothing.
- **A MIDI effect before the instrument** is safe by reading: the instrument plays whatever notes arrive.
- **A MIDI effect after the instrument** receives chip notes: one voice per channel, its level as channel pressure whenever it changes, its pitch on the channel's wheel, a controller reset at each voice's start. An effect that drops or changes any of this breaks levels, timbre or pitch. So the owner's "at any place" holds before the instrument for every effect, and after it for an effect that passes the stream whole. By reading:
    - MIDI Modifier shifts the keys of the chip notes and passes the rest, so it transposes the track.
    - MIDI Patch Bay moves or blocks channels. Two voices moved onto one channel become one.
    - `tracktion::ExternalPlugin` passes on only what the hosted plugin puts out. Each plugin has to be tried.
    - The node of any of them raises the all-notes-off flag again for a track just muted, so a mute of that track resets the shared mixer: see [Instruments that share a mixer](#instruments-that-share-a-mixer).
- **In this stage the + after the instrument offers Tracktion's two MIDI effects.** Chip effects and VST MIDI effects join them when they exist.
- **A VST audio effect on a MIDI track or before the chip** would remove the notes: by reading, a hosted VST3 effect passes no MIDI on. It is refused there.

## Later, not in this stage

Notes become registers in μZX Instrument and the mixer, and registers become audio in the AY chip. Each of the two can be kept: the registers as a PSG clip, the audio as a WAV.

```
notes ──► μZX Instrument, MIDI to PSG ──► registers ──► AY chip ──► audio
MIDI clips on                             the shadow PSG clip       the WAV render
the MIDI tracks                           of the PSG track          of the PSG track
```

Both are the result of all the MIDI tracks together, so both belong to the PSG track, where the owner wants the WAV. Its row has no clips of its own and is the place for them. This stage builds neither. The points below show that neither is blocked.

- **The registers can already be taken.** `NotesToPsgPlugin::setRecorder` gives a `PsgRecorder` everything the mixer writes. On a PSG track that would be the registers of all its MIDI tracks, which nobody has run. **Track → Render to PSG** uses it for one track today.
- **Where a result lives.** A folder holds no clips. A result is either drawn in the PSG track's row from a render, or lies on a nested track of its own. A nested track is summed into the PSG track's devices like the others: MIDI to PSG silences a PSG clip there, and the AY chip plays in place of a WAV. So a nested result is muted and for looking at, until the next point is built.
- **Playing a result in place of the tracks** is the freeze. The rendered PSG plays if MIDI to PSG is bypassed and the MIDI tracks are muted. The rendered WAV plays if the chip is bypassed as well, and the WAV must then be taken at the chip's output, before the PSG track's audio effects.
- **The engine's freeze does not do it.** A folder cannot be frozen. A nested track can be frozen alone, and that does not help: the freeze renders the track without the folder's devices. It gives silence in place of the notes, or the engine's "has nothing to freeze". Not tried. The app does not use the engine's freeze today.
- **Updating in the background.** Every render in the engine stops the edit's playback while it runs. The engine's own pattern is a clip that plays a background render of a second copy of an edit (`tracktion::EditClip`, with the hooks of `tracktion::AudioClipBase`), for audio only. For the shadow PSG the app builds the update itself.

One more remark of the owner's is for later and apart from the renders. The colour by track number, which clips carry in their headers today (`getTrackColour`), may move to the track and show in its lane's background, with clips taking it from their track. It is tentative: neither decided nor scheduled.

## What the code has

"Read" is read in the source and never run for this purpose. "Not measured" marks what the design depends on and nobody has run.

| Need | Today | Established |
| --- | --- | --- |
| A track's type | None. `takesPsgClips`, `playsMidiClips`, `getMidiClipRefusal` and `ensureMidiDevicesOnTrack` in `src/util/Helpers.cpp` decide from a track's own clips and devices | Measured in offline playback, held by tests |
| Track classes | Every content track is a `tracktion::AudioTrack`, made by `Helpers::addAudioTrackAfter` at the top level or by `Edit::ensureNumberOfAudioTracks` in `BaseController::setEdit`. The app's sources name no folder track | Read |
| A clip reaching a track | Five places in `Helpers.cpp`, and recording through the R and I buttons. `importAudioAsClip` checks no rule | Read |
| A folder with devices | `tracktion::FolderTrack`: devices and tracks, no clips. `isSubmixFolder` is derived from its devices. `Edit::insertNewFolderTrack` gives a submix Volume & Pan and Level Meter, one at a time. `Edit::insertTrack` adds a prepared state in one change | Read |
| Several tracks summed into shared devices | `createNodeForSubmixTrack`, `SummingNode`. That a group makes sound at all, with nested tracks that have no audio of their own, is not run | Read; not measured |
| MIDI at the sum | Merged with times kept, sorted by `std::sort`, the all-notes-off flag passed on if any track raised it | Read; not measured |
| A sender's mark on a message | `tracktion::MidiMessageWithSource::mpeSourceID`, the only tag a message has. The app's plugins write 0 and read none | Read. That it arrives at the folder's devices: not measured |
| Seeing a message's id or the flag | Nothing. `MidiLoggerEffect` prints a message's channel, time and description | Read |
| An instrument's stream | `NoteEncoder`: channels 2 to 16, from channel 2 in every instance, fifteen voices | Read |
| The mixer's voices | `NoteDecoder`, `NoteFrame`, `ChipAllocator`: a voice is a channel and a key. A frame holds sixteen | Read |
| Priority and pan | Controllers 86 and 10 on the note wire. `ChipAllocator` ranks, places and gives a channel back. μZX Instrument has a pan for each layer, and no parameter for the priority | Read; the allocator's tests hold it |
| The mixer's chip | `findChipAfter` in `NotesToPsgPlugin.cpp`: the first AY chip after it in its own list. On a folder that holds both, it finds the chip | Read; not measured |
| Several streams into one mixer | `MultitrackMidiPreview` in the Tuning window: one track, four clips on MIDI channels 1 to 4, no instrument | In use |
| Mute and solo of nested tracks | `AudioTrack::isMuted`, `AudioTrack::isSolo`, `FolderTrack::isSolo`, `TrackMutingNode`. A track's mute raises the all-notes-off flag at every `PluginNode` of the track, and a playhead jump at every `PluginNode` | Read; not measured |
| A guide note | `AudioTrack::playGuideNote`, taken by the track's `LiveMidiInjectingNode` in front of its devices, which a track has only with a clip. The app does not use it yet | Read; not tried |
| Code that looks for a chip on its own track | `getTrackChipClock` and `TrackPitchAxis`, the Viz footer of `TrackRowComponent`, `AYPluginUI::trackHasTimers`, `findMixerOnSelectedTrack`, and the rules above. `AYChipPlugin::toggleSolo` solos the chip's own track | Read |
| The track list | `TracksContainerComponent::buildTracks`: a flat row for every track of `getAllTracks`, a folder included. `TrackHeaderComponent`: a name and I, R, M, S. On a row that is no `AudioTrack` it hides R, M and S, and I does nothing. No type mark, no indent, one selected track, no moving of tracks. `Delete` calls `Edit::deleteTrack` | Read. A folder's row has never been shown |
| Track Devices | `TrackDevicesPanel`: one track, one state it listens to, **+** slots that hold an index into that track's list. It takes any `tracktion::Track`. It is also the footer of every row in the Player, where it cannot be edited | Read |
| The **+** menu | `PluginTreeGroup`: the μZX plugins, Tracktion's built-in ones, racks, and an empty list of external plugins. No filter by place | Read |
| Rendering | `renderSelectedTrackToPsgTrack` and `renderSelectedTracksToAudioTrack` take the selected `AudioTrack` and look for MIDI to PSG on it. Their helpers are typed to `AudioTrack` | Read |
| Reading the selection | Two ways: `Helpers::getTrackOfSelection` for **Add → MIDI Clip** and Track Devices, the first selected object for the imports and renders. With a clip selected the renders find no track | Read |
| Viz mode, video and the Player | A track without clips has no row in Viz mode, and a row's scopes come from the chip on its own track. A group would show its MIDI rows without scopes and no row for its chip. The Player opens `.uzx` projects and shows each row's devices in its footer | Read |
| The file format | `EditFileOps::editFormatVersion` is 4. `convertOlderEditFormat` already visits nested tracks. That today's build loads, lists, plays and saves a project with a folder: not run | Read; not measured |

## Projects saved before this stage

A project made with today's **Add → MIDI Clip** has MIDI tracks that carry their own μZX Instrument, MIDI to PSG and AY chip.

- **They keep playing as they are, and nothing converts them.** Such a track has no type property, so its type is derived: a MIDI track. It stands outside any group and shows its whole chain in Track Devices as one list. This matches today's rule that a track with MIDI to PSG keeps its devices as the user's own chain.
- **Such a track may have no instrument.** `tests/fixtures/MPE chord.uzx` has a track with MIDI to PSG and a chip whose clips write the note wire themselves.
- **No command makes a new one.** **Add → MIDI Track** always makes a track in a group.
- **An empty track of an older project** has no clips and no chip to derive a type from, and shows no mark. It becomes a PSG track or an audio track with the first file imported to it. It cannot become a MIDI track, since no clip command adds devices. **Add → MIDI Clip** is unavailable there, as on any track that is no MIDI track, and **Add → MIDI Track** makes one.
- A command that moves such a track's MIDI to PSG and chip to a new PSG track, and nests the track in it, is one undo step. It is built when someone needs it.

**The format version.** By the rule in [AGENTS.md](../../AGENTS.md#edit-file-format-version) the version is bumped in the commit of a change an older app would misread, and left alone for an addition an older app can safely ignore.

- A folder track with nested tracks is the engine's own format. By reading, an older app loads it, plays it through the engine's submix and saves it back whole. A type property is kept by an app that does not know it.
- An older app has instruments that do not mark their messages and a mixer that tells voices apart by channel alone. If step 1 confirms the collision, a group of two or more MIDI tracks sounds wrong there. Its commands would also break the group: its **Add → MIDI Clip** puts a second MIDI to PSG and chip on a nested track.
- **Recommended: bump the version in the commit where a command first makes a group**, step 6 of [Order of work](#order-of-work). An older app would misread such a project. Every project saved after that, by Studio or the Player, then needs the new version, and the CHANGELOG says so.
- **Step 4 raises the question earlier.** An older app ignores an instrument's priority and pan. Wherever more voices sound than the chip has channels, it plays other voices, on other chip channels. By the rule that is a misreading, so a bump at step 4 is likely, and the owner says whether it is one. If it is, the version is bumped at step 4 and again at step 6, each in the commit of its change, as the rule asks.
- Nothing is converted on load. A regression test loads a version 4 project with a one-track MIDI chain and compares the registers it plays. It needs a new fixture: a version 4 project as **Add → MIDI Clip** leaves it, with μZX Instrument, MIDI to PSG and the chip on one track. `MPE chord.uzx` has no instrument and no `uzxFormatVersion`.

## Order of work

Refactor first, then change behaviour. Each behaviour step updates [studio-guide.md](../studio-guide.md) and `CHANGELOG.md` in its own commit, as `AGENTS.md` asks.

1. **Measure four tracks into one chip.** A test builds a submix folder with MIDI to PSG and an AY chip, and four nested tracks with a μZX Instrument and a MIDI clip each. It renders the folder offline with a `PsgRecorder` on the mixer. `makeTrackRenderParameters` takes an `AudioTrack` until step 2, so the test makes its own `Renderer::Parameters`: the folder's bit in `tracksToDo`, and the length from its tracks. Two MIDI effects are written for the test, since no device writes an id today and nothing shows one. The first stands on a nested track and stamps what it passes with an id. The second is the folder's first device and records each message's time, channel and `mpeSourceID`, and each buffer's `isAllNotesOff`. The test establishes:
    - that the tracks' MIDI arrives summed at the folder's first device, and that the group makes sound;
    - which notes another track bends, levels or cuts today;
    - whether an id written on a nested track arrives unchanged;
    - the order of the messages of one time after the sum;
    - that today's build loads, plays and saves a project with a folder and nested tracks.

    Three checks need the app or the live graph, and are made by hand unless a test can drive them: that a folder's row is listed, mute and solo of one track in the middle of a note, and a guide note on a nested track. This step is the first assumption of [module-import.md](module-import.md#order-of-work) in its folder form, and it settles the option in [Instruments that share a mixer](#instruments-that-share-a-mixer). A user sees nothing.
2. **Refactoring.** No part changes what a user sees or hears. Each is its own commit with the tests passing.
    - One function gives the track that holds a track's chip and mixer: the track itself today. `getTrackChipClock`, `TrackPitchAxis`, the Viz footer, `AYPluginUI::trackHasTimers` and `findMixerOnSelectedTrack` ask it.
    - One function gives a track's type from its clips and devices. The rules in `Helpers.cpp` and their callers ask it.
    - `Helpers::addAudioTrackAfter` takes the parent to insert under, and puts a track after a nested one in the right place.
    - The render helpers take any track, and the length of a folder from its tracks.
    - `TrackDevicesPanel` is built from a list of segments, each a track with its devices and its own listener, and a **+** holds its segment's track with its index. Today's strip is one segment, in Studio's panel and in the Player's row footers.
3. **Instruments that share a mixer**, in the plugins. Each instrument marks what it sends. The stage in front of the decoder keeps senders apart and orders the messages of one time. The encoder ends its voices at once on all notes off and keeps the flag on its track. A user sees nothing, and step 1's test now finds each track's notes as that track alone plays them.
4. **Priority and pan of a track.** μZX Instrument gets the two values and their controls. A user can set them on a one-track chain already, for example to put a track on one chip channel. [Projects saved before this stage](#projects-saved-before-this-stage) has what this means for the format version.
5. **Types and groups in the track list.** The header shows each track's type, from the function of step 2, and indents a folder's tracks. An empty track shows no mark until step 6 gives every new track a type. A PSG track's row has M and S, and neither R nor I. A user sees what each track is, and a project with a group, such as step 1's, shows as one.
6. **Typed tracks and groups are made.** The type property. **Add → PSG Track**, **Add → MIDI Track** and **Add → Audio Track**, with a MIDI track made in a group and the group made with its first track. The type is checked wherever a clip reaches a track, and **Add → MIDI Clip** adds no devices. The imports take a selected clip as its track. The lookup of step 2 finds the PSG track's chip. A new project starts with a group. The format version is bumped here. A user adds four MIDI tracks and hears them on one chip.

    From this commit the Player opens projects with groups. Until step 9 it plays them and shows each MIDI row with its instrument in the footer, the PSG track's row with the mixer and the chip, and in Viz mode the MIDI rows without scopes. Read, not run.
7. **Track Devices over the hierarchy.** The second segment, the boundary, the **+** on each side, and a **+** menu that offers what may stand at its place. A user selects a MIDI track, or opens its clip, and has its instrument, MIDI to PSG and the chip in one strip.
8. **Rendering a group.** **Track → Render to PSG** and **Track → Render to Audio** work with the PSG track, one of its MIDI tracks or a clip selected, and render the group. Today they find no track when a clip is selected. Until the freeze of [Later, not in this stage](#later-not-in-this-stage) the result stays where it goes today: on a new track after the group, with the group muted. A track inside the group is summed into the chip, which plays in place of it, so a result there could only be looked at. The owner's place for it, inside the group, comes with the freeze. [Open questions](#open-questions) asks whether this step should put it there already, muted.
9. **Viz mode, video and the Player.** A group has its chip's scopes there. A user renders a video of a tune made of notes.

Among the steps of the other documents:

- This stage is proposed before step 3 of [midi-editor.md](midi-editor.md#order-of-work), the palette and the selector. Neither depends on the other, so either may come first. Both change μZX Instrument.
- Steps 1, 3, 4 and 6 here come before behaviour step 5 of [module-import.md](module-import.md#order-of-work), which makes a module's tracks and needs a group to put them in.
- Step 1 here is that document's first engine assumption, and step 4 here is the priority its behaviour step 4 asks of the instrument. Its refactoring step 3, the encoder's channel range, is needed only under the fallback.
- Three documents hold a decision on the format version: step 3 of midi-editor.md, behaviour step 4 of module-import.md, and steps 4 and 6 here. Each change that needs a bump gets it in its own commit.

When a step is built, the statements it replaces are changed in the other documents:

- [midi-editor.md](midi-editor.md): **Add → MIDI Clip** leaving a track that plays the clip, Track Devices as the devices of one track, `ensureMidiDevicesOnTrack` as the one place that says which devices play a MIDI clip, and a clicked note sounding through the track's devices, which become its track's and its PSG track's.
- [midi-ay-pipeline.md](midi-ay-pipeline.md): both wires on one track's sixteen channels, the mixer reading the first AY chip after it, and the chip mixer's row in What exists today. With a group, the note wire runs over the MIDI tracks to the mixer, and the PSG wire and that chip are on the PSG track.
- [module-import.md](module-import.md): its "Tune" track, which the others have as their output, becomes a PSG track with nested MIDI tracks. Its `TrackRouting` test becomes step 1 here. Its channel ranges per instrument, the output channel range of its behaviour step 4 and the four channels each of its Known gaps are needed only under the fallback. Its "Tune Env" track without devices, in decision 5 and Target shape, gets an instrument or an answer of its own. The fallback of its behaviour step 1, one track per chip with an instrument that reads four zones, gives way to the fallback here.
- [ROADMAP.md](../ROADMAP.md): "Chip mixing track" is deleted when step 6 is built.
- [TODO.md](../TODO.md): "Track level knob/slider" and "Render MIDI to another track" are read again against what steps 4 and 8 built.

## Open questions

For the owner. Steps 1 to 3 need none of these answers. Each question names the step that waits for it.

- **The pan of a track** (step 4). A stereo pan, with the chip channel named beside it, as recommended. Or a chip channel that the track keeps when the chip's **Layout** changes, for which the instrument would have to send a chip channel and leave the note domain.
- **Priority between tracks by default** (step 4). By the position in the group with the upper track higher, as recommended, the lower track higher, or one value for all with the newest note winning. A tracker's rule, which [module-import.md](module-import.md#mapping) maps, is the lower channel higher: C over B over A. An import sets its priorities itself whichever default is chosen.
- **A MIDI track's volume** (step 4). The instrument's **Level** as it is, read at a note's start, or a level that also acts on sounding notes. Whether a MIDI track should have a meter that shows its notes.
- **The format version at step 4.** Whether an older app that ignores a priority and a pan misreads the project, which the rule suggests. If so, step 4 has a bump of its own.
- **The parent's type** (steps 5 and 6). A PSG track, as recommended, or a kind of its own: see [The parent's type](#the-parents-type).
- **A new project and the keys** (step 6). What a new Studio project starts with: a group with one MIDI track, as recommended, one PSG track, or nothing. Which of the three Add commands gets `Cmd+T`, which adds an audio track today.
- **Add → MIDI Track with no group selected** (step 6). A new group with a chip of its own, as recommended, or the project's last group.
- **Add → MIDI Clip on another track** (step 6). Unavailable, as recommended, or it makes a MIDI track and puts the clip there.
- **An empty PSG track** (step 6). It takes clips or MIDI tracks and changes its form for them, as recommended, or it keeps its form and the command goes to a new track. Whether deleting a group's last MIDI track leaves the PSG track, as recommended, deletes it too, or is refused.
- **A MIDI track outside a group** (step 6). Recommended: old projects keep theirs and no command makes a new one. The other answer converts them when a project opens, which needs a conversion and the version bump for that alone.
- **An instrument that is no chip instrument** (step 6). Today a track with Tracktion's Sampler or 4OSC plays MIDI clips as audio, with no chip. In a group such an instrument's audio is replaced by the chip. Recommended for this stage: refused on a MIDI track of a group, and a track of an older project that has one keeps playing as it is. Whether such a track is a fourth kind later is open.
- **A muted MIDI track's chip channel** (step 6). Free for the waiting voices of other tracks, as the engine's mute gives it, or silent, as a muted tracker channel is.
- **How much a group holds** (step 6). The recommended option gives fifteen voices at once to a whole group, release tails included. Whether that is enough for the tunes meant. Whether groups nest, and whether a PSG track with clips or an audio track may sit in a group. Recommended for this stage: one level, MIDI tracks only.
- **The format version at step 6.** A bump, as recommended, or none, on the ground that an older app loads and saves a group whole.
- **The parent's devices in a MIDI track's strip** (step 7). Editable, as recommended, or shown only. Whether a click on the boundary selects the PSG track.
- **Types and devices** (step 7). The places of [Which device may stand where](#which-device-may-stand-where) with a filtered **+** menu, as recommended, or free devices with types that govern clips only.
- **MIDI effects after the instrument** (step 7). Offered there at the user's risk, as his "at any place" has it and as recommended: Tracktion's two now, VST ones once hosted. Or offered only before the instrument until one has been tried after it. Whether Studio hosts external plugins at all in this stage, and in which formats.
- **Where a render goes until the freeze exists** (step 8). After the group, where it plays in place of the group, as today and as recommended. Or inside the group at once, as a muted track that is only looked at, which is where he wants it in the end.
- **A group in Viz mode, in a video and in the Player** (step 9; the Player shows groups from step 6). A row for the PSG track with the chip's scopes beside the rows of its MIDI tracks, the scopes on the MIDI rows, or nothing until later.

For a measurement:

- Everything step 1 lists.
- **A mute with a device after the instrument that is not μZX's own** (step 3): whether it resets the shared mixer, as read, and whether the mixer's fallback is then the answer.
- **Equal priorities on two tracks** (step 3): that a tie has the same winner in playback and in a render.
- **The default priority from the track's position** (step 4): that an instrument learns of its track's place when tracks are added and removed.
- **A MIDI track without an instrument in a group.** Its clip's MIDI goes straight to the mixer, where controllers hold from note to note on a channel. A track without devices raises no flag when it is muted, by reading, so nothing ends its sounding notes at the mixer. Its messages carry the id of the clip's node, which the engine renews at each graph rebuild, so the stage cannot keep such a track apart by sender across a rebuild. [module-import.md](module-import.md#target-shape) plans such a track for the envelope. How it shares the channels with the instruments' streams is not designed. The likely answer is that every MIDI track of a group has an instrument, the envelope's too.
- **A third-party MIDI effect after the instrument**: what it passes of the chip notes. Only once a plugin format is hosted.
- **A second copy of the edit for a background render**: its cost, and what the app's own plugins do in it. Only for the later stage.
