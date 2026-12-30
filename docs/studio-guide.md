# μZX Studio Guide

> **In development.** μZX Studio is an early prototype, not part of the μZX Player 1.0 release and not ready for testing yet. Its features, keys and project format may change without notice.

μZX Studio is a DAW-style editor for composing PSG chip music. It shares the Player's timeline, transport, AY chip and Viz mode, which the [User Guide](user-guide.md) describes; this guide covers what Studio adds or does differently.

## Layout

<!-- guide-figure:studio-layout -->
![Studio layout with a PSG clip open in the clip editor](images/user-guide/studio-layout.png)

The tracks are at the top, the clip editor with the open clip under them, and the track's devices at the bottom.
<!-- /guide-figure:studio-layout -->

## Transport Bar

Same controls as the Player's [Transport Bar](user-guide.md#transport-bar), plus the ones below. In a window too narrow for all of them, the ones at the left end of the bar go out of view first: widen the window to reach them.

| Control | Description |
|---------|-------------|
| Project tuning | The tuning of the project's notes, the first box at the left end of the bar: equal temperament (`12TET`) in a new project. It has no caption: the box is as wide as the tuning's name, and its tooltip says what it is. Click it to pick another: equal temperament, a just intonation or the Pythagorean tuning, each worked out for the clock of the chip a track plays on, or a tracker's table (ProTracker, Vortex Tracker, Sound Tracker), which plays its own periods. A4 is 440 Hz in equal temperament and 433 Hz in the other three; for another, see [Send a Tuning to the Project](#send-a-tuning-to-the-project). At 433 Hz and the ZX Spectrum's clock, envelopes are exactly in tune with the tones in keys such as D Phrygian. A MIDI to PSG with **Project tuning** on plays it (see [Track Devices](#track-devices)). A PSG clip keeps the tuning detected or picked for it (see [Tuning table and key](detection.md#tuning-table-and-key)). The change can be undone |
| Project key | The project's key, the box right of the tuning: `C major` in a new project. Click it to pick the key's tonic, one of the twelve notes in the menu's first column, or its scale, in the second: **Major**, **Minor**, the other five modes, and under them the other scales in submenus by family (minor variations, modes of the harmonic and melodic minor, pentatonic, blues, symmetrical, exotic and bebop). A click changes one of the two and keeps the other, so `D minor` becomes `D Dorian` with one click on **Dorian**. A just intonation or the Pythagorean tuning is built on the key's tonic, so the tonic changes how they sound; equal temperament and the tracker tables sound the same in every key. The scale changes no sound: it says which rows **Scale** note lanes shade. The change can be undone |
| Record | Arm recording |
| Automation Read | The first of the two square buttons right of the position, a line: lit while on, when parameters follow their automation curves during playback |
| Automation Write | The second of the two, a line through its points: red while on, when the controls you move are recorded as automation |

### Send a Tuning to the Project

The [Tuning Tables window](user-guide.md#explore-tuning-tables) sets what the transport bar's boxes do, and the A4 too. Its grid marks with a green square the tones an envelope is exactly in tune with.

1. Choose **Settings → Tuning Tables...** (`Cmd+Shift+T`). The window opens on the project's tuning and key.
2. Click a table, if you want another.
3. Set its root, its scale and **Concert A frequency**, and click cells to hear the notes.
4. Click **Send to Project**. The project's tuning and key change, and every MIDI to PSG with **Project tuning** on plays them.

- Set **Chip clock** in the window to your AY chip's, so that the grid shows the periods the chip will play. Sending doesn't change the clocks of the project's chips.
- A tracker table plays its own periods, whatever the A4. A bend or a **Detune** goes smoothly between them.
- **Edit → Undo** in the main window brings the project's old tuning back.

## Importing PSG Files

**File → Import PSG** (`Cmd+I`) picks one or more `.psg` files, `.taym` files or tracker modules (see [File Formats](user-guide.md#file-formats)). One file goes on the selected track, or a new track when no track is selected. It goes on a new track too when the selected one has **μZX Instrument**, **MIDI to PSG** or another instrument: a PSG clip is silent behind them. So it does when that track holds an audio clip and no AY chip, which the chip would silence. Several files go on new tracks, one each, as do the other chips of a Turbo Sound module. Dropping `.psg` files, `.taym` files or tracker modules onto the window adds each on a new track. Clips start at the beginning of the project. Into a project with no clips, the files bring their title, author and the like into **File → Project Info...** (see [Edit the Project Info](user-guide.md#edit-the-project-info)). A file of a Turbo Sound set brings up the same question as in the Player (see [Play the Chips of a Turbo Sound Tune Together](user-guide.md#play-the-chips-of-a-turbo-sound-tune-together)).

## Rendering a Video

**File → Render Video...** works as in the Player: see [Render a Video](user-guide.md#render-a-video). Every track with clips is drawn as Viz mode shows it, a chip's scopes at the right of its row; tracks without clips are left out.

## Timeline

The timeline contains **tracks** stacked vertically. Each track has a **header** on the left and a **body** on the right. Between them, while a track shows a PSG clip as notes, every track has a narrow column for its keys (see [Note lanes and keys](psg-visualization.md#note-lanes-and-keys)), unless **View → Keys** hides it; the timeline starts after it.

### Track Header

| Control | Description |
|---------|-------------|
| Track name | Displays the track name; double-click to rename |
| R (Arm) | Arm track for recording |
| M (Mute) | Mute track output |
| S (Solo) | Solo this track (mutes all others) |
| I (Input) | Show/configure MIDI input |

### Clips

Clips appear in the track body as coloured blocks. PSG clips show the chip's notes or registers, as in the Player: see [Read the Notes](user-guide.md#read-the-notes). The MIDI clips of a track show all their notes, on one scale of pitch. **Add → MIDI Clip** makes one: see [Add a MIDI Clip](#add-a-midi-clip).

Along the top of each clip runs its **header**, in the clip's colour. A selected clip is lighter, header and body, with a ring in a pale tint of its colour around it. It shows the clip's name, then warnings, such as a PSG clip whose fps or chip clock differs from the project's, then details such as the tuning table and key, for example `PT #1  E minor`; a clip with no audible notes shows neither. A `?` after the label means the detection was a close call. A selected PSG clip's header also shows the legend of its colours at the right edge of the view: channels A, B and C, the envelope E and noise N. The Player has no clip headers. When a header is too short for everything, the legend goes first, then the details, then the warnings, and the name is shortened last. In Studio, click the header to select the clip; a click on a header never moves the playhead.

Click a clip's header to select it; a click in its body only moves the playhead. Double-click a PSG clip or a MIDI clip to select it and open it in the [Clip Editor](#clip-editor).

### Add a MIDI Clip

A MIDI clip holds notes, which its track's devices play on an AY chip.

1. Click an empty part of a track, in the bar where the clip should start. The track is selected, and the playhead moves there.
2. Choose **Add → MIDI Clip**. An empty clip named `MIDI` appears, four bars long from the start of that bar. It is selected, and opens in the [Clip Editor](#clip-editor) with the whole clip in view.

- With a clip selected instead of a track, the new clip goes on that clip's track. With notes selected in the clip editor, it goes on their track.
- With a loop range over a part of the project, the clip covers that range instead, also while looping is off. Right-click the ruler and choose **Clear Loop** to get four bars at the playhead again (see [Loop a Section](user-guide.md#loop-a-section)).
- A clip that would run into the track's next clip ends where that clip starts.
- The track gets the devices it lacks to play the clip: **μZX Instrument**, **MIDI to PSG** and an AY chip (see [Track Devices](#track-devices)).
- A track with MIDI to PSG keeps its devices as they are. So does one with an instrument other than an AY chip: the clip plays through it.
- **Undo** removes the clip and the devices added with it.
- **MIDI Clip** is unavailable with no track, clip or note selected, and where the clip would start inside another clip.
- It is unavailable too on a track that holds a PSG clip: the devices that play one of the two silence the other. Add the MIDI clip to another track.
- It is unavailable on a track with an audio clip and no AY chip, where the chip would silence the audio clip.
- It is unavailable on a track with no room for the devices it lacks.
- A MIDI clip plays the notes it holds. Add and edit them in the clip editor: see [Note Editor](#note-editor).

### Ruler

A time ruler runs along the top of the timeline. The display format switches between bars/beats/frames and mm:ss depending on settings. Its lower half is the loop strip, as in the Player: see [Loop a Section](user-guide.md#loop-a-section).

### Zoom and Scroll

- **Wheel** over the tracks: scroll tracks vertically when they don't fit
- Horizontal scroll and zoom work as in the Player; see [Keyboard and Mouse](user-guide.md#keyboard-and-mouse).
- The clip editor scrolls and zooms apart from the timeline; see [Scroll and Zoom the Editor](#scroll-and-zoom-the-editor).
- Drag the resizable edge on the track header area to resize the header column.
- Drag the bottom edge of a track row to resize track height.

A project opens with the zoom, the scroll and the playhead where you left them. Studio saves them when you close the project, also when nothing else has changed. It leaves them out for a project saved by an older version, and for a file another program has changed meanwhile.

## Clip Editor

The clip editor shows one clip in detail, among the other clips of its track. It lies between the tracks and [Track Devices](#track-devices), and is there only while a clip is open.

1. Double-click a PSG clip or a MIDI clip, on its header or in its body. The clip is selected, and the clip editor opens with the clip's name at its top left and the whole clip in view.
2. Drag the strip above the editor, with a short line in its middle, to make the editor taller or shorter.
3. Click **×** left of the name to close it.

- A PSG clip opens as its [parameters](#psg-parameter-editor), and a MIDI clip as its [notes](#note-editor). A double-click on an audio clip does nothing.
- A double-click in a clip's body also moves the playhead there, as a single click does. A tune that is playing plays on.
- The editor keeps its clip while you select other clips and tracks.
- The open clip, the editor's height and the part of the tune it shows are saved with the project. The project opens with the editor as it was saved. They are saved when you close the project, as the timeline's [zoom and scroll](#zoom-and-scroll) are.
- Deleting the open clip closes the editor, and **Undo** brings both back.
- The tracks keep their ruler, their scroll bar and one row, and Track Devices keep their height. The editor gets no more than the rest.
- A window too short for the editor hides it, and a taller window shows it again at the height you gave it.

### Scroll and Zoom the Editor

The editor has a ruler, a playhead line and a scroll bar of its own. It can show another part of the tune than the tracks, at another zoom.

1. Point at the editor's ruler, its curve or note area, its **Velocity** lane, or the scroll bar at its bottom.
2. Turn the wheel or swipe to scroll. Hold `Cmd` and turn the wheel, or pinch, to zoom around the pointer.
3. Double-click the clip in the tracks to see the whole clip again.

- Over a MIDI clip's notes, a wheel turned up or down scrolls the keys instead. Swipe sideways there, or hold `Shift`, to scroll the tune.
- A drag on the upper half of the editor's ruler scrolls and zooms the editor, as on the timeline. The scroll bar at its bottom scrolls it.
- Neither view moves the other. The zoom keys and **View → Zoom** act on the timeline.
- Both views show one playhead and one loop. Click the editor's ruler to move the playhead, drag its playhead line to scrub, and set the loop on the ruler's lower half.
- The editor's ruler has no right-click menu.
- [Follow](user-guide.md#follow-the-playhead) is one setting for both views. Scrolling one view during playback suspends following in that view alone.
- The **Follow** button dims for the timeline only. A suspended editor follows again when playback starts, stops, loops back or jumps, or when you let the timeline follow again.
- With only the editor suspended, a click on **Follow** turns following off in both views. Click it again to turn it on: both views then follow.
- While the tune is stopped, a playhead moved out of view brings the timeline to it. The editor stays where it is.

### PSG Parameter Editor

A PSG clip opens as a curve of one of its parameters over time. The curve is for reading: it can't be edited.

- **Parameter list**: the column at the left lists the clip's parameters, such as **A: Volume**, **A: Tone Period** and **Envelope: Shape**. Click one to show it, for this clip and the ones you open after it.
- **Curve area**: the parameter's value across the clip, on the editor's ruler and grid, with the parameter's name in its top left corner. A click on the curve selects the clip.
- The curve is stepped: a value holds until the frame that changes it, and the last one to the clip's end. A parameter the clip never sets has no curve.
- **The track's other clips**: each clip of the open clip's track has a band in its colour, at its own time. The open clip's band and curve are bright, and the other PSG clips' are dim.
- Click in the band of another PSG clip to open that clip. The editor stays where it is, and the clip is selected.
- A clip of another kind has its name in its band, and a click there does nothing.
- On the envelope's rows (**Envelope: Period**, **Envelope: Shape**, **Envelope: Retrigger**) a line down the row marks each restart of the envelope, including one with the same shape, where the curve stays flat.

<!-- guide-figure:studio-psg-editor -->
![PSG parameter editor](images/user-guide/studio-psg-editor.png)

Choose a register parameter in the list to inspect its values against the editor's grid.
<!-- /guide-figure:studio-psg-editor -->

### Note Editor

A MIDI clip opens as its notes over time, each in the lane of its key. Notes can be [added](#add-notes), [selected](#select-notes), [moved](#move-notes), [copied](#copy-notes), [made longer or shorter](#resize-notes), [made louder or quieter](#change-a-notes-velocity), [given an instrument](#instruments) and [deleted](#delete-notes).

- **Keys**: the keys left of the note area, one for each lane, with the white keys named. Middle C is `C4`.
- Hold a key to hear it with the chosen [instrument](#instruments), at the velocity a new note gets. Drag over the keys to play one after another.
- Right-click the keys or the note area to choose how the keys and the lanes look. The choice is the one under **View → Keys** and **View → Note Lanes**, and the timeline follows it too. See [Note lanes and keys](psg-visualization.md#note-lanes-and-keys).
- With **Scale** lanes, the lanes and the **Key Blocks** follow the project's key.
- **Note area**: the notes on the editor's ruler and grid. A note runs from its start to its end, in the lane of its key. It has the colour of its [instrument](#instruments), and blue while it is selected.
- **The track's other clips**: each clip of the open clip's track has a line in its colour where it starts and where it ends. Every MIDI clip's notes are drawn: the open clip's bright, the others' dim.
- A clip of another kind has its name between its lines.
- **Velocity**: the lane under the notes has a bar for each note, where the note starts. The higher the note's velocity, the taller its bar.
- A selected note's bar has the selected notes' colour. The bars of the other clips' notes are dim, as those notes are.
- While you drag notes or a rectangle in the note area, the bars stay as they were until you let the button go.
- A press takes a bar anywhere above or below it in the lane, and up to 3 pixels beside it.
- Where notes start together, a press takes a selected note's bar. With none or several selected there, it takes the bar whose top is nearest the pointer.
- With `Cmd` or `Shift` held, a press there always takes the bar whose top is nearest, so each note of a chord can be added.
- A press in the lane where no bar is does nothing.
- While you hold the button on a bar, the lane's left column shows that note's velocity in place of the name.
- A bar is silent while you hold it. When you let the button go, its note sounds for a moment at the velocity it then has.
- An editor too short for the **Velocity** lane shows the notes without it. Make the editor taller to see the lane.
- To scroll the keys, turn the wheel up or down over them or the notes, or drag the scroll bar right of the notes.
- To make the keys taller or shorter, hold `Option` and turn the wheel over them or the notes. The key under the pointer stays in place.
- The keys in view and their height are saved with the project.
- The first MIDI clip opened in a project has its notes in the middle of the keys in view. A clip without notes has middle C there.
- Opening another clip, or making the editor taller or shorter, keeps the key at the bottom edge.
- A note sounds while you hold the button on it, through the devices of its track (see [Track Devices](#track-devices)). It sounds while the tune is stopped too, and playback goes on beside it.
- Click an empty part of a lane to move the playhead there, as a click on the tracks does. It moves when you let the button go.
- During playback with [Follow](user-guide.md#follow-the-playhead) on, a press in the note area or on a bar suspends following in the editor, as scrolling it does. The notes then stay under the pointer, also after a click on a lane moves the playhead.
- In the note area and the **Velocity** lane every press is for the notes, the lanes and the bars, also on the playhead line. Drag the line in the editor's ruler to scrub.
- In playback, a change to a clip's notes ends the notes of that clip that sound. Each plays again from its next start.

### Add Notes

1. Double-click an empty part of a lane, inside a MIDI clip. A note appears in that lane, is selected alone, and sounds for a moment.

- The note starts at the grid line at or before the pointer and is one step of the grid long. Zoom the editor in for a finer grid.
- Hold `Cmd` to start the note at the frame nearest the pointer instead, between the grid lines.
- A double-click inside another MIDI clip of the track adds the note to that clip, which becomes the open one.
- The note plays the [instrument](#instruments) chosen at the right of the notes.
- A note that would run past its clip's end is cut off there.
- A new note has velocity 100. After you [drag a bar](#change-a-notes-velocity) in the **Velocity** lane, new notes get the velocity of the note you dragged.
- That velocity lasts while the project is open. It is not saved with the project.
- Nothing is added outside the MIDI clips, or in a looped clip.
- The first click of the double-click moves the playhead there, as any click on a lane does.
- **Undo** takes the note away.

### Select Notes

1. Click a note in the clip editor. It turns blue: it is selected, and no other note is. It sounds until you let the button go.
2. Hold `Cmd` and click another note. It is selected too.
3. Drag from an empty part of a lane. A rectangle follows the pointer, and the notes it touches turn blue.
4. Let the button go. Those notes are selected, and no others.

- `Cmd`+click on a selected note takes it out of the selection, and the note does not sound. `Shift`+click adds a note and never takes one out.
- Hold `Shift` or `Cmd` as you press, then drag the rectangle, to add its notes to the selected ones.
- A rectangle selects notes in every MIDI clip of the track. The playhead stays where it is.
- A rectangle ends at the edges of the note area. The editor does not scroll while you drag.
- Press `Esc` before you let the button go to give the rectangle up. The selection stays as it was.
- Click an empty part of a lane to select no note. With `Shift` or `Cmd` held, the selected notes stay.
- A click on a note of another MIDI clip of the track makes that clip the open one. Its name is at the editor's top left, and its notes are the bright ones.
- A click on a note's bar in the **Velocity** lane selects as a click on the note does, with `Cmd` or `Shift` too. The note sounds for a moment when you let the button go, unless `Cmd` took it out of the selection.
- Selecting a note deselects the clip or the track that was selected. [Track Devices](#track-devices) show the notes' track.

### Move Notes

1. [Select](#select-notes) the notes to move. For one note, skip this step.
2. Drag one of them: sideways to move the notes in time, up or down to move them to other keys. All the selected notes are drawn where the drag has them, and the note you drag sounds at the key it is on.
3. Let the button go. The notes stay there.

- A note that was not selected is selected alone when you press it, and moves alone.
- In time, the note you drag goes to the grid line nearest to where you take its start. The other notes keep their distance from it.
- A note that starts between grid lines stays there in a drag straight up or down.
- The selected notes move as one, and a note stays inside its clip. They all stop where one of them reaches its clip's start or end, or the highest or lowest key.
- Notes selected in several clips move together, each inside its own clip.
- The editor does not scroll while you drag. Turn the wheel during the drag to bring other keys under the pointer.
- Press `Esc` before you let the button go to leave the notes where they were.
- **Undo** puts back the notes of one drag.
- With `Cmd` or `Shift` held, a press changes the selection, and a drag moves nothing.
- A selection with a note of a looped clip can't be moved.

The arrow keys move the selected notes too, after a press in the note area or the **Velocity** lane has selected them.

1. Press `Left` or `Right` to move the notes one step of the grid, or `Up` or `Down` to move them one key.
2. Hold `Shift` and press `Left` or `Right` to move them a bar, or `Up` or `Down` to move them an octave.

- A note between grid lines keeps its place between them.
- The notes move as one here too, and stop together. A step with less room than it asks for takes them as far as they can go.
- Each press is one step for **Undo**. So is each repeat of a key that is held down.
- After `Up` or `Down`, the first of the selected notes sounds at its new key for a moment.
- The editor scrolls after notes that a key takes out of view, by as little as shows all the selected notes again.
- It stays where it is when the selected notes span more keys, or more time, than it shows.
- While the editor [follows](user-guide.md#follow-the-playhead) the playhead, it scrolls its keys after the notes and leaves the time to the playhead.
- While you hold a press in the note area or on a bar of the **Velocity** lane, the arrow keys move nothing.

### Copy Notes

To repeat notes right after themselves:

1. [Select](#select-notes) the notes.
2. Press `Cmd+D`, or choose **Edit → Duplicate**. The copies are selected, so press it again to go on with the pattern.

- The copies start a whole number of grid steps later. A pattern that ends with a rest shorter than a step keeps its rhythm.

To put copies anywhere in the same clip:

1. Select the notes.
2. Hold `Option` and drag one of them. The notes stay, and the copies are drawn where the drag has them.
3. Let the button go, with `Option` still down. The copies are selected.

- Without `Option` as you let the button go, the notes are moved instead. You can press or release it at any point of the drag.
- The copies keep to the grid and to their clips as [moved notes](#move-notes) do. `Esc` gives the drag up.

To put them elsewhere, or in another clip:

1. Select the notes, and press `Cmd+C` to copy them or `Cmd+X` to cut them.
2. For a clip of another track, double-click that clip to open it.
3. Click a lane where the notes should start. The playhead moves there.
4. Press `Cmd+V`. The first of the notes starts at the playhead, each on its own key, and they are selected.

- With no MIDI clip of the open clip's track at the playhead, **Paste** does nothing.
- During playback the notes go to the grid line nearest to the playhead.

All copies keep the velocities and [instruments](#instruments) of their notes. A copy that would run past its clip's end is cut off there, and one that would start past it is left out. Notes that are there already stay. **Undo** takes back one of these at a time.

### Resize Notes

1. Point at the left or right end of a note. The cursor turns into a double arrow.
2. Drag the end to make the note longer or shorter. The same end of every selected note moves as far, and their other ends stay.
3. Let the button go.

- The end you drag goes to the grid line nearest to where you take it.
- No note gets shorter than one step of the grid. A selection with a note that short already can only get longer.
- The selected notes change as one. They stop getting longer where one of them reaches its clip's start or end.
- Each end is 6 pixels wide. A note narrower than 18 pixels has less on the left, and one narrower than 12 has only its right half: zoom in to grab the left end.
- A note that was not selected is selected alone when you press an end of it, and changes alone.
- Press `Esc` before you let the button go to leave the lengths as they were.
- **Undo** puts back the lengths of one drag.
- A selection with a note of a looped clip can't be resized.

### Change a Note's Velocity

1. [Select](#select-notes) the notes to change. For one note, skip this step.
2. Drag the bar of one of them in the **Velocity** lane: up for louder, down for quieter. All the selected notes' bars follow, and the lane's left column shows the velocity of the note you drag.
3. Let the button go. The notes have the velocities their bars show, and the note you dragged sounds for a moment at its new velocity.

- A note that was not selected is selected alone when you press its bar, and changes alone.
- The top of the bar you drag follows the pointer: a pixel is about 2.6 units of velocity.
- A velocity goes from 1 to 127. Each selected note stops there alone, and the others go on.
- Until you let the button go, a drag back gives the notes that stopped their differences again.
- Only the way up or down counts. A drag sideways changes nothing.
- Press `Esc` before you let the button go to leave the velocities as they were. No note sounds then.
- **Undo** puts back the velocities of one drag.
- Notes you [add](#add-notes) next get the velocity of the note you dragged.
- With `Cmd` or `Shift` held, a press changes the selection, and a drag changes nothing.

### Instruments

The project's instruments are listed at the right of a MIDI clip's notes, each with its colour, number and name. **0 Device's Own** is the instrument of the track's **μZX Instrument** itself. The others belong to the project, and every track can play them.

1. Click **+** over the list. A copy of the chosen instrument is added to the project, and is the chosen one.
2. Set its knobs in **μZX Instrument** in [Track Devices](#track-devices), which shows the chosen instrument.
3. Select notes and click **To Notes**. They get the instrument's colour and play it.
4. Click **To Clip** to give the chosen instrument to the clip. Its notes without an instrument of their own play it, and its row says **clip**.

- A new note gets the chosen instrument.
- A press on a note chooses the note's instrument, so the device shows the knobs of what you hear.
- Double-click a name to rename the instrument. A right click has **Rename** and **Delete**.
- The notes and clips of a deleted instrument lose it: a note then plays its clip's, and a clip the device's own. **Undo** brings all of it back.
- To give a note its clip's instrument again, choose the clip's and click **To Notes**. In a clip that has an instrument, no note can play the device's own.
- A note keeps the instrument it started with. In playback a change is heard from the note's next start.
- A project holds up to 127 instruments. A changed knob changes every note that plays the instrument, on any track.
- An editor too narrow for the list shows the notes without it. A track without **μZX Instrument** has nothing to choose.

### Delete Notes

1. [Select](#select-notes) the notes to delete.
2. Press `Delete` or `Backspace`. The selected notes are gone, in every clip that had one.

- Double-click a note to delete that note alone.
- **Undo** brings back the notes of one `Delete` or one double-click.
- With no note selected, `Delete` deletes the selected clip, track or device. A clip you opened stays selected until you select a note.

## Track Devices

The panel at the bottom of the window shows the devices of one track: its plugin chain, such as the AY chip. Click **+** between device slots to insert a new plugin.

- Select a track to see its devices. Selecting a clip, or opening one in the clip editor, shows the devices of the clip's track.
- Selecting notes in the clip editor shows the devices of their track.
- With none of these selected, the panel keeps the track it showed last.

**MIDI to PSG** turns MIDI notes into notes for the first AY chip after it on the track, at that chip's clock: set the clock in the AY chip, never in MIDI to PSG. With **Project tuning** on, as in a new MIDI to PSG, it plays in the project's tuning and key, set by the two boxes at the left end of Studio's transport bar, and follows them when they change. Turn it off to play the plugin's own **Tuning preset** instead; while Project tuning is on, the box shows the project's and can't be changed. In a project saved by an earlier version, Project tuning is off, so the project sounds as it was saved. Equal temperament and the just intonations are computed for the chip's clock, so they stay in tune on any clock. A tracker table plays its own periods, made for one clock; when the chip runs at another, the panel shows how far every note sounds off, such as `⚠ Pentagon @ ZX Spectrum +23¢`. Set the chip's clock to the table's to play the table as written.

MIDI to PSG plays the notes of every MIDI channel on the chip's three channels, several notes of one MIDI channel too. Velocity sets a note's volume, then polyphonic aftertouch, or channel pressure on channels 2 to 16.

The pitch wheel bends the notes of its channel. It bends up to two semitones on channel 1, where a keyboard plays, and up to 48 on channels 2 to 16. Both depths are those of MPE (MIDI Polyphonic Expression). There each note plays on a channel of its own, from 2 to 16, with its own bend and pressure. A clip in MPE mode plays so.

When more than three notes sound, the ones with the highest priority play, and among equals the newest:

- A note's priority is its MIDI channel's number, or the value of controller 86 on that channel.
- A note that lost its place comes back when a chip channel frees: on that channel, as far into its envelope as it got.
- A note stays on its chip channel while it plays.
- Controller 10 (pan) on a MIDI channel puts its notes on the chip channel nearest to that place in the AY chip's **Layout**. They play nowhere else: of the notes that ask for one chip channel, the one with the highest priority plays. Notes without a pan play on the chip channels left.
- A clip in MPE mode needs **μZX Instrument** before MIDI to PSG for its newest notes to play. Alone, MIDI to PSG ranks the clip's notes by the channels they were dealt.

Controllers on a MIDI channel set how its notes sound. A switch is on from 64 and off below, so a button or the upper half of a knob turns it on. Controllers 80, 81 and 82 switch the tone, noise and envelope, and controller 2 is the noise's pitch, two values to a semitone, from the lowest noise at 0 to the highest at 120. Controller 85 is a switch that makes the channel's notes drive the chip's envelope: their pitch is the envelope's pitch, whatever its shape. A triangle takes two of the envelope's periods to repeat, so it gets half the period a sawtooth has at the same note. With the tone off as well, such a note takes no chip channel and only moves the envelope under the other notes; with its envelope on, it is a buzzer by itself, and moves the envelope only while it has a chip channel. A note that drives the envelope lets it run on; controller 83 on its channel, from 64, restarts the envelope, with a note or inside one.

Controller 70 picks the envelope shape, restarting the envelope when the shape is another. The eight shapes share the controller's range:

| Controller 70 | Shape | |
| --- | --- | --- |
| 0–15 | Triangle | `/\/\` |
| 16–31 | Triangle, falling first | `\/\/` |
| 32–47 | Sawtooth | `////` |
| 48–63 | Sawtooth, falling | `\\\\` |
| 64–79 | Attack | `/‾‾‾` |
| 80–95 | Decay | `\___` |
| 96–111 | Attack, then silent | `/___` |
| 112–127 | Decay, then full | `\‾‾‾` |

Controller 22 sets the envelope's pitch apart from its note's, a semitone a step: 64 is the same pitch, 52 an octave under it. Controller 54 adds up to a semitone in fine steps.

**μZX Instrument** before MIDI to PSG makes each note of a tone, a noise and the chip's envelope, and shapes it with amp and pitch envelopes and with [modifiers](#move-parameters-with-modifiers), such as an LFO. It sends each note on a MIDI channel of its own, from 2 to 16, so every note of a chord has its own pitch.

The box at the top of the device chooses the instrument whose knobs it shows: the device's own, or one of the project's [instruments](#instruments). A note played by hand plays that one. Controller 103 on a note's channel, sent before the note, chooses another by its number, 0 being the device's own.

The box beside it sets whether the instrument's notes sound together or [one at a time](#play-one-note-at-a-time), and **Glide** the slide between them.

An instrument has up to four **Layers**, and a note plays all of them, each on a chip channel of its own. A new instrument has one.

- Click a layer's number to show its controls. **+** adds a copy of the layer that is shown, moved by the same modifiers, and **−** removes it. The first layer stays.
- **Pan** is the place of the chip channel the layer plays on: **L**, **C** or **R** in the AY chip's **Layout**. With **–**, as in a new instrument, it plays on any that is free.
- For a fifth over every note, click **+** and set **Pitch** of the new layer's tone to 7.
- For a bass drum on both sides, choose **L** in **Pan**, click **+**, and choose **R** for the new layer. The centre stays free.
- The modifiers are the instrument's, and each can move any of the layers. Everything else is the layer's own, its **Level** included.
- A layer with no oscillator on takes no chip channel. Neither does one whose **Amp** envelope has ended, or whose **Level** [steps](#draw-steps) have ended at 0.
- The chip has three channels, so a note of three layers is all of it. When there are too few, the newest note's layers play first, and of one note the first layer. So it is with two layers on one place.

**Tone**, **Noise** and **Envelope** share their layer's one chip channel, each with an **On** button. A new instrument is a tone alone.

| Control | What it does |
| --- | --- |
| **Pitch** of Tone and Envelope | Moves it up or down from the note, in whole semitones |
| **Detune** of Tone and Envelope | Adds up to 100 cents, a semitone, up or down to its **Pitch** |
| **Pitch** of Noise | The noise from the lowest, 0, to the highest, 60 semitones up, whatever key is played |
| **Period** of Noise | Moves the noise from its pitch in steps of the chip's period, 1 to 31: up in number is lower in sound |
| Shape of Envelope | One of the eight shapes in the table above. The box draws it, and its menu has the names |
| **Restart** | Each note starts the shape anew. Unlit, the envelope runs on from note to note |
| **A**, **H**, **D**, **S**, **R** of Amp and Pitch | The attack, hold, decay, sustain and release of that envelope. For the hold it stays at its top |
| **One-Shot** of Amp and Pitch | The envelope plays to its end, however long the key is held. From **S** it goes on to the release at once |

- For a drum, turn **Noise** on and give **Pitch** a short **D** with some **Depth**. To have it sound the same on every key, see [Follow the Keys or Not](#follow-the-keys-or-not).
- For a drum as long on a short note as on a long one, light **One-Shot** of **Amp**. Set its **S** to 0 and its **D** to the drum's length.
- For a buzzing bass, turn **Envelope** on and set its **Pitch** to -12. For the envelope alone, turn **Tone** off.
- For a thicker sound, click **+** and give the new layer's tone a **Detune** of a few cents.
- To have a tone and its envelope beat against each other, set **Detune** of the tone. The chip has few pitches for an envelope, so a small **Detune** of its own can change nothing.
- The **Pitch** envelope moves the tone and the envelope together, and not the noise.
- The chip has one noise and one envelope. When several notes or layers use them, the one with the highest priority sets them for all.
- The controllers above, sent to the instrument on a note's channel, replace what these controls say, in all of the note's layers. Controller 22 adds to the envelope's **Pitch**.
- Controller 10, the pan, leaves a layer that has a **Pan** where it is. It places the first of the layers on **–**.

**Frames** at the top of the device shows the chosen layer frame by frame, 50 a second, beside its knobs. There you draw [steps](#draw-steps), as in a tracker's sample or ornament.

**Modifiers** has the instrument's LFOs, extra envelopes and what else [moves its parameters](#move-parameters-with-modifiers) while a note sounds. Click one to open it right of the knobs, and again to close it. **+** adds one. The name of one that moves nothing yet is dimmed.

The controllers above still go to the instrument on the channel the notes are played on, and apply to those notes.

You can automate the parameters of the first layer of the device's own instrument, its voice mode and its **Glide**. The other layers, the modifiers and the project's instruments have no automation. A note takes their values as it starts, and an audio buffer can pass before a change in a curve arrives. Put a change that a note must have a little before the note.

The instrument plays up to fifteen notes at once and leaves it to MIDI to PSG which three sound. With **MPE** lit, every note has the same priority, 64, whatever its channel: when more than three sound, the newest play.

- Of notes that start together, the higher count as the newer: of a chord of four, the lowest note waits.
- A note that fades after its key is let go gives way to held notes of its priority, with MPE lit or not.
- Controller 86 on a channel gives its notes another priority.
- Where playback starts inside more than three notes, or a loop turns there, the three highest play. Over three that sound there, a note that starts right there waits for one to end. It can be heard for 1/50 of a second first.

**MPE** in μZX Instrument's title bar sets whether the instrument reads the MIDI channels it is played on as MPE. The button is lit in a new instrument. Click it to turn MPE off, and again to turn it on.

- **Lit**, a pitch wheel on channels 2 to 16 bends the notes of its own channel, by up to 48 semitones. So a MIDI clip or an MPE controller bends each note on its own. The wheel on channel 1, where a keyboard plays, bends every note by up to two semitones, a chord whole.
- **Unlit**, every channel is an ordinary one: its wheel bends its own notes and no others, by up to two semitones. Turn MPE off for a keyboard that plays on a channel other than 1: lit, its wheel bends up to 48 semitones.
- A MIDI clip plays its notes either way. Unlit, a pitch bend of a note in the clip comes out 24 times too small.
- **Unlit**, a note's priority is its channel's number: the notes of a higher channel play first, and of one channel's notes the newest.
- A wheel bends the notes that are held. A note that fades after its key is let go keeps the bend it had.
- A keyboard that sends its pitch bend sensitivity (RPN 0) sets the depth of its wheel: unlit on any channel, lit on channel 1. Lit, channels 2 to 16 keep their 48 semitones, which a MIDI clip's bends are written for. Set an MPE controller's bend range to 48. A depth lasts until the button is clicked or the project is opened again.
- Clicking the button ends the notes that sound. **Undo** switches it back.
- A project saved by a version without the button opens with it lit.

**PSG output channels** in the device's menu are the four MIDI channels MIDI to PSG sends the chip's controllers on; set them to the AY chip's **MIDI channel range**. No MIDI on any channel passes through MIDI to PSG.

**Track → Render to Audio** renders the selected track to a WAV. When the render succeeds, Studio adds and selects a new audio track and mutes the source. **Undo** removes the new track and restores the source's previous mute state. Choose **Cancel** in the progress window to discard the render and keep the source as it was.

**Track → Render to PSG** renders what the selected track's MIDI to PSG tells the chip, as register writes at 50 frames a second. It is available when the selected track has MIDI to PSG. When the render succeeds, Studio writes a `.psg` file named after the track into the project's Renders folder (a folder named after the project with `.Renders` at its end, beside the `.uzx` file), adds and selects a new track with the rendered PSG clip and an AY chip at the clock the notes were tuned for, and mutes the source. **Undo** removes the new track and restores the source's previous mute state; the file stays. **Cancel** in the progress window discards the render.

<!-- guide-figure:studio-devices -->
![Studio track device chain](images/user-guide/studio-devices.png)

Track Devices show the selected track's devices, including the AY chip emulator.
<!-- /guide-figure:studio-devices -->

### Play One Note at a Time

An instrument for a bass or a lead can play one note at a time, with slurs and slides between its notes.

To slide from one note of a clip to the next:

1. In the box beside the instrument's name in **μZX Instrument**, choose **Legato**.
2. Drag **Glide** to the time a slide takes, such as 0.1 s.
3. In the note editor, drag the right edge of the first note past the start of the second. The second goes on with the sound of the first, and the pitch slides to it.

| Mode | What a new note does |
| --- | --- |
| **Poly** | Sounds beside the others, as in a new instrument |
| **Mono** | Ends the note before it, held or fading, and starts anew |
| **Legato** | Is slurred while another key is held: the sound goes on, at the new note's pitch and velocity. No envelope and no modifier starts again. With no key held, it is as in Mono |

- When the key of a slurred note is let go, the key that is still held has the sound back. In **Mono** it stays silent.
- In **Mono** the pitch glides from any note that still sounds. In **Legato** only slurred notes glide. Notes that meet without an overlap each start anew.
- Each instrument has its own mode: a bass in **Mono** ends no note of the lead on its track.
- Of notes that start together, the highest plays. So it is where playback starts inside several notes.
- With **S** of **Amp** at 0, the sound dies away under a slur, and notes slurred after that are silent. Give it some **S** for a line of slurs.
- When more than three notes sound, a slurred one counts as old as the note it began with. It reaches four octaves from that note.

### Draw Steps

Steps set a layer's value frame by frame: a drum's level, an arpeggio, a burst of noise at a note's start.

1. Click **Frames** at the top of **μZX Instrument**. The lanes of the chosen layer open right of its knobs.
2. Drag across a lane. Each frame you pass gets a step at the pointer's height, and its value is shown in place of the lane's name.
3. In **Tone**, **Noise** and **Env**, click a frame to turn the oscillator on or off there, or drag to give more frames the same.
4. Right-click a step and choose **Loop from Here**, then another and choose **Loop to Here**. The steps between them repeat while the key is held.
5. Draw right of the yellow line, under **Release**, for what plays once the key is let go.

| Lane | What a step sets |
| --- | --- |
| **Level** | The chip's volume, 0 to 15. The **Amp** envelope and the velocity still shape it. Steps that end at 0 end the layer's sound |
| **Pitch** | Semitones up or down for the whole layer. It adds to the **Pitch** envelope and the modifiers |
| **Tone**, **Noise**, **Env** | The oscillator on or off, in place of its **On** button, which says **Steps** then. An envelope that comes on restarts, unless **Restart** is unlit |
| **N Pitch**, **E Pitch** | Semitones up or down from the **Pitch** of the noise or the envelope |
| **E Shape** | The envelope's shape, in place of the one chosen, drawn as the envelope goes. From the bottom of the lane to its top they are in the order of their [table](#track-devices) |
| **Pan** | The layer's place, instead of its **Pan** buttons. From the bottom of the lane to its top: left, centre and right. Click a step on the place it has to set it to **–**, any free chip channel, which shows as an empty frame |

- The bars are what the chip gets from a test note, C4 at full velocity. Pale bars are not heard, as their oscillator is off or the envelope sets the level.
- The light lines are the steps, where they play. Grey ones are steps that repeat, or the last one that stays.
- The yellow line is where the test note's key is let go. Drag its mark on the ruler to see a shorter or longer note.
- Without a loop, the last step before the yellow line stays until the key is let go.
- A lane with nothing drawn under **Release** goes on as if the key were still held.
- Drag past a pitch lane's edge for more than it shows, up to 48 semitones, or 60 for the noise.
- **Frames per Step** in the right-click menu makes every step of the lane longer. **Steps Add Up** adds each step to those before it, so −1 in a loop is a slide down.
- **End Here** removes the steps after this one, and **Clear Steps** all of the lane's. **Clear Release** removes only those under **Release**.
- Steps go before a controller sent to the instrument for the same switch or shape.
- A lane holds up to 64 steps. **Undo** takes back a whole drag. A change is heard from the next note.

### Move Parameters with Modifiers

A modifier moves the instrument's parameters while a note sounds. An LFO on the pitch is a vibrato, and on the level a tremolo. Each note has its own, starting with the note.

To give an instrument a vibrato that the mod wheel brings in:

1. In **Modifiers** of **μZX Instrument**, click **+** and choose **LFO**. It opens right of the knobs.
2. In **Add Target**, choose **All Layers: Pitch**. The LFO bends every note a semitone up and down.
3. Drag the **Amount** for a deeper or a shallower bend, and set the **Rate**. **Delay** makes it start later in the note.
4. Click **+** in **Modifiers** and choose **Mod Wheel**.
5. Click **LFO 1**, and in **Scaled by** choose **Mod Wheel**. The vibrato is now as deep as the wheel is up.

To start from the parameter instead, right-click its knob, button or box and choose a modifier under **Modulate by**. One that is there already is ticked and opens; a new one is added.

| Modifier | What it gives |
| --- | --- |
| **ADSR** | An envelope from 0 to 1, with the knobs and the **One-Shot** of **Amp** |
| **LFO** | A [wave](#shape-an-lfo) between −1 and 1, **Rate** times a second, from **Delay** seconds into the note |
| **Velocity**, **Pressure** | How hard the note is struck, or its key held down: 0 to 1 |
| **Key** | How many octaves the key is above C4. Below C4 it is less than 0 |
| **Timbre** | Controller 74 of the note: −1 to 1, and 0 in the middle |
| **Mod Wheel** | Controller 1 of the note's channel: 0 to 1. With **MPE** lit, the wheel on channel 1 is for every note |

A parameter moves from where its knob is, by the **Amount** times what the modifier gives. A violet arc on the knob shows from where to where, for its modifiers and its [steps](#draw-steps) together.

Four kinds of target work in their own way:

- **Level** is only ever lowered. At 50%, half of it is gone when the modifier is at its lowest, and none at its highest. Below 0% it is the other way round.
- **On** of an oscillator is set by the modifier in place of the button, which says **Mod** then. At 50% the oscillator is on while the modifier is in the upper half of its range, and at −50% while it is in the lower.
- **Shape** is chosen by the modifier from the eight, in the order of their [table](#track-devices). At 7 the modifier's highest is the last of them.
- **Pan** is moved by whole places, from **C** if it is on **–**. A square LFO at 1 swings a layer on **C** right and left. The buttons of the places it reaches have a violet border.

More about modifiers:

- One modifier can have many targets, and one target many modifiers. The tooltip of a knob or a button names what moves it.
- The knobs of an ADSR and an LFO are targets too: an ADSR sent to **LFO 1: Rate** makes the LFO faster. An LFO's boxes and **Bipolar** are not, nor are **One-Shot** and **Restart**.
- **Scaled by** takes the amount from none, at the other modifier's lowest, to all of it, at its highest.
- **×** beside a target takes it off. The bin beside the modifier's name removes the modifier, and its targets go back to their knobs. **×** in the corner only closes it.
- Double-click an **Amount** for the one it started with.
- The velocity and the pressure set a note's level without a modifier too.
- An instrument has up to eight modifiers, one at most of each kind that has no knobs, and up to 64 targets for all of them.

### Follow the Keys or Not

The tone and the envelope play the key that is struck, and the noise is the same on every key. The **Key** modifier changes that:

- For a tone of one pitch, right-click its **Pitch**, choose **Modulate by → Key** and set the **Amount** to −12 st. Every key now plays C4, moved by the **Pitch** knob. The envelope's **Pitch** works alike.
- For a noise that goes up with the keys, send **Key** to the **Pitch** of the noise by 12 st. The knob is then its pitch at C4.
- An amount in between follows the keys in part: at −6 st, a tone moves half as far as they do.

### Shape an LFO

A new LFO is a sine that starts with each note. Two boxes and a button beside its knobs change that.

The first box is the wave:

| Shape | How one cycle goes |
| --- | --- |
| **Sine**, **Triangle** | Up from 0 and back |
| **Ramp Up**, **Ramp Down** | Straight from one end to the other, then a jump back |
| **Exp Up**, **Exp Down** | The same, fast at first and then slower |
| **Square** | The top for half of the cycle, then the bottom |
| **Random** | One value, and another in the next cycle |

The second box is when it starts and how long it goes on:

| Trigger | What a note does |
| --- | --- |
| **Note** | Starts the wave anew |
| **Free** | Joins the wave where it is: it runs on with the song, the same for all notes |
| **Once** | Plays one cycle. After it the LFO gives 0 |
| **Hold** | Plays one cycle. After it the LFO stays where the cycle ended |

**Bipolar** is lit for a wave between −1 and 1, which moves a parameter to both sides of its knob. Unlit, the wave is between 0 and 1, and moves it to one side only.

- For a pitch that falls in at a note's start, choose **Exp Down** and **Once**, and turn **Bipolar** off.
- For a value that differs from note to note, choose **Random** and **Hold**.
- **Random** is the same each time the song plays.
- **Restart** is the one control no modifier moves. A change is heard from the next note.

## AY Chip

The AY chip works as in the Player (see [AY Chip and Level Meter](user-guide.md#ay-chip-and-level-meter)), with a title bar: it turns the chip on or off (`⏻`) and has a menu (`☰`) with the scope settings and the chip's MIDI channels.

Each channel also has a **Timers on A/B/C enable** parameter, which you can automate to turn the channel's timer effects off. The channel's volume and pitch then play as the tune's frames have them, and the stopwatch in its scope dims.

## Keyboard and Mouse

The keys and gestures in the User Guide's [Keyboard and Mouse](user-guide.md#keyboard-and-mouse) work in Studio too, except stepping with `Left` / `Right` and `Option+Left` / `Option+Right`, and Viz mode with `F`, `V` and `S`, which only the Player has. Studio adds these.

### Keyboard

The zoom keys, `Z` among them, act on the timeline, not on the clip editor.

| Key | Action |
|-----|--------|
| `Z` | Zoom to Selection |
| `Cmd+I` | Import PSG files, TAYM files or tracker modules: one goes on the selected track, several on new tracks |
| `Cmd+N` | New project |
| `Delete` or `Backspace` | Delete the selected notes, clip, track, or device |
| `Cmd+D` | Repeat the notes selected in the clip editor right after them |
| `Cmd+C` / `Cmd+X` | Copy / cut the notes selected in the clip editor |
| `Cmd+V` | Paste the notes at the playhead, in the clip editor |
| `Left` / `Right` | Move the notes selected in the clip editor one grid step earlier / later |
| `Up` / `Down` | Move the notes selected in the clip editor one key up / down |
| `Shift+Left` / `Shift+Right` | Move them one bar earlier / later |
| `Shift+Up` / `Shift+Down` | Move them one octave up / down |
| `Cmd+T` | Add track |
| `Cmd+,` | **Audio Settings...**, with the MIDI ports |
| `Esc` | Also closes the Plugins window. While a rectangle, notes, an end of a note or a **Velocity** bar are dragged in the clip editor, gives the drag up |

### Mouse and trackpad

| Gesture | Where | Action |
|---------|-------|--------|
| Click | Clip header | Select the clip, leaving the playhead where it is |
| Double-click | PSG clip or MIDI clip, its header or its body | Select the clip and open it in the clip editor, with the whole clip in view |
| Drag | The strip above the clip editor | Make the clip editor taller or shorter |
| Wheel or swipe | Clip editor's ruler, curve area, **Velocity** lane or bottom scroll bar | Scroll the clip editor sideways |
| Wheel | Clip editor's keys, note area or the scroll bar beside it | Scroll the keys up or down |
| `Option`+wheel | Clip editor's keys, note area or the scroll bar beside it | Make the keys taller or shorter |
| Click or drag | Scroll bar right of the clip editor's notes | Scroll the keys up or down |
| Right-click | Clip editor's keys or note area | How the keys and note lanes look |
| Sideways swipe, or `Shift`+wheel | Clip editor's note area | Scroll the clip editor sideways |
| `Cmd`+wheel, or pinch | Clip editor's ruler, curve or note area, **Velocity** lane, or bottom scroll bar | Zoom the clip editor around the pointer |
| Click or drag | Clip editor's ruler or bottom scroll bar | The same as on the timeline's, for the clip editor's view. This ruler has no right-click menu |
| Drag the playhead line | Upper half of the clip editor's ruler, or its curve area | Pause and scrub |
| Click | The band of another PSG clip, in the clip editor's curve area | Select that clip and open it, leaving the editor's view as it is |
| Click | A note, in the clip editor | Select it alone. It sounds while the button is down. A note of another MIDI clip of the track also makes that clip the open one |
| `Cmd`+click | A note, in the clip editor | Add it to the selected notes, or take it out |
| `Shift`+click | A note, in the clip editor | Add it to the selected notes |
| Click | A bar, in the clip editor's **Velocity** lane | Select the bar's note, as a click on the note does. `Cmd` and `Shift` work as on a note. The note sounds for a moment after the click, unless `Cmd` took it out of the selection |
| Drag up or down | A bar, in the clip editor's **Velocity** lane | Make the selected notes louder or quieter. The lane's left column shows the velocity of the note you drag, which sounds for a moment when you let go |
| Click | An empty part of a lane, in the clip editor's note area | Move the playhead there, and select no note. With `Shift` or `Cmd`, the selected notes stay |
| Drag | An empty part of a lane, in the clip editor's note area | Select the notes in the rectangle. With `Shift` or `Cmd`, add them to the selected ones |
| Double-click | An empty part of a lane inside a MIDI clip, in the clip editor's note area | Add a note there, one grid step long. With `Cmd`, between the grid lines |
| Drag | A note, in the clip editor | Move the selected notes in time and to other keys. The note you drag sounds at the key it is on |
| `Option`+drag | A note, in the clip editor | Leave the selected notes where they are, and put copies where the drag ends |
| Drag | The left or right end of a note, in the clip editor | Make the selected notes longer or shorter, at that end |
| Double-click | A note, in the clip editor | Delete it |
| Click or drag | The keys left of the notes, in the clip editor | Play the keys under the pointer with the chosen instrument, while the button is down |
| Click | An instrument beside the notes, in the clip editor | Choose it: the device shows it, and new notes get it |
| Double-click | An instrument beside the notes, in the clip editor | Rename it |
| Right-click | An instrument beside the notes, in the clip editor | Rename or delete it |
| Drag | A lane of **Frames**, in μZX Instrument | Draw the layer's [steps](#draw-steps) |
| Click or drag | The **Tone**, **Noise** or **Env** lane of **Frames** | Turn the oscillator on or off in those frames |
| Right-click | A lane of **Frames** | The steps' loop and speed, and clearing them or their release |
| Drag | The ruler of **Frames** | Move where the test note's key is let go |
| Wheel | Tracks | Scroll tracks vertically; a sideways swipe scrolls the timeline |
| Right-click | Knob, slider, or switch | MIDI mapping: learn a controller, pick a CC, or clear it. In **μZX Instrument** also [**Modulate by**](#move-parameters-with-modifiers) |
| Click | The tuning or the key, the two boxes at the left end of the transport bar | Pick the project's tuning or key |
| Click | Automation Read or Write, the two buttons right of the position in the transport bar | Turn reading or writing automation on or off |
| Double-click | Track name | Rename |
| Drop `.psg` files | Anywhere in the window | Add each on a new track |
