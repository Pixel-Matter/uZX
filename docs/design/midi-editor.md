# Chiptune MIDI editor

> **Status: design, partly implemented.** [Decided](#decided) lists what is settled, the clip editor panel included. Everything else is a recommendation, and [Open questions](#open-questions) lists what still needs an answer. The panel is in the code, with a time view of its own, and opens PSG clips and MIDI clips among the clips of their track: see [What the code has](#what-the-code-has). Today Studio creates a MIDI clip, opens it on piano keys in the clip editor, and shows and plays its notes. Notes are selected, added, moved, resized and deleted there, by the pointer and the arrow keys, and a pressed note sounds through its track's devices.

How notes are written and edited in μZX Studio, where their editor sits in the window, and how a note names its instrument. It builds on [midi-ay-pipeline.md](midi-ay-pipeline.md): the editor writes performance MIDI, the input of the chip instrument. Code it touches: `src/gui/timeline/`, `src/viewmodels/timeline/`, `src/controllers/EditState.*`, `src/models/`, `src/plugins/uZX/instrument/`.

## What makes it a chiptune editor

- **A tune is instrument-heavy.** In 193 of the top-rated PT3 modules on zxart.ee a module uses 12 samples at the median and a channel uses 7. In them 61% of notes switch their channel's sample. One instrument per track, as a DAW has it, would spread a three-channel tune over tens of tracks with a few notes each.
- **The devices matter while notes are written.** A note's sound is its instrument's knobs, so the instrument has to stay on screen next to the notes. An editor in a tab of the bottom panel takes the place of the devices.
- **A tune has few tracks.** The chip has three channels, so the arrangement is a few rows. They leave height for an editor above the devices.
- **A phrase runs over clips.** A tracker module is to open as one clip per order position ([module-import.md](module-import.md)), so a track is a row of short clips. An editor of one clip would stop at every pattern's end.
- **The grid is the frame.** Notes sit on frames and groove rows, which the timeline's snap ladder already has.

## Decided

A note's instrument:

- An instrument is chosen **per note**, not per track.
- A note's instrument is stored as its **colour**, which `tracktion::MidiNote` already has, saves and undoes. No new note property and no engine patch.
- The instrument goes on the wire as a **controller**, not a program change.
- A note's **timbre** (controller 74) is one designated knob of its instrument. Other instrument knobs and effects are **automation lanes**.
- The numbered palette a colour indexes is **per project**. It points into an instrument library that every instrument plugin shares: builtin folders, then the project's.
- The library has a **browser panel** of its own. How it is organized (folders, tags, facets) is a separate design.
- The scheme stays close to what other DAWs can produce (articulations, selector devices, note colours), since the plugins talk only MIDI and may ship as a pack.

The editor's place in the window:

- The editor is a **clip editor panel** between the track rows and Track Devices. It is the editor of any clip: the notes of a MIDI clip, the parameter curves of a PSG clip.
- **Track Devices is always visible** at the bottom of the window: 300 px tall, without tabs.
- The editor shows **the whole track on project time**: every clip of the track, the opened one highlighted.
- The editor has **its own horizontal zoom and scroll**. The playhead is shared with the timeline.
- The panel is **hidden until a clip is double-clicked**. Then it shares the height above the devices with the tracks, and a divider between them resizes it. Its height is saved with the project and is not undoable.
- **Later work must not be blocked.** That work is lanes of values per note, MIDI controller lanes as stepped points, clip automation (`tracktion::AutomationCurveList`) and an instrument per note.

Adopted as defaults for steps 1 and 2 of [Order of work](#order-of-work), until use proves one wrong:

- A project reopens with the clip editor showing the clip it had open. The clip's id is saved beside the height, and is not undoable either.
- The zoom commands, their keys and the ruler's menu act on the timeline only. The editor zooms by the wheel, by a pinch and on its own ruler.
- In a window too short for three zones the devices keep their 300 px and the editor stays hidden. Its saved height is kept.
- A double-click on an audio clip does nothing. Neither does one in the note editor outside every MIDI clip.
- **Add → MIDI Clip** adds a clip to the selected track, or to the selected clip's track. It covers the loop range when one is set, else four bars from the start of the playhead's bar. A loop range over the whole project is the one a project has until another is set, and counts as none. The clip is trimmed at the next clip, and nothing is added where it would start inside a clip. It has no shortcut.
- The command leaves a track that plays the clip. A track with MIDI to PSG keeps its devices. So does one with an instrument that is no AY chip: the clip plays through it. Any other gets, in the clip's undo step, what it lacks of μZX Instrument → MIDI to PSG → AY chip: the first two in front of its first chip, and a chip after them when it has none.
- No command puts a device in front of a clip that it would silence. Each case below was measured in offline playback, and a test holds it.
    - A PSG clip plays as MIDI controllers to the chip. Behind μZX Instrument, MIDI to PSG or another instrument it is silent. μZX Instrument reads those controllers as its own, and then plays no MIDI clip either.
    - So a track that holds a PSG clip takes no MIDI clip, whatever its devices. **Import PSG** puts no file on a track with one of those devices: the file goes on a new track.
    - An AY chip plays in place of the track's audio clips. So a track with an audio clip and no chip takes no MIDI clip and no PSG file.
    - The menu item is off in each of these cases, and where the track has no room for the devices.
- A new MIDI clip is in MPE mode, as [What a note holds](#what-a-note-holds) says. Measured in offline playback: the notes of an MPE clip and of a plain one give the same chip registers, with and without μZX Instrument in front of MIDI to PSG.

## What a note holds

Everything is already in `tracktion::MidiNote` and `tracktion::MidiList`.

| A note's | Stored as | Played as |
| --- | --- | --- |
| Key, start, length | The note | Note on, note off |
| Level at its start | Velocity | Note-on velocity |
| Instrument | Colour, 0 to 127: a slot of the project's palette | Controller 103 on the note's channel, before its note on |
| Designated knob | Timbre, a start value and points along the note | Controller 74 on the note's channel |
| Pitch along the note | Bend, as above | The pitch wheel of the note's channel |
| Level along the note | Pressure, as above | Channel pressure |
| Mute | Mute | Not played |

Timbre, bend and pressure exist only in a clip in MPE mode (`MidiClip::setMPEMode`), where each note plays on a channel of its own from 2 up. **Add → MIDI Clip** creates every clip in MPE mode, so two notes of a chord can differ in all three.

## The palette and the selector

In the code, as [instruments.md](instruments.md#order-of-work) says under step 4: that note proposed an instrument for a whole clip too, and says what a slot holds. Our fork of the engine restates controller 103 when playback starts inside a note of an MPE clip.

**The palette** is up to 128 numbered slots, stored in the project. A slot has a name and an instrument, later a reference to one of the library. Its colour comes from its number. **Slot 0 is the instrument plugin's own patch.** A clip that never sets a colour plays as a track with one instrument, as an imported MIDI file or a recorded take does.

**The selector** is controller 103 with the slot's number as its value. The instrument latches it at note on: a note keeps the instrument it started with. `ExtEngineBehaviour` in `src/models/Behavior.h` already overrides `createPlaybackMidiSequence` for PSG clips. For a MIDI clip it adds the selector before each note on of Tracktion's default sequence, on that note's channel. It is sent before every note, slot 0 included, because an MPE clip hands channels out in turn and a channel still holds the last note's selector.

The selector is part of the instrument's input only. The note wire after the instrument does not change: the instrument has already turned a slot into pitch, level and timbre.

Controller 103 is free in `MidiCCType`, `NoteCC` and `PsgCC`, and in the knob tables of `PsgCC.h`. JUCE's `MPEInstrument` reads 102 as the fine part of a pressure and 106 as that of a timbre, so neither is used. Controller 104 is kept free for a second per-note selector.

**From another DAW** the same input is a controller lane, or an articulation map that sends a controller per articulation. A selector on channel 1 of an MPE zone applies to the whole zone, so a host that cannot address member channels can still switch instruments.

## The clip editor panel

Under the transport bar, Studio's window is three zones.

```
┌ transport ───────────────────────────────────────────────────┐
│         │ 1        2        3        4        5        6     │  tracks: the arrangement, with
├─────────┼────────────────────────────────────────────────────┤  its ruler and time scroll bar
│ Lead    │▒ Verse ▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒│▒ Chorus ▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒│
│ R M S I │ ▬▬ ▬  ▬▬▬   ▬    ▬▬▬▬     │ ▬ ▬▬▬  ▬▬   ▬▬▬   ▬▬   │
├─────────┼────────────────────────────────────────────────────┤
│ Bass    │▒ Bass ▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒│
│ R M S I │ ▬▬▬▬▬    ▬▬▬▬▬    ▬▬▬▬▬    ▬▬▬▬▬    ▬▬▬▬▬          │
│         │████████████████████░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░│
╞═════════╪════════════════════════════════════════════════════╡  divider: drag to resize
│ × Chorus│ 3              4              5              6     │  clip editor: the track of the
│      C5 │               │    ■■■■         ■■                 │  opened clip, with a ruler, zoom
│         │ ■■■■    ■■    │          ■■■■       ■■■■■■         │  and time scroll bar of its own
│      C4 │      ■■       │ ■■                          ■■■    │
│ velocity│ ▌    ▌  ▌     │ ▌  ▌     ▌      ▌   ▌       ▌      │
│         │░░░░░░░████████████░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░│
├─────────┴────────────────────────────────────────────────────┤
│ Track Devices   μZX Instrument  →  MIDI to PSG  →  AY chip   │  devices: always shown, 300 px
└──────────────────────────────────────────────────────────────┘
```

Chorus on the Lead track is open. The editor is zoomed in on its start, with the end of Verse at its left.

| Zone | Height | Holds |
| --- | --- | --- |
| Tracks | What the other two leave | The arrangement as it is today: ruler, track rows, time scroll bar |
| Clip editor | The user's, set by the divider | The track of the opened clip. Shown only while a clip is open |
| Track Devices | 300 px | The devices of one track. Always shown, without tabs |

The Player, Viz mode and video rendering have neither the clip editor nor this Track Devices panel, and keep their layout.

**Opening and closing.**

- A double-click on a clip's body or header opens the clip and selects it.
- Single clicks stay as they are: one in the body moves the playhead, one on the header selects the clip.
- The close button beside the clip's name hides the panel.
- Deleting the opened clip hides the panel, and undoing the deletion shows it again.

**Height.**

- Track Devices keeps its 300 px.
- The tracks keep at least their ruler, their time scroll bar and one row at its smallest, 56 px.
- The editor gets the height the user gave it, cut to what is left. Below its own minimum it is not shown.
- Only a drag of the divider writes the saved height. A small window cuts the editor and leaves the saved height alone.

**The whole track.** The panel shows every clip of the opened clip's track, each at its project time. What it draws follows the opened clip's type:

| Opened clip | The panel shows | Its left column |
| --- | --- | --- |
| PSG | The parameter curves of every PSG clip on the track, still display only | The parameter list |
| MIDI | The notes of every MIDI clip on the track, and the lanes under them: see [The editor](#the-editor) | The keys |
| Audio | Nothing yet: the clip does not open | |

- Each clip's extent is framed, the opened clip's lit. A clip of a type the view does not draw is a dim frame with its name.
- In the PSG view a click inside another PSG clip's extent opens that clip.
- In the note view every MIDI clip's notes can be edited at once. The opened clip is the one whose note was last clicked or added. The notes stay selected when it changes: no clip is selected by it.

**Its own time.**

- The editor has its own ruler, grid, zoom and time scroll bar. Zooming or scrolling it leaves the timeline alone, and the reverse.
- Its time axis starts where the timeline's does. The left column is as wide as the track headers and the keys column together.
- The playhead is the transport's position, drawn in both views. A click on either ruler moves it.
- The playhead's line lies over the editor's content. A press on a note under the line is the note's. Beside the notes, and in the ruler, a press grabs the line and scrubs.
- **Follow** is one setting for both views.
- A seek on the timeline while stopped does not scroll the editor.
- A double-click that opens a clip fits the clip in the editor's width. Opening a neighbour from inside the editor keeps the zoom.
- The wheel and a pinch over the editor act on the editor, as they act on the timeline over the tracks.

**Track Devices** follows the work. It shows the selected track, else the selected clip's track, else the track of the selected notes. A clip is selected when it is opened, so the devices are those of the editor's track. With none of these it keeps the track it showed last.

## The editor

What the panel shows for a MIDI clip.

**Pitch axis.** One lane per MIDI key, 128 in all, every lane as tall as the next. The lanes are drawn as the Notes view of a PSG clip draws its lanes, with the keys in the left column, at its right edge and as wide as the timeline's. **View → Keys** and **View → Note Lanes** are for both, and a right-click in the editor has their menu. A MIDI clip has no key of its own, so the scale is the project's. A lane is named by its key, with C4 at key 60.

- The axis is the editor's own, with a scroll of its own. A clip opened in a project that has no scroll saved has its notes centred, or C4 when it has none. A saved scroll stays.
- The scroll is the key at the view's bottom edge. In keys, a saved scroll shows the same notes whatever a lane's height becomes. At the bottom, the notes stay in place on screen while the divider above the panel is dragged.
- `Option` and the wheel zoom the height of a key, from 4 to 32 px, around the pointer: as `Cmd` and the wheel zoom the time, and as Ableton Live has it. Ctrl is `Cmd` on Windows and Linux, so it can't be the key. With a button down the wheel scrolls also with `Option`, which copies the dragged notes.
- A scroll bar at the right edge of the notes shows which of the 128 keys are in view, and scrolls them. It takes its width from the time axis, as the bar of tracks that don't fit does.
- The arrangement has a scale of its own: a row's MIDI clips share the keys that all their notes span, with three free above and below. `TrackBodyComponent::updateMidiClips` works them out again when a note changes.
- Lanes named by the tuning the track's MIDI to PSG plays come later. So does folding to the keys in use.

**Time axis.** The editor's own, as [The clip editor panel](#the-clip-editor-panel) says. A new note starts on a line of the grid the editor's ruler shows and is one of its steps long. A dragged note, or a dragged end, goes to the line nearest to where the pointer takes it.

**Notes.** A note is drawn light, a selected note in the accent colour, and the notes of the track's other clips dimmer.

| Gesture | Where | Action |
| --- | --- | --- |
| Click | A note | Select it alone. It sounds through the track's devices while the button is down |
| `Cmd`+click | A note | Add it to the selection, or take it out of it |
| `Shift`+click | A note | Add it to the selection |
| Click | An empty lane | Move the playhead, as anywhere on the tracks, and clear the selection. With `Shift` or `Cmd` the selection stays |
| Double-click | An empty lane, inside a MIDI clip | Add a note from the grid's line at or before the pointer, the grid's step long. With `Cmd`, from the frame nearest the pointer. The note sounds for a moment |
| Double-click | A note | Delete it |
| Drag | A note | Move it, with the rest of the selection. It sounds on the key the drag has it on. `Esc` gives the drag up |
| `Option`+drag | A note | Leave the selected notes and add copies where the drag ends. The key counts as the button is let go |
| Drag | A note's start or end, its first or last 6 px | Move that edge, with the same edge of the rest of the selection. The other edge stays. `Esc` gives the drag up |
| Drag | An empty lane | Select the notes in the rectangle; with `Shift` or `Cmd`, add them to the selection. `Esc` gives the drag up |
| Click | A bar of the velocity lane | Select its note, as a click on the note does, with `Cmd` or `Shift` too. It sounds for a moment when the button is let go, unless `Cmd` took it out of the selection |
| Drag | A bar of the velocity lane | Change its note's velocity, with the rest of the selection, each note within 1 to 127. The note sounds for a moment at its new velocity. `Esc` gives the drag up |
| `Delete` | | Delete the selected notes |
| `Cmd+D` | | Repeat the selected notes right after them, a whole number of grid steps later |
| `Cmd+C`, `Cmd+X`, `Cmd+V` | | Copy, cut, and paste at the playhead |
| Arrow keys | | Move the selected notes: `Left` and `Right` a grid step, `Up` and `Down` a semitone; with `Shift`, a bar or an octave |

- **A change in playback ends what the clip sounds.** The engine would leave a note hanging that sounds while its clip is written. The clip's notes are silent until each next starts; other clips and tracks play on.
- **A press in playback holds the editor's view.** With Follow on, the notes scroll under the pointer and a seek brings the view to the playhead, so the second click of a double-click would meet another place than the first. A press in the notes' area suspends following in the editor, as a scroll by hand does, and a click on a lane seeks while the view is still held.
- **Every change is one undo step.** A drag is previewed, and written once when the button is released: every note write restarts playback. A drag the notes can't follow, or one that comes back to where it began, writes nothing and is no step.
- **A new note** goes into the clip under the pointer, which becomes the open one, and is selected alone. Its velocity is that of the bar last dragged and let go in the velocity lane, and 100, `NoteEdits::defaultVelocity`, before any. A click on a bar and a drag given up leave it, and a drag that could not change its note still sets it. The view keeps it while the project is open and it is not saved, so Undo leaves it too. Outside every MIDI clip, in a looped clip, and where less than the shortest note is inside the clip, nothing is added. A note that would run past its clip's end is cut there.
- **A double-click is two clicks on one thing**: both on one note, or both on a lane. Two quick clicks on two notes beside each other select the second, and a click on a lane followed by one on a note beside it deletes nothing. A run of quick clicks acts at every second one.
- **The playhead's line takes no press in the note editor.** A click on a lane puts the line under the pointer, where the next press is a double-click's second, a rectangle's start or a note's. Over the notes the line is grabbed in the editor's ruler.
- **A dragged note snaps by its start**, and a dragged edge by itself: to the grid's line nearest to where the pointer takes it. The rest of the selection goes by the same amount and keeps its shape. A note off the grid stays off it until it is dragged nearer to a line than it has gone, so a drag straight up or down changes no time.
- **In keys a dragged note is in the lane the pointer is in.**
- **A note is pressed where it is drawn**: on the whole pixels of `NoteEditorComponent::getDrawnBounds`, which `paintNote`, the hit test and the zones of a note's edges share. A note narrower than a pixel is one pixel wide. Where two notes are on a pixel, the one drawn last has the press.
- **A note's end** is the last 6 px of the note as it is drawn, and its right half where the note is narrower than 12 px: a note two pixels wide can be moved and resized. **Its start** is the first 6 px, or what is over in a note narrower than 18 px: the part that moves a note comes first, and a note of 12 px or less has no start to drag. The cursor over both is the resize cursor. A note that its clip cuts is taken by the edge that shows, and its length changes from its own edge, which the clip hides. A note's expression goes with its start, as the engine keeps it from there.
- **No note is made shorter than the grid's step** where the grabbed note starts. A selection with a note that short already is not made shorter.
- **A press on a selected note** keeps the others selected, for a drag to move them all. Let go without a drag, it selects that note alone. A note that was not selected is selected alone at the press, and a drag moves it alone. With `Cmd` or `Shift` a press changes the selection and moves nothing.
- **A drag of a bar changes velocity by the bars' own scale**: 127 units over the 48 px a bar can be tall, so the head of the dragged bar stays under the pointer. The way counts from the press, up and down only. A pixel is about 2.6 units, so a drag does not reach every value. The selected notes all take the change, each alone between 1 and 127, where a move stops the group as one: a selection with a note at 127 could not be made louder at all. Nothing is written before the release, so the notes that stopped have their differences again when the drag turns back. `Esc` gives the drag up. While the button is down the lane's left column reads the pressed note's velocity.
- **A press on a bar of the velocity lane is a press on the bar's note**, by the same rule, and makes the note's clip the open one. A bar is small, so the lane's whole height over it and 3 px beside it are its own. Where bars share a start, as a chord's, a selected note's is taken first, for a drag that is the selection's, and then the one whose head is nearest the pointer. With `Cmd` or `Shift`, which drag nothing, the nearest head alone decides: a chord's notes are added and taken out one by one. A press where no bar is does nothing: a miss loses no selection and moves no playhead. Two clicks on a bar are two clicks. A press on the lane, on a bar or not, is no click of a double-click in the note editor: a note, its bar and the note again, however quick, delete nothing.
- **A click on an empty lane moves the playhead when the button is let go.** At the press it would jump the tune under a rectangle dragged in playback.
- **A rectangle** selects the notes that sound in its time on the keys of the lanes it touches, in every MIDI clip of the track. Until it is let go the notes it would select are drawn selected, and nothing is selected.
- **Selecting is no edit**: nothing of it is undone.
- **A selection moves as one.** A chord pushed past the top key stops together and keeps its shape. So does one pushed past key 0, or past its clip's start or end. Notes of several clips are one group: each clip limits all of them. The drag draws the notes where the limit leaves them, which is where the release writes them.
- **A note stays inside its clip.** Past the clip's end it would not play, and would lie under the next clip. A note that a trimmed clip left outside can come back in, and goes no further out.
- **Copying follows Live, Bitwig, Logic and Cubase**: `Option`+drag, with the key pressed or let go at any point of the drag, `Cmd+D`, and the clipboard's keys, which paste at the playhead. On Windows and Linux the drag's key is `Alt` and not `Ctrl`, which adds notes to the selection there. With `Option` down all of a note is there to be dragged, its edges too.
- **Duplicate counts in steps of the grid.** The others put the copies at the last note's end, which drops a pattern's closing rest: a time selection keeps it there, and μZX has none. So the way is from the grid's line at or before the first start to the one at or after the last end.
- **A dragged copy stops as a move does**, with its group. Duplicated and pasted notes don't: each gives the part of it that is inside its clip, and none where it has none. The clip does not grow.
- **A paste goes to one clip**: the open one where the playhead is in it, else the track's clip there, which becomes the open one. A click on a lane puts the playhead there, so it is the others' insert marker too. Notes copied from several clips come together. In playback the paste lands on the grid's line nearest to the playhead.
- **A pasted note plays the instrument it was heard with**, also when that was its clip's. A project without an instrument in that slot plays the clip's.
- **The arrow keys** move notes only while notes are selected and the editor has the keyboard focus, which a press in it or on the velocity lane gives. Otherwise the app's commands get them, as they get an arrow with `Cmd`, `Ctrl` or `Option`. While a press is held in the notes' area or on a bar of the velocity lane, an arrow moves nothing.
- **A step of the grid** is the length of the grid's step where the first selected note starts, and back the length of the step before it. A note on a line lands on a line, also where a beat's rows differ in length, and a note between lines keeps its place between them. A bar is the project's, in every timecode mode.
- **Each press of an arrow key is one undo step**, and so is each repeat of a key held down. The selection goes as one, as in a drag: a step with less room than it asks for takes the notes as far as they can go, and a press they can't follow writes nothing.
- **A note is heard while a button is down on it**, from the press to the press's end, whatever ends it: the release, `Esc`, a lost press, the clip or the editor going. A note that `Cmd`+click takes out of the selection is not heard, and a note that a click adds is. An empty lane is silent.
- **A key of the keys' column is heard while a button is down on it**, as a keyboard's: with the instrument the device shows, at the velocity of a new note, whatever the selected notes have. A drag goes from key to key, and stays on the last one where no key shows. This is no press on the notes' area: it selects nothing, moves no playhead and holds no view.
- **A drag is heard on the grabbed note's key**: where the group's limit leaves it, as it is drawn. A change of key ends the old key and strikes the new one. A drag of a note's start or end keeps the note sounding.
- **A note nobody holds is heard for a moment**, 250 ms: the note a double-click adds, and the first of the selected notes when `Up` or `Down` took it to another key. The next key press ends it and strikes the next key.
- **A bar is heard when it is let go.** Nothing sounds while a button is down on a bar: a held note can't tell what a new velocity would strike. When the press ends as a click, or as a drag let go, the bar's note is heard for a moment at the velocity it then has. A press given up is silent, and so is a note that `Cmd`+click took out of the selection. A note still heard on that key goes on for another moment and is not struck again.
- **A tried note is not the clip's.** It plays at the note's velocity on channel 1, writes nothing, and plays in playback too, beside what the clip plays.
- **The view goes after nudged notes**, along the axis they went: by the least that shows all the selected notes again. It stays where they span more than it shows. In playback with Follow on the time axis is the playhead's, and only the keys scroll.
- **Later**: a drag with `Option` copies the notes. The clip header's legend, which a PSG clip uses for A B C E N, lists the slots the clip uses. `Option`+click on a note picks its slot up.

Tools on the digit keys, which [ux.md](../ux.md) reserves for them, wait until the pointer alone proves too slow.

**Lanes under the notes**, stacked in the panel on the editor's zoom and grid:

- **Per-note values**: velocity first, a bar at each note's start; then timbre, then the bend and pressure curves.
- **MIDI controllers**: a controller's events as stepped points.
- **Clip automation**: a parameter of one of the track's devices, as a curve the clip holds (`tracktion::AutomationCurveList`).

**The instruments panel** is a column at the right of the timeline: the project's palette on top, the library under it.

The palette is in the code as a column at the right of the clip editor, beside the notes it is for (`InstrumentsPanel`):

- Click a slot: new notes get it, and the device shows it.
- **To Notes** and **To Clip** under the list give it to the selected notes or to the clip, in place of a drag.

Not in the code, with the library:

- Drag a library instrument onto the palette: it takes the next free slot.

**The instrument's device** in Track Devices shows the slot of the selected note, so its knobs are edited with the notes in view.

## Target shape

What steps 1 and 2 of [Order of work](#order-of-work) add. [What the code has](#what-the-code-has) says which parts are in the code. GUI code depends on view models, and view models on models and Tracktion.

**State**, all in `EditViewState` (`src/controllers/EditState.h`). It is saved with the edit and kept out of undo, as today's view settings are. A view that moved is no change of the edit: `OpenedView` (`src/controllers/`) has Studio save it when the edit is let go.

| State | Holds |
| --- | --- |
| `clipEditorClip` | The id of the opened clip. The panel shows while the id finds a clip |
| `clipEditorHeight` | The height the user gave the panel |
| A `CLIPEDITORZOOM` child of `EDITVIEWSTATE` | The editor's own `ZoomViewState`: its time range, its `viewY` as the pitch scroll, the key at the view's bottom edge, and its `viewUnitHeight` as the height of a key in px, 12 where there is none |

The editor's zoom is not a new child of the edit's root: the order of the root's children takes part in undo.

**Types.**

| Type | In | Knows | Leaves to others |
| --- | --- | --- | --- |
| `computeEditStack()`, `EditStackLayout` | `src/gui/timeline/` | The height of each zone for a total height | Components |
| `ClipEditorPanel`, `ClipEditorDivider` | `src/gui/timeline/` | The editor's zoom, grid, ruler, playhead, scroll bar and frame clock. It picks the content by the clip's type | Notes, PSG frames |
| `MidiPitchAxis` | `src/viewmodels/timeline/` | The 128 lanes; a key's y and back | Tracks, clips |
| `NoteEdits`, a set of functions | `src/models/` | Undoable note writes in clip beats, a group limited as one, inside its clip | Selection, pixels, transactions |
| `TrackNotes` | `src/viewmodels/timeline/` | A track's MIDI clips, their notes in project time, the note selection, the undo step of an edit of the selected notes | Pixels |
| `NoteAudition` | `src/viewmodels/timeline/` | The track and channel of the note that sounds | |
| `NoteEditorComponent`, `VelocityLaneComponent` | `src/gui/timeline/` | Painting and gestures | The rules of an edit |

**Layout.**

- `computeEditStack()` is the one place that knows the height rules of [The clip editor panel](#the-clip-editor-panel). It is a pure function, tested without a window.
- `EditComponent` builds the editor and the devices panel only where `EditComponentOptions` asks for them. The Player, Viz mode and video then construct neither.
- The panel, its zoom and its frame clock exist only while a clip is open.
- One `EditComponent::mouseDoubleClick` opens clips. It hears every double-click under the tracks through the mouse listener it already has there.
- The playhead's line lies over the tracks and takes the clicks on it. The first click in a clip's body moves the line under the pointer, so the second click is often the line's: `PlayheadComponent::onDoubleClick` hands it to `EditComponent`, which opens the clip under it. That second press does not stop the tune, as every other press on the line does. A drag after it grabs the line, and stops the tune to scrub.

**The second time view** is a second `ZoomViewState`, not a second `EditViewState`.

- `TimelineGrid` takes the zoom it draws. Its ruler and playhead read the grid's zoom, so no view can pair one zoom's grid with another's ruler.
- An `EditViewState` cannot be second: its trees are fixed children of the edit's state, which two would share.
- The editor's zoom does not jump to a stopped playhead outside its view. With the jump, every seek on the timeline would scroll the editor.
- The panel copies the timeline's follow flag to its zoom.
- The editor's ruler has no menu: the menu's commands act on the timeline.

**Content.**

- The panel finds the opened clip and gives it to the content, which finds its track. `PsgClip` is a `tracktion::MidiClip`, so it is tested for first.
- One function draws the frame of each clip of the track. Each content then draws all the clips of its own type.
- The PSG view is `PsgParamEditorWrapper`, moved. The panel tells it which clip is open and how wide its list is.
- No interface for contents or lanes is written until a second implementation needs one. A lane is one more component in the stack.

**Pitch.** Two concrete axes and no interface: the lane painters take the lanes and the key, which `TrackPitchAxis` and `MidiPitchAxis` both give.

**Notes.**

- `NoteEdits` holds the rules of an edit: add, move, resize, delete, change velocity. A move, a resize, a change of velocity and a delete take the track's clips, the notes, a delta and the `UndoManager`. None begins a transaction: its caller names the undo step.
- A note is named by its state tree, which an edit, an undo and a redo all keep. A `MidiNote*` lasts for one call.
- A delta is in beats, the same number for every clip. One call limits it by every clip that holds a note of the group, then writes them all. No caller loops over clips, so a chord over two clips keeps its shape.
- A call with no note to change gives no delta. So does a delta below a millionth of a tick, which is what rounding leaves of a group's room at its clip's end.
- `tracktion::SelectedMidiEvents::moveEvents` is not used: it clamps each note alone, so a chord at the top key would lose its shape.
- A change of velocity is a whole number of units, and each note takes of it what it can alone, from 1 to 127. Stopped as one, a group with a note at 127 could not be made louder at all.
- `TrackNotes` owns one `tracktion::SelectedMidiEvents` over the track's MIDI clips, and no other code changes it. The engine removes deleted notes from it, and it carries controller events for the later lanes.
- `Delete` reaches the notes through a `SelectableClass` for `SelectedMidiEvents` in `src/models/Selectable.cpp`, as it reaches clips, tracks and plugins. It is the one other reader of the selection.
- A row of `TrackNotes` has the whole note in the project's beats, and the part inside its clip in time. A gesture takes its delta from the beats, and the editor draws the time.
- `TrackNotes` gives the rows a move, a resize or a change of velocity would leave, from the same limit as the edit. A drag draws those until it is let go. Then `TrackNotes` writes the edit of the selected notes, once, as an undo step it names.

`SelectedMidiEvents` holds raw pointers to clips and notes, so `TrackNotes` keeps these rules:

- It holds a `MidiClip::Ptr` for every clip the selection knows, and builds a new selection, with no note selected, when the track's MIDI clips change.
- It selects only through the `SelectionManager`. The engine prunes only a selection that is in one, and a selection that leaves its manager empties itself.
- It destroys the selection at once when a MIDI clip joins or leaves the track, and when the track leaves the project. A clip that left frees its notes without telling the selection. The undo of a clip's making takes the clip first and its sequence after, unheard. The app's `SelectionManager` knows no edit, so `Edit::deleteTrack` does not deselect for it.
- It destroys the selection too when a clip on the track loses its sequence. Nothing in μZX does that; the rule is a defence.
- No `MidiNote*` leaves `TrackNotes`: a gesture holds the note's state tree. `TrackNotes` and `Delete` compare the selection's pointers with the clips' notes and never read through them.

**Audition.** `NoteAudition` plays a note with `tracktion::AudioTrack::playGuideNote` and remembers its track and channel. It stops the note with `turnOffGuideNotes(channel)`: the overload without a channel reaches channel 1 only. One note sounds at a time, and `stopSoon()` ends it 250 ms later, for a note that no held button ends.

- **A tried note is heard while the transport is stopped** wherever the edit has a playback context. The app's edits always have one: `MainController` sets `playInStopEnabled` and calls `ensureContextAllocated()`. Without a context nothing sounds.
- **It plays on MIDI channel 1** (`NoteAudition::getLiveChannel()`), where a keyboard plays. μZX Instrument plays a key at the same pitch on every channel. A clip in MPE mode plays its notes on channels 2 to 16, so a tried note's end ends no note of the clip, also on the same key.
- **Playback goes on beside it.** The clip's sounding note is neither cut nor left hanging, and a tried note outlives the graph that a note write rebuilds: its end still silences it. A write in playback ends the clip's notes on the clip's channels (`EndEditedNotes`), and leaves the tried note on channel 1.
- All three are measured with offline blocks on the chip's registers, through μZX Instrument, MIDI to PSG and the AY chip.

**Add → MIDI Clip** is `Helpers::addMidiClip`: the clip and the devices that `Helpers::ensureMidiDevicesOnTrack` adds are one undo step. It selects the new clip. `ClipEditor::addMidiClip`, which the command's handler calls, then opens it in the clip editor with all of it in view.

## What the code has

| Need | Today |
| --- | --- |
| A place for the editor | With `EditComponentOptions::showEditingPanels`, `EditComponent` owns a `TrackDevicesPanel` in its bottom 300 px and, while `clipEditorClip` finds a clip the panel can edit, a `ClipEditorPanel` (`src/gui/timeline/ClipEditorPanel.*`) above it. The tracks get the rest. The panel is a header over its content and its time scroll bar: a close button and the clip's name above the left column, and the editor's ruler right of them. A MIDI clip's notes have one more row under them, the velocity lane, which is `VelocityLaneComponent::height` tall where that leaves the notes `ClipEditorPanel::minNotesHeight`, six keys. In a shorter panel the notes have all the room: the panel's least height stays what it is for a PSG clip. `ClipEditorPanel::getRows` is the one place that shares the panel's height between its rows. The Player passes false, and neither panel is constructed |
| Choosing what the panel shows | `ClipEditor::show` in `src/gui/timeline/ClipEditorContent.*` is the one place that says which clip is open: it writes the clip's id to `clipEditorClip`, if the editor `canEdit` it: a `tracktion::MidiClip`, which a `PsgClip` is too. `ClipEditor::open` calls it and selects the clip: how a clip is opened from outside the editor. `NoteEditorComponent` calls `show` for the clip of a pressed note, which leaves the notes selected. `ClipEditor::opensClip` says which buttons open. `ClipEditorPanel::setClip` makes the content for the clip's type, `PsgClip` tested first, and takes the other away: `PsgParamEditorWrapper` or `NoteEditorComponent`, one at a time. A content gets the view and the panel's grid when it is made, then the open clip, the left column's width and its bounds. That is all the two share: there is no interface for contents. The panel, its contents and `EditComponent` all use that file, so a content does not depend on the panel that holds it. `ClipEditor::openFitted` is `open` and a request to show all of the clip: it sets `EditViewState::clipEditorFitRequested`, which is not saved, and tells of the id again, so the owner hears of a clip that was open already too. `updateClipEditor` then calls `ClipEditorPanel::fitClip` and clears the request. `EditComponent::openClipOf` calls it for the clip under a double-click, and `ClipEditor::addMidiClip` for the clip that **Add → MIDI Clip** made. Two callers reach `openClipOf`: `EditComponent::mouseDoubleClick`, which hears the double-clicks under the tracks through its mouse listener there, and the `PlayheadComponent::onDoubleClick` that `EditComponent` sets, for a second click the playhead's line took. The close button clears the id. `EditComponent::updateClipEditor` finds the clip again when the id changes and when a clip or a track is added or removed, so a deleted clip closes the panel and its undo opens it. A deleted clip's id stays until the project is opened again: `prepareOpenedEdit` then calls `EditViewState::forgetMissingOpenClip`, because the engine gives the ids after the last one in the file to what is made next |
| The devices' track | `EditComponent::showDevicesOfSelection`: the track `Helpers::getTrackOfSelection` gives, which is the selected track, else the selected clip's track, else the track of the selected notes; without one, the track shown last. The notes' track is that of the clips their `tracktion::SelectedMidiEvents` holds: a note's pointer is not read. **Add → MIDI Clip** takes its track from the same function. `ClipEditor::open` selects the clip it opens, so the devices are its track's, and they stay there when a note is selected in its place |
| The height of each zone | `computeEditStack()` in `src/gui/timeline/EditStackLayout.h` shares a height between the tracks, the clip editor under its divider, and Track Devices. `EditComponent::resized` lays the zones out from it, with `clipEditorHeight` as the editor's wanted height. `ClipEditorDivider` lies in the divider's 8 px, and its drag writes the height that `computeEditStack()` allows |
| A PSG clip's parameter curves | `PsgParamEditorWrapper`: a parameter list beside `PsgParamEditorComponent`. The component draws one parameter as stepped lines, on the grid it is given and that grid's zoom, the same whatever is selected. A line holds its last value to its clip's end, and a parameter the clip never sets has none. `ClipEditorPanel` gives it the open clip and its own grid, and `EditComponent` gives the panel the timeline's left edge as the width of its list. Display only: a click on the open clip's line selects the clip. The list starts on `EditViewState::clipEditorPsgParameter`, the row chosen last, which is not saved and outlives the panel |
| The whole track in the editor | `ClipEditor::paintTrackClipFrames()` in `ClipEditorContent.*` marks the extent of each clip of a track on a zoom: a band and edges in the clip's colour, lit for the open clip, with the name of a clip the caller draws nothing in. The note editor asks for the edges alone: a clip's colour over the lanes would change their shades. `PsgParamEditorComponent` calls it for the open clip's track, then draws the line of every PSG clip there, each clipped to its clip's extent: the open clip's lit and with its points, the others dim. It reads the track's clips when it paints, and repaints when a clip's tree changes. A click in another PSG clip's extent calls `ClipEditor::open`, which keeps the editor's range |
| A divider that saves its place | `VizScopesGap` in `TrackComponents.*`: its drag writes a clamped `CachedValue` of `EditViewState`, and `EditComponent` lays out again. `ClipEditorDivider` in `ClipEditorPanel.*` does the same with `clipEditorHeight` |
| View state saved and kept out of undo | `EditViewState` and `ZoomViewState` in `src/controllers/EditState.h`: properties on the `EDITVIEWSTATE` and `ZOOMVIEWSTATE` children of the edit's state, referred to without an `UndoManager`. `clipEditorClip` and `clipEditorHeight` are two of them. `EditViewState::getClipEditorZoomState()` gives the `CLIPEDITORZOOM` child of `EDITVIEWSTATE` and makes it when first asked, so an edit the Player opens gets none. It holds the editor's time range and, in `viewY`, the note editor's pitch scroll: the key at its bottom edge. `viewUnitHeight` is the height of a key as it was zoomed to, with its part of a pixel. `ZoomViewState::setViewY` writes it and tells no listener, and `hasViewY` says whether the tree has one. The arrangement's `viewY` is the y of its first track row, which nothing sets |
| A second time view | `ClipEditorPanel`, while a clip is open. It owns a `ZoomViewState` on `getClipEditorZoomState()` with `setJumpsToStoppedPlayhead(false)`, so a seek on the timeline while stopped leaves it. On that zoom it owns a `TimelineGrid`, a `RulerComponent` with `setMenuEnabled(false)`, a `PlayheadComponent`, a `TimeScrollBar` (`src/gui/timeline/TimeScrollBar.*`) and a `VBlankAttachment` that advances the zoom. The ruler and the playhead scroll, zoom and place time by the zoom of their grid, which `TimelineGrid::getZoom()` hands on. The scroll bar takes the zoom of its ruler (`RulerComponent::getZoom()`), so none of the three can stand on another view's zoom. Wheel and pinch that the content leaves reach the panel, which passes them to its ruler. The velocity lane leaves every one, so over its bars a wheel scrolls and zooms time as over the ruler. A `PlayheadComponent` has `givesWayAt` for its owner to say where a press is for what lies under the line: there the line is not grabbed, as in its `noGrabArea`. The panel answers with the note editor's bounds and the velocity lane's, so every press there is theirs: a note or a lane under the line is clicked, dragged from and double-clicked as any other. The line runs down the ruler, the content and the velocity lane. In the ruler, and over a PSG clip's curves, the line has the press and scrubs |
| The editor's range and Follow | `ClipEditorPanel::fitClip()` shows the whole clip, 16 px in from each side. `EditComponent` calls it where `ClipEditor::openFitted` asked, after a double-click and for a clip just added, and the panel fits by itself when its zoom has no saved view (`ZoomViewState::hasSavedView()`), as in a project saved before the editor had a view. A `ZoomViewState` drops a saved scale that is zero, negative or not a number, so a damaged file opens fitted too. Else the saved range stays, also when another clip is opened by id. The panel listens to the timeline's zoom and copies its follow flag. A view scrolled by hand in playback is held alone; when the timeline's hold ends, the editor follows again too. The **Follow** button and command read the timeline's zoom only |
| A MIDI clip's notes on the timeline | `MidiClipComponent`: paints them over the keys its row gives it, takes no note gestures |
| Note lanes, names, piano keys | A track row has one pitch axis, `TrackPitchAxis` (`src/viewmodels/timeline/`): its pitch range and its `NoteLane` list. It is made from the `PeriodGrid` of the row's PSG clips or of the project's tuning. A row without PSG clips has no lanes. `src/gui/timeline/NoteLanes.*` draws it. `paintNoteLanes` draws a row per lane under a clip's notes, shaded by `getLaneRow` for the clip's key as the app's `NoteLanes` setting says. `paintNoteKeys` draws the keys beside them, named by pitch alone, as its `NoteKeys` setting says, with a pressed one lit. `getNoteKeyAt` says which of them is at a point. Both take the lanes, the key and the `LaneView` that `makeLaneView` gives for a `NotesLayout`, so they draw the lanes of any axis. The view's `LaneDetail` is one ladder for both: rows and keys from 3 px a semitone, below that octave lines. `PsgClipComponent` draws the lanes; `TrackKeysComponent`, a column between a row's header and its body, draws the keys |
| The note editor's pitch axis | `MidiPitchAxis` (`src/viewmodels/timeline/`), which `NoteEditorComponent` draws by. Every scroll of the keys goes through `NoteEditorComponent::scrollKeysTo`, and `onShownKeysChange` tells the panel's `KeyScrollBar` (`src/gui/timeline/KeyScrollBar.*`) of it. The axis is a value, made from a view's height, the key at its bottom edge and the height of a key, which it takes to a whole pixel. `zoomedAround` gives the view with keys of another height. It gives the 128 lanes, one a key, and the `NotesLayout` the lane painters place them by. `yOfKey` and `keyAtY` map a key to its lane's top and back, also outside the view. `laneAtY` counts the lanes on past the highest key and the lowest, for how far a drag took a note, and `getKeyRange` is the keys the view spans. A lane is 12 px tall, `keyHeight`, and starts on a whole pixel. `centredOn` makes the view around a range of keys, and `scrolledBy` moves it by pixels; both stop at the ends of the keys. `getBottomKey` is the scroll to save |
| A MIDI clip's notes in the editor | `NoteEditorComponent` (`src/gui/timeline/NoteEditorComponent.*`), the panel's content for a MIDI clip. It is one component: the panel's left column, with the keys at its right edge, `EditViewState::pianoKeysWidth` wide, and right of it the notes' area, on the grid it is given and that grid's zoom. It owns a `TrackNotes` for the open clip's track and draws a rectangle for each of its rows, so the notes of every MIDI clip of the track: x from the row's `time` by the zoom, y from its key by a `MidiPitchAxis` of the area's height at `viewY`. Under the notes are `paintNoteLanes`, the grid's lines and `paintTrackClipFrames`. The keys and lanes look as **View → Keys** and **Note Lanes** say, in the key of `NoteEditorComponent::getKey`, the project's. The open clip's notes are lit and the others' dim, as the PSG view's lines are, and a selected note has the accent colour. A wheel turned up or down scrolls the keys, by `ZoomViewState::wheelPixels` for a delta of 1 as `scrollByWheel` scrolls time, and writes `viewY`. Sideways, with Shift or Cmd, and a pinch it leaves to the panel, which gives them to its ruler. An edit that has no `viewY` gets `MidiPitchAxis::centredOn` the open clip's notes, or middle C, once the component has a clip and a height. Another clip opened later, and a resize, keep the saved key. It repaints on `TrackNotes::onChange`, and then calls its own `onNotesChange`, for what draws the same notes beside it. It repaints too when the zoom or the grid changes, and when a clip's tree under the track changes. The left button in the notes' area selects, seeks, adds, moves and resizes. A press is one `DragGesture`, and what it does is decided where the button goes down. On a note, `mouseDown` calls `NotePress::begin`, which selects through `TrackNotes`: the note alone, with `Cmd` toggled, with `Shift` added. It makes the note's clip the open one with `ClipEditor::show`. A note that was selected keeps the others selected through the press, and `pressEnded` calls `NotePress::endAsClick` after a click, which selects it alone. A note pressed without `Shift` or `Cmd` is the press's `grabbedNote`, and the press is on the note or, by `isOnEndOf`, on its end. `noteAt` finds the note under a point by `getDrawnBounds`, the last drawn first, and `getAxisX` gives the time axis's pixel under a point to the seek, a new note and a rectangle's edges. Dragged, `getDraggedMove` or `getDraggedResize` give what the pointer asks of the selected notes: `TimelineGrid::snapDragged` of the grabbed row's start or end by the pointer's travel, the lanes between the pointer and the grabbed row's key, and for a resize the length of `TimelineGrid::getVisibleGridStepAt` as the shortest. `getShownNotes` gives `paint` the rows of `TrackNotes::getNotesMovedBy` or `getNotesResizedBy` of that, and nothing is written. `pressEnded` writes a commit once, with `TrackNotes::moveSelectedNotes` or `resizeSelectedNotes`. `mouseMove` sets the cursor by `getCursorAt`. On an empty lane the press does nothing until it ends. As a click it seeks to `TimelineGrid::playheadTimeAtX` of where the button went down, then deselects the notes unless `Shift` or `Cmd` is held. As a drag it calls `TrackNotes::selectInRect` with the time and the keys of `getSelectionRectangle`, cut to the lanes. While the rectangle is dragged, `paint` draws the rows of `getNotesSelectedInRect` and `paintSelectionRectangle`. A press that is cancelled changes nothing. From a press to its end the zoom is held (`ZoomViewState::beginDrag`), so playback does not scroll the notes away. `pressEnded` lets it go last, after a click's seek, and calls `ZoomViewState::suspendFollow` first: in playback the view stays where the press found it. A double-click is two clicks on one note, or two on a lane. JUCE counts a click that follows another soon and near it, whatever the two are on, and stops counting at four, so `mouseDown` keeps the pairs: `pairStart` is what a first click was on, and a counted click on the same thing makes the pair. A click after a pair, a drag, and a click on something else start anew. For a pair on a note, `mouseDoubleClick` selects the note alone and calls `SelectionManager::deleteSelected`. For a pair on a lane it calls `addNoteAt`: the last of the track's MIDI clips that holds the pointer's time gets a note of the grid's step there, by `TrackNotes::addNote`. Its velocity is `EditViewState::clipEditorNewNoteVelocity`, a member of the view that is in no tree and so is not saved: `NoteEdits::defaultVelocity` until the velocity lane sets it. The note is selected alone and its clip shown. The editor wants the keyboard focus, which a press gives it. `keyPressed` gives the key to its `DragGesture`, which takes `Esc` while a button is down, and then to `nudgeSelectedNotes`. That asks `getArrowNudge` for the key's step where the first selected note starts, turns its time into beats, and writes it with `TrackNotes::moveSelectedNotes`, the one place a drag's move is written too: one `Move Notes` transaction and one `NoteEdits::moveNotes` for each press. `showKeys` or `showTime` then scrolls the least that shows what `getSelectedRange` spans. Every other key goes on to the app's commands, `Delete` among them, and so do the arrows while no note is selected. The keys' column takes no press yet |
| The notes' velocities under them | `VelocityLaneComponent` (`src/gui/timeline/VelocityLaneComponent.*`), which `ClipEditorPanel` makes with its note editor and lays out under it. It is built as the editor is, on the view and the panel's grid, and repaints when that grid or its zoom changes. It makes no `TrackNotes`: the panel gives it the editor's with `setNotes`, after each `NoteEditorComponent::setClip`, with the open clip. It holds them by a `juce::WeakReference`, so it draws no bar once the editor has let them go. The editor has the single `TrackNotes::onChange`, and calls its own `onNotesChange` after it repaints: the panel repaints the lane there. The left column is `setLabelWidth` wide, the panel's left column, and reads `Velocity`. `getBarsArea` is the rest, the lane's part of the time axis, and nothing of a bar is drawn outside it. `getBarBounds` gives a row's bar: from the pixel `NoteLook::getStartX` gives, 5 px wide, from `getBarTop` of its velocity to the bottom edge. Its top 3 px are the head, and under the head is a stem 2 px wide, wider than a line of the grid. `getBarTop` puts the head of velocity 0 on the bottom edge and lifts it by a pixel for 127 / `valueHeight` units, about 2.6: the head of 127 is `topMargin` under the top edge. `NoteLook` (`src/gui/timeline/NoteLook.h`) is what the editor and the lane both draw a note by: the pixel a note begins on, and `getFill`, its colour, lit or dim and selected or not. The bars are drawn over `MoLookAndFeel::drawTimelineGrid`, the selected notes' last. A press of the left button on a bar is one `DragGesture`, and selects by `NotePress`, as a press on the note in the editor. `barAt` says which bar a press takes: any bar that shows, on its pixel columns and `grabReach`, 3 px, beside them, at any height of the lane. Of several it is the nearest beside the pointer, then a selected one, then the one whose head is nearest above or below. A press with `Shift` or `Cmd` (`NotePress::addsToSelection`) asks without the selected one first. A press off every bar starts nothing. Every press calls `onPress` first, which the panel wires to `NoteEditorComponent::endClickPair`: JUCE counts the presses of a run together, whatever each is on, and a press here is to part two clicks in the editor. From a press to its end the lane holds the view as the editor does: `ZoomViewState::beginDrag`, then `suspendFollow` and `endDrag`. `setNotes` with other notes, and the lane's end, cancel a press that is down. A drag of a bar whose press has hold of its note changes the selected notes' velocities: by `getVelocityChange` of the pointer's way up from the press, 127 units over `valueHeight`, the scale of `getBarTop`. Until the release nothing is written: `getShownNotes`, which `paint` draws, gives `TrackNotes::getNotesWithVelocityChangedBy` of that change, and `getLabelText` reads the pressed note's velocity among them while a button is down on a bar, in place of `Velocity`. The release calls `TrackNotes::changeSelectedVelocities` once. A pressed note that has no row any more, as after an Undo or with its clip gone, makes the change none. The lane sounds nothing itself. When a press ends as a click or a commit it calls `soundNote` with the pressed note's key and the velocity it then has, unless the press took the note out of the selection. `ClipEditorPanel` wires that to `NoteEditorComponent::soundForAMoment`, so the editor's one `NoteAudition` plays for both. A commit of a press that has hold of its note also sets `EditViewState::clipEditorNewNoteVelocity` to that note's velocity. The lane wants no keyboard focus, so the editor keeps it. `ClipEditorPanel::keyPressed` gives the lane the keys the editor leaves, and the lane takes `Esc` while a bar is pressed. The editor's arrow keys move nothing meanwhile: `nudgeSelectedNotes` asks `NoteEditorComponent::isPressedBeside`, which the panel answers with `VelocityLaneComponent::isPressed` |
| A clip handle apart from its body | `ClipHeader`, with `getLegendWidth` and `paintLegend` for the slots |
| Writing notes | `NoteEdits` (`src/models/`), which `Delete` and `TrackNotes` call. `addNote` is for one clip. `moveNotes`, `resizeNotes` and `deleteNotes` take the track's clips and the notes: a group may lie in several clips. A tree that is no note of those clips is left out of a call. `limitMove` and `limitResize` cut a delta to what the whole group can take: keys 0 to 127, each clip's start and end, and a shortest length the caller gives, as the grid's step. A resize moves one `NoteEdge` of the notes, the end unless told the start. They give the numbers to `limitGroupDelta()` in `src/models/GroupLimit.h`, which has the arithmetic and knows no note: a member is what it spans on an axis and the bounds it must stay within. `addNote` adds the part of a note inside the clip, and `canAddNote` says beforehand whether it would add one: a caller begins an undo step only for a note. `defaultVelocity` is the velocity of a note that none was chosen for. Every write goes to the `UndoManager` given, and a call that changes nothing writes nothing. `changeVelocities` makes the group's notes louder or quieter by a number of units. Each note gets `changedVelocity` of its own, which stops at 1 and at 127: the one rule of that, for the write and for what is drawn before it. `canChangeVelocities` says beforehand whether a note would change. A looped clip's notes can be deleted and their velocities changed, and no more (`canPlaceNotes`) |
| A track's notes, and the selected ones | `TrackNotes` (`src/viewmodels/timeline/`), which `NoteEditorComponent` reads, selects and edits through. It lists the track's MIDI clips, without its PSG clips, and gives their notes as rows: `getNotes`, in the order they are drawn. A row has the note's tree, key and velocity, whether it is selected, the whole note in the project's beats, and the part inside its clip in the project's time. `getClipAt` gives the clip a new note at a time goes to: the last of the track's clips there, whose notes are drawn over the others'. `getNotesMovedBy`, `getNotesResizedBy` and `getNotesWithVelocityChangedBy` give the rows as an edit of the selected notes would leave them, and write nothing. `addNote` adds a note where `NoteEdits::canAddNote` says a clip takes one, in the transaction `Add Note`, and selects it alone. `moveSelectedNotes` and `resizeSelectedNotes` write that edit once: where `NoteEdits::limitMove` or `limitResize` leaves a change, they begin the transaction `Move Notes` or `Resize Notes` and call `NoteEdits::moveNotes` or `resizeNotes` with the clips and the selected notes. `changeSelectedVelocities` does so for a change of velocity: where `NoteEdits::canChangeVelocities` finds a note to change, the transaction is `Change Velocity` and the call `NoteEdits::changeVelocities`. `VelocityLaneComponent` calls the two for velocities, for the drag of a bar. `selectOnly`, `toggle`, `selectInRect` and `deselectAll` select through the `SelectionManager`, in the one `tracktion::SelectedMidiEvents` that `TrackNotes` owns. `selectInRect` selects the notes that sound in a time range on a range of keys, alone or added to those selected, and `getNotesSelectedInRect` gives the rows as it would leave them, and selects nothing. `getSelectedNotes` gives the selected notes' trees, which a `NoteEdits` call takes with the clips of `getClips`. `onChange` tells of a change in the clips, the notes, the selection or the tempo. One owner makes a `TrackNotes`, and what draws the same notes beside the owner holds it by a `juce::WeakReference`, which is empty once the owner has let it go. `NoteEdits::SelectedNotes` finds the notes a selection holds among the clips' notes, for `TrackNotes` and for `Delete`. `src/models/Selectable.cpp` has the `SelectableClass` for the selection: `SelectionManager::deleteSelected` removes the selected notes of every clip as one undo step, "Delete Notes" |
| A press on a note | `NotePress` in `src/gui/timeline/NotePress.*`: what a press of the mouse on a note is to the selected notes and to the open clip, for whatever shows a note to press. `isForNotes` says which button presses notes: the left one, but for the menu's click. `begin` takes the view, the `TrackNotes`, the pressed row, the clip shown as the open one and the keys held. With `Cmd` it adds the note to the selected ones or takes it out, with `Shift` it adds it, and without either the press has hold of the note: one that was not selected is selected alone, and a selected one keeps the others. It says which of the three the press came to. `endAsClick` selects a held note alone. `addsToSelection` is true with `Shift` or `Cmd`. It knows no component: `NoteEditorComponent` calls it for a press on a note, and `VelocityLaneComponent` for one on a note's bar |
| A press that may become a drag | `DragGesture` (`src/gui/timeline/DragGesture.*`), which `NoteEditorComponent` and `VelocityLaneComponent` each have one of for their presses. Its owner gives it a component's mouse events and key presses. A press becomes a drag when the pointer is first 4 px, `dragDistance`, from where the button went down, and stays one. `getOffset` is how far the pointer is from there. The press ends once, and `onEnd` says how: a click, a commit after a drag, or a cancel. A cancel is `Esc` while the button is down, a press whose release never came, or the gesture destroyed mid-press. It knows the component's pixels only: what was pressed and what a drag does to it are its owner's |
| A selection rectangle | `src/gui/timeline/SelectionRectangle.*`, which `NoteEditorComponent` uses for a drag from an empty lane. `getSelectionRectangle` gives the rectangle between a press and the pointer, no further than the area things are selected in. `paintSelectionRectangle` draws it as a veil with an outline. What lies in it is its owner's to say |
| A drag along the grid | `TimelineGrid`, the grid of a time view, which knows times and no note. `getVisibleGridStepAt` gives the step of the visible grid that holds a time: from the line at or before it to the next line. `snapDragged` gives where a dragged time lands when the pointer has gone some way: on the line nearest to where the pointer takes it. Its own place counts as a line, so a time off the grid stays there until it is dragged nearer to a line. What is dragged with it goes by the difference. `NoteEditorComponent` calls both, with the times of the note the pointer took hold of |
| The steps of the arrow keys | `getArrowNudge()` in `src/gui/timeline/ArrowNudge.*`, which `NoteEditorComponent` calls for a key press while notes are selected. It says how far an arrow key takes what is selected in a view of time and rows, and knows no note. Left and Right go a step of the grid along the time axis, and with Shift a bar. Up and Down go a row, and with Shift twelve. Any other key is no nudge, nor is an arrow with Cmd, Ctrl or Alt. The lengths are `TimelineGrid::getGridStepFrom` and `getBarFrom` at a time: on by the step or the bar that holds it, back by the one before. So what stands on a line lands on a line, also where the grid's steps differ in length, and what stands between two lines keeps its place between them |
| Copying notes | `NoteEdits::copyNotes` adds copies to the clips of the notes, and `pasteNotes` to one clip, from trees that are in none. `TrackNotes` calls them: `copySelectedNotesBy` for a drag (`Copy Notes`), `duplicateSelectedNotes` (`Duplicate Notes`), and `copySelectedNotes`, `cutSelectedNotes` (`Cut Notes`) and `pasteNotes` (`Paste Notes`) with the engine's `tracktion::Clipboard::MIDIEvents`. There a note's start counts from the first one's in the project's beats, and its colour is the slot it plays. `getNotesCopiedBy` gives the rows of a drag. `NoteEditorComponent` says where: `TimelineGrid::getVisibleGridStepsOver` for Duplicate, the playhead for a paste. The Edit menu's commands reach it through `ArrangerController::getNoteEditor`, so they need no keyboard focus in the editor, as `Delete` needs none |
| Hearing a note | `NoteAudition` in `src/viewmodels/timeline/NoteAudition.*`: one note at a time through `tracktion::AudioTrack::playGuideNote`, whatever `ExtEngineBehaviour::shouldPlayMidiGuideNotes` answers. `NoteEditorComponent` owns one and plays through `sound()`, on `NoteAudition::getLiveChannel()` of the open clip's track. `mouseDown` strikes the pressed note, `mouseDrag` the grabbed note on the key `NoteEdits::limitMove` leaves it on, and `pressEnded`, which every ending of a press reaches, stops it. A press on the keys' column goes through `strikeKeyAt()`, at the press and at each drag. `addNoteAt` and `nudgeSelectedNotes` call `soundForAMoment`, which strikes a note and calls `stopSoon()`. It is public, for what shows the editor's notes beside it |
| Notes written in playback | `EndEditedNotes` (`src/controllers/`), one for each edit, which `BaseController::setEdit` makes beside `PlayWholeEdit`. The engine rebuilds its playback graph after a write to a clip, and the clip's new `tracktion::MidiNode` carries on without ending what the old one struck: a note that was moved, cut short or deleted would sound on. In an MPE clip so would a note the write left alone, because the notes take their channels in turn. So after a change in a MIDI clip's sequence in playback, by an edit, an undo or a redo, it has the graph built at once and sends the clip's track an all-notes-off on the clip's channels: 2 to 16 in MPE mode, which leaves channel 1 to a tried note and a keyboard. A MIDI clip that leaves its track in playback gets the same on every channel. The clip's notes that should sound on are silent until their next start. The fix that costs no note is in the engine, and is in [TODO.md](../TODO.md) |
| Creating a MIDI clip | `MainAppCommands::addMidiClip`, in Studio's Add menu. `Helpers::addMidiClip` (`src/util/Helpers.*`) adds the clip, and `Helpers::canAddMidiClip` is the menu item's state. `Helpers::ensureMidiDevicesOnTrack` is the one place that says which devices play a MIDI clip and where they go on a track. The functions above it in `Helpers.cpp` say which clips and devices share a track, for this command and for `Helpers::importPsgFiles`. The new clip is selected, and has its track's colour as a PSG clip does: `getTrackColour` in `src/models/TrackColour.*`. The command's handler in `MainController` calls `ClipEditor::addMidiClip`, which is `Helpers::addMidiClip` and `ClipEditor::openFitted` for the new clip: `Helpers` knows nothing of the editor |
| Emitting the selector | `InstrumentPalette::withSelectors` in `src/models/InstrumentPalette.*`, called by `ExtEngineBehaviour::createPlaybackMidiSequence`. A note on is matched to its note by key and start, as the engine works the start out, grooves included |
| An instrument per slot | `PaletteSounds` in `src/plugins/uZX/instrument/`. `InstrumentSelectors` (`PerformanceInput.*`) has what each channel selected |
| Controller lanes of an MPE clip | A clip sends them on its own channel, 1. The instrument reads its controllers, pressure and pedals there for channel 1's notes only. Its pitch wheel bends every note while the instrument reads MPE, as the first channel's does ([midi-ay-pipeline.md](midi-ay-pipeline.md#the-wires)) |

## Order of work

Refactor first, then change behaviour. Each step leaves something a user can do.

1. **Notes in the clip editor**, in three parts. All three are in the code: this step is done.
    - **The panel**, which is in the code. Track Devices is always visible, without tabs. A double-click on a PSG clip opens its parameter curves between the tracks and the devices. A divider resizes the panel and a close button hides it. The height and the opened clip are saved with the project.
    - **The editor's own time**, which is in the code. Its ruler, grid, zoom, time scroll bar and playhead, and every clip of the track on its axis. A click on a neighbouring PSG clip opens it.
    - **Notes.** **Add → MIDI Clip** makes a clip and opens it, and a double-click on a MIDI clip opens its keys, lanes and notes: both are in the code. So is selecting notes, by a click, with `Cmd` or `Shift`, and by a rectangle, and deleting them, with `Delete` and by a double-click. So is adding a note by a double-click on a lane, moving and resizing the selected notes by a drag, and moving them with the arrow keys, each change one undo step. So is hearing a note: while it is pressed, on the key a drag has it on, and for a moment when it is added or an arrow key changes its key.
2. **Velocity lane**: a bar for each note under the notes. Dragging a bar changes that note's velocity, or the selection's. It is in the code, and this step is done: the lane and its bars, a press on a bar that selects its note, the drag, which is one undo step, the note heard when the bar is let go, and the velocity a new note then gets. The format version stays 4: a velocity is a note's own property, which every version reads, and the lane saves nothing.
3. **Palette and selector**: the palette in the project, an instrument per slot in the instrument plugin, controller 103 from note colour, notes in their slot's colour, the palette half of the instruments panel. It is in the code, and this step is done. The format version is 5.
4. **Timbre lane**, and the instrument reading channel 1's controllers for its whole zone.
5. **Library browser and automation lanes.**

Steps 1 and 2 are worth having with the one-patch instrument that exists. Neither bumps the `.uzx` format version: an older app ignores the editor's saved state, and already loads MIDI clips. Step 3 is where the instrument itself has to grow. It decides whether the version is bumped (see **Edit File Format Version** in `AGENTS.md`).

Left out of steps 1 and 2, and blocked by neither:

- Moving a note to another clip but by a cut and a paste, and changing a clip's length in the editor.
- Tools, quantise and context menus.
- Lanes named by the tuning, and folding to the keys in use.
- Zoom commands and keys for the editor, and the loop lines over its body.
- Looped MIDI clips, which μZX never creates.
- An editor for audio clips, and editing a PSG clip's parameters.

The arrangement's clips get the notes' operations after this branch: a drag, a resize, a rectangle and the arrow keys. `DragGesture`, `limitGroupDelta`, `SelectionRectangle`, `TimelineGrid::snapDragged` and `getVisibleGridStepAt`, and `getArrowNudge` know nothing of notes, so the clips can use them as they are. [track-types.md](track-types.md) has the track types and the tracks that share a chip, which are designed and not built.

## Open questions

- **A tried note beside a clip that is not in MPE mode.** Such a clip plays its notes on channel 1, where a note is tried. In playback, the end of a tried note then ends the clip's note on the same key. **Add → MIDI Clip** makes every clip in MPE mode, so no project has such a clip today.
- **The pitch scroll of a clip opened later.** A double-click fits the clip in time, and leaves the keys where they were saved. A clip in another register then opens on empty lanes. Centring its notes on a double-click is the likely answer.
- **A held arrow key.** Each repeat is an undo step of its own, so a long hold fills the undo history with steps. One step for a hold needs the key's release, and the engine ends a step by itself 350 ms after the last write.
- **`Shift` with an arrow where the grid's step is a bar or more.** Zoomed far out, the plain arrow moves further than the arrow with `Shift`, which is always one bar.
- **A drag off the grid.** `Cmd` and `Shift` at a press change the selection, so no key turns the grid off for a move or a resize. `Cmd` does for a new note. A key held during the drag is the likely answer.
- **The velocity lane under a drag in the notes.** The lane draws the notes as they are written. While notes or a rectangle are dragged in the notes' area, the bars stay under the old starts and in their old colours until the release: the rows a drag shows are the editor's own (`NoteEditorComponent::getShownNotes`). Handing those rows to the lane, with a repaint at each move of the drag, is the likely answer.
- **A view scrolled under a drag.** A wheel turned while notes or a rectangle are dragged scrolls the time under the pointer, and the drag still counts the pointer's pixels from the press.
- **A drag past the editor's edge.** The view does not go after a dragged note or a rectangle, as it goes after the playhead's line and after notes an arrow key moves. A note dragged over an edge is written out of sight, and a rectangle ends at the edge. A wheel turned in the drag brings other keys under the pointer. Scrolling at the edges, as `PlayheadComponent::mouseDrag` does, is the likely answer.
- **`Delete` with no note selected.** A clip stays selected from opening it until a note is selected, so `Delete` in the editor then deletes the clip, and the editor closes. A click on a lane could deselect it, but then **Add → MIDI Clip** has no track to add to. `Delete` could do nothing while the editor has the keys.
- **Sizes.** A key's lane is 12 px tall until it is zoomed (`MidiPitchAxis::defaultKeyHeight`). The editor's minimum height is 120 px and the divider is 8 px thick, both in `EditStackLayout.h`. The velocity lane is 56 px tall (`VelocityLaneComponent::height`), and is shown from a panel 170 px tall, which leaves the notes six keys of that height. At the editor's first height, 240 px, the notes have under twelve keys beside it. All five are first values that no user has tried.
- **Ornaments.** A colour holds one number, and the instrument takes it. The cheapest answer is that a slot is an instrument with its ornament. The same PT3 modules use 27 sample and ornament pairs at the median and 53 at the ninetieth percentile, which fits 128 slots. The other answer is controller 103 with a store per note that does not exist.
- **What an automation lane addresses** when a track plays many instruments. A plugin's parameters are a fixed list, so a knob of one slot's instrument is not one of them. A fixed set of macro knobs that each instrument maps is the likely shape.
- **The timbre controllers on the instrument's input** (80 to 86, 2, 70). Once a slot's instrument sets tone, noise and envelope, they are either overrides or nothing.
- **A plugin pack in another host** has no project to keep the palette in: each plugin instance would save a copy.
