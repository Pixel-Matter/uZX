# μZX User Guide

<img src="images/screenshots/cover.png" width="630" alt="μZX Player: see what the chip plays">

μZX Player plays AY-3-8910 / YM2149 chip music and shows what the chip plays. μZX is pronounced “musics”; it is also written uZX, muzx, muzix or musix. This guide covers the Player and the Tuning Tables window it opens. To download and install the Player, see [Installation](installation.md): a disk image on macOS, an installer on Windows, a script on Linux. **Help → User Guide** opens this guide in your browser, even offline. To look for a newer version, choose **Help → Check for Updates...**; on macOS it is in the app menu, under **About**.

This guide is also [on the web](https://pixelmatter.org/uZX/), a page per chapter, and [one PDF](https://pixelmatter.org/uZX/uZX-Player-User-Guide.pdf). Both are for the latest published version of the Player.

**μZX Studio**, an editor for writing AY music, is in development and not part of the Player 1.0 release. It has a [guide of its own](studio-guide.md).

- [Quick Start](#quick-start)
- [Concepts](#concepts)
- [Play a Tune](#play-a-tune)
- [See What the Chip Plays](#see-what-the-chip-plays)
- [Change the Sound and Keep It](#change-the-sound-and-keep-it)
- [Render a Video](#render-a-video)
- [Explore Tuning Tables](#explore-tuning-tables)
- [Window Reference](#window-reference)
- [Keyboard and Mouse](#keyboard-and-mouse)
- [File Formats](#file-formats)
- [If Something Goes Wrong](#if-something-goes-wrong)

## Conventions

- Keys are named as on a Mac. On Windows and Linux, `Cmd` is `Ctrl` and `Option` is `Alt`.
- **File → Open...** means the **Open...** item of the **File** menu.
- On a Mac, `Ctrl`+click works as a right-click.
- The screenshots show the macOS app with two of the Player's demo tunes: Chocolate Chip by Megus, and Virtualism by nIkO and Pator.

## Quick Start

![μZX Player](uzx-player.gif)

1. Drop a `.psg` file, a `.taym` file or a tracker module onto the window. The tune's notes appear on the timeline. If you have no file at hand, pick a tune under **File → Open Demo**.
2. Press `Space`. The tune plays, and the view follows the playhead. Press `Space` again to pause.
3. Press `F` for [Viz mode](#fill-the-screen-with-viz-mode), which shows the tune alone on the whole screen. Press `Esc` to leave it.

## Concepts

The rest of this guide uses these terms.

**Chip.** The AY-3-8910 and the nearly identical YM2149 are the sound chips of the ZX Spectrum 128, Amstrad CPC, MSX and Atari ST. A program plays music by writing numbers into the chip's registers.

**Channels A, B and C.** The chip has three channels, each with a square-wave **tone** and a volume. All three share one **noise** generator and one **envelope**, which moves the volume up and down by itself. An envelope that repeats fast enough is heard as a buzzing note of its own.

![Three tones pass through a mixer and a volume each; one noise and one envelope serve all three](images/concepts/chip.svg)

**Clock.** The chip divides its clock to make each pitch, so the same register values sound higher on a faster clock. The ZX Spectrum 128 runs the chip at 1.7734 MHz, its clone the Pentagon at 1.75 MHz, the Atari ST at 2 MHz and the Amstrad CPC at 1 MHz.

**Frame.** Most players update the registers at a steady rate, usually 50 times a second. Each update is a frame, and the rate is written in **fps**, frames per second.

**PSG file.** A recording of the registers, frame by frame. It holds no notes, tempo or key. μZX works those out: see [How μZX detects tempo, tuning and key](detection.md).

**Tracker module.** The tune as its author wrote it in a tracker, with patterns, rows and usually a title. μZX plays the module and keeps the result as frames, like a PSG file's.

**Timer effect.** Register writes made many times within a frame, for sounds such as pulse-width modulation, sync-buzzer and samples. PSG files can't hold them; [TAYM files](#taym-files) can.

**Turbo Sound.** Two AY chips playing one tune together. Some tunes use three chips.

**Track and clip.** Each chip of a tune gets a track. The track holds a **clip** with the chip's frames, and ends in the emulated AY chip that plays them.

**Project.** The tracks, clips and settings together. The Player keeps one for each tune you open, and you can save it as a `.uzx` file.

**Tuning table.** The list of register values a tracker uses for its notes, also called a note table. Trackers have different tables, so the same note can differ slightly in pitch between them.

**Tempo, frames per beat and groove.** A tracker row lasts a whole number of frames, so a beat does too. At 50 fps, a beat of 24 frames is 125 BPM. The **groove** says how the beat's frames are shared out: `6 6 6 6` is even, `7 5 7 5` swings.

![A beat of 24 frames as four rows of 6 frames, and as rows of 7, 5, 7 and 5 frames](images/concepts/groove.svg)

## Play a Tune

### Open a Tune

1. Choose **File → Open...** (`Cmd+O`) and pick a file. Its notes appear on the timeline, a track for each chip.
2. Press `Space` to play.

You can also open a tune in these ways:

- Drop it onto the window. An outline shows that the window will take the file.
- Pick it under **File → Open Recent**.
- Double-click it in Finder, or in the file manager on Windows and Linux: see [Open Tunes from the File Manager](#open-tunes-from-the-file-manager).
- Pick one of the tunes that come with the Player under **File → Open Demo**.
- Give the Player one or more file paths on the command line. If a file is missing or can't be opened, a message names it, and the rest open.

The Player opens `.psg` and `.taym` files, tracker modules, `.mtc` files and `.uzx` projects. [File Formats](#file-formats) lists them all.

**Demo tunes.** The menu groups them by format: **MTC**, **PSG**, **PT3** and **TAYM**. `(TS)` marks a Turbo Sound tune and `(3xAY)` a tune for three chips. They are included by permission of their authors, credited in [CREDITS.md](../resources/demos/CREDITS.md). The Player copies a demo to a `Demos` folder next to its settings, so opening it again brings back your changes, as for any tune.

### Open Tunes from the File Manager

Once installed, the Player opens these files when you double-click them, unless another app already does:

- `.psg`, `.taym`, `.mtc` and `.mct` files
- tracker modules: `.pt3`, `.pt2`, `.pt1`, `.vt2`, `.stc`, `.st1`, `.st3`, `.stp`, `.asc`, `.as0`, `.sqt`, `.psc`, `.psm`, `.gtr` and `.ftc`
- `.uzx` projects

`.txt` modules of early Vortex Tracker are left out, because most `.txt` files are plain text. Open them with **File → Open...**, or drop them onto the window.

**On macOS**, the Player registers these types once it is in **Applications**. To pick it for a type that another app opens:

1. Select a file of that type in Finder and choose **File → Get Info**.
2. Under **Open with**, choose **μZX Player**, then click **Change All...**.

**On Windows**, the [installer](installation.md#installing-on-windows) registers them. The app from the `.zip` registers none. To pick the Player for a type that another app opens:

1. Right-click a file of that type and choose **Open with → Choose another app**.
2. Choose **μZX Player**, then click **Always**. On Windows 10, tick **Always use this app** and click **OK**.

**On Linux**, [`install.sh`](installation.md#installing-on-linux) registers them. To pick the Player for a file, right-click it and choose **Open with**.

- `.asc` and `.stc` are also the extensions of PGP and old OpenOffice files, so some desktops may not take such modules for tunes.
- If the Player is already running, macOS and Windows open the file in it. Linux opens a new Player window.
- If μZX Studio is installed on a Mac, `.uzx` files open there.

### Play the Chips of a Turbo Sound Tune Together

A Turbo Sound tune is often kept as one PSG file per chip, such as `song_1.psg` and `song_2.psg`. To play them together, open them all at once: select them in **File → Open...** or Finder, or drop them together.

Each file gets its own track and AY chip. They replace the open project, and the new one takes the start their names share, here `song`.

If you open only one file of a set, μZX asks whether to open the whole set or that file alone. It recognises a set when:

- the names end in a chip number from 1 to 3, after `_`, `-`, `.` or a space (Vortex Tracker writes `song.1.psg`)
- the files are in the same folder and have the same PSG header
- they have the same number of frames, give or take one

The sound of the chips adds up, so each starts quieter: at −6 dB for two chips and −9.5 dB for three. Together they are no louder than one chip alone. Tracker modules for several chips start the same way.

![A Turbo Sound tune with a track for each chip](images/screenshots/turbo-sound.png)

Virtualism, a Turbo Sound tune. Each of its two chips has its own track, with its notes, controls and scopes.

### Fix a Tune That Plays Too Slowly

Most PSG files don't say what frame rate they were written for, so μZX plays them at 50 fps. A tune written for 100 or 200 Hz then plays two or four times too slowly. To set its rate:

1. In the transport bar, click the number beside **fps**.
2. Pick the rate, such as **200 fps**. The tune plays at the new speed.

Clips that had a rate of their own keep it. The tune keeps its new rate the next time you open it. To change one tune in a project that has several, right-click its clip and choose **Frame Rate**. The other chips of that tune follow.

More about frame rates:

- A PSG file of version 10 or later can state its rate, and μZX uses it. The project takes the rate of the file opened last.
- If the project holds only the clips whose rate you change, the tempo scales with the rate, and the grid still fits the rows. 41 BPM at 50 fps becomes 164 BPM at 200 fps.
- The highest tempo is 300 BPM. Where scaling would pass it, a beat takes twice the frames instead.
- If the project holds other clips too, the clips stay where they start, and the tempo doesn't change.
- A clip whose rate differs from the project's shows a warning, such as `⚠ 50 @ 200 fps`.

### Move Through a Tune

**Jump.** Click the ruler or the tracks to move the playhead there. It lands on the nearest grid line. Hold `Cmd` to land on the nearest frame, or turn off **View → Snap Playhead to Grid** to do so always. `Home` goes to the start of the tune and `End` to its end.

**Scrub.** Drag the playhead line to hear the tune frame by frame. Playback pauses, and the chips hold the frame under the playhead while you keep the button down: tones and noise go on sounding. An envelope or timer effect that starts in that frame starts once and runs on. When you let go, the chips fall silent and playback stays paused.

**Step.** Press `Left` or `Right` to move to the previous or next grid line, or `Option+Left` or `Option+Right` to move by one frame. Hold the key to keep stepping. The steps are also in the **Transport** menu.

- While the tune is stopped, you hear the frame you land on for as long as you hold the key.
  A step past the edge of the view turns the view by a page.
- While it plays, a step only moves the playhead, and the view follows it as [Follow](#follow-the-playhead) says.

**Type a position.** Click the position readout (**pos**) in the transport bar and type where to go: see [Position Formats](#position-formats).

### Loop a Section

The lower half of the ruler is the loop strip.

![The ruler with a loop over two bars](images/screenshots/loop-strip.png)

Drag the upper half of the ruler **(1)** to zoom and scroll, and the loop strip **(2)** to set a loop. Here bars 65 and 66 are looped.

1. Drag along the loop strip over the bars you want. A band shows the range, and looping turns on.
2. Press `Space`. Each time playback reaches the end of the range, it goes back to the start of it. Lines down the tracks mark both ends.
3. To stop looping, press `Cmd+L` or click the **Loop** button in the transport bar. The band dims, and the range stays for the next time.

To change the range:

- Drag one of its edges to move that edge.
- Drag the band itself to move the whole range. Both of its ends must be in view.
- Drag outside the band to set a new range.
- Double-click the strip outside the band to loop what is in view.
- Right-click the ruler and choose **Clear Loop** to put the range back over the whole tune and turn looping off.

Edges snap to the grid, or to single frames while you hold `Cmd`.

More about looping:

- Playback starts from the playhead, wherever it is. From before the range it plays into the loop; from after the range it plays on to the end of the tune.
- If the range covers the whole tune, or one of its ends is out of view, dragging or double-clicking on the band sets a new range too.
- When you double-click, the new range runs between the grid lines in view, or up to the end of the project if that is in view. After `Shift+Z`, which fits the whole tune in the window, a double-click loops all of it.
- A click on the strip moves the playhead, as elsewhere on the ruler. The playhead line can't be dragged from the strip, so you can still grab a loop edge under it.
- Until you set a range, it covers the whole project and grows or shrinks with it. A [tracker module](#tracker-modules) or TAYM file can bring a loop of its own.
- The range, and whether looping is on, are saved with the project.

### Follow the Playhead

During playback the view follows the playhead, unless you turn this off. Click the **Follow** button in the transport bar, press `Cmd+Shift+F` or choose **Transport → Follow**. With it off, the view stays where you put it.

Right-click the button to choose how the view follows. The same choices are in the **Transport** menu and the ruler's right-click menu:

- **Follow by Scroll**, the default, keeps the playhead in the left third of the view and moves the tune under it.
- **Follow by Page** keeps the view still until the playhead reaches its edge, then turns to the next page.

If you scroll during playback, following is suspended and the button dims, so you can look elsewhere in the tune. The view follows again when you click the button, and also when playback starts, stops, loops back or jumps to where you click.

Follow is saved with the project. The choice between scroll and page is remembered for every tune. [Viz mode](#fill-the-screen-with-viz-mode) and videos always scroll.

## See What the Chip Plays

### Read the Notes

Each track shows its chip's notes on a timeline, coloured by channel. The legend at the top right of the tracks names the colours: channels **A**, **B** and **C**, the envelope **E** and noise **N**.

![Chocolate Chip playing in μZX Player](images/screenshots/player-window.png)

Chocolate Chip playing: the notes on the timeline are coloured by channel, and the chip at the end of the track has a scope for each channel.

[Reading PSG clips](psg-visualization.md) explains every mark, with pictures: hatching for the envelope, noise, shared pitches, and [timer effects](psg-visualization.md#timer-effects).

To change what a track shows:

- Right-click a clip and choose **Registers** to see the chip's registers, or **Notes** to go back. All the clips on that track change.
- Choose a shading for the rows behind the notes under **View → Note Lanes**, or a look for the keys left of the timeline under **View → Keys**. See [Note lanes and keys](psg-visualization.md#note-lanes-and-keys).

Notes are drawn at the pitch the chip plays, and are never moved to fit a lane. Bends and drift stay visible.

A `⚠` in the top-left corner of a clip warns that its frame rate differs from the project's, or that its tuning is for another chip clock.

### Inspect One Frame

Rest the pointer on a clip for 2 seconds to see the frame under it as a table.

![The table for frame 4649 of Chocolate Chip](images/screenshots/frame-hover.png)

Here channel A plays a D5 at volume 9, with only its tone on. The table shows:

- where it is: its `Time`, `Frame` and `Bar`
- for each channel, the period, the frequency in Hz, the nearest note and how many cents off it is, the volume, and the tone, noise and envelope switches
- the envelope and the noise
- each timer running there: what started it, its pitch, note and duty, and a column for each of its steps, with the interval and the value written to each register

What changed in this frame is bright, and the rest is dimmed. The table closes when you move the pointer. `Shift`, `Ctrl`, `Option` and `Cmd` don't close it, so you can take a screenshot of it.

To see the values in hexadecimal, right-click the clip and turn on **Show Hex Values on Hover**.

### Zoom In and Out

Press `=` to zoom in around the playhead and `-` to zoom out. To zoom around the pointer, pinch, or turn the wheel with `Cmd` held. You can also drag the upper half of the ruler: up and down zooms, sideways scrolls.

**View → Zoom** has set levels, also in the right-click menus of the ruler and clips:

| Level | Key | What it shows |
|-------|-----|---------------|
| **Frames** | `Cmd+1` | Each frame 16 pixels wide |
| **Groove Rows** | `Cmd+2` | An average row 32 pixels wide, so a frame has room for the envelope's hatching. Without a groove, a quarter beat |
| **Beats** | `Cmd+3` | Each beat 16 pixels wide |
| **Bars** | `Cmd+4` | Each bar 16 pixels wide |
| **Zoom to Project** | `Shift+Z` | The whole tune |
| **Previous Zoom** | `X` | The part of the tune, and the scale, you saw before |

![A whole tune zoomed to fit the window](images/screenshots/whole-tune.png)

The whole tune in view, zoomed to fit.

- The levels use the tempo and meter at the playhead. If the playhead is out of view, choosing the level you are already at brings it back to the middle.
- **Previous Zoom** doesn't move playback or undo edits. It goes back through the last 64 views of this session.
- Each command or drag is one step back; so is one continuous wheel or pinch gesture, or a held key. Scrolling adds no steps.
- Going back to a previous zoom during playback suspends **Follow**, as scrolling does.

### Fill the Screen with Viz Mode

With a tune open, press `F` or choose **View → Viz Mode** to fill the screen with the tune alone. Each chip has a row with its notes and its A, B and C scopes. Press `F` or `Esc` to leave.

![Viz mode with stacked scopes](images/screenshots/viz-mode.png)

Viz mode, with the scopes stacked.

Two keys arrange the rows:

- `V` switches between **Notes and Scopes**, **Notes** alone and **Scopes** alone.
- `S` switches the scopes between **Stacked**, in a column beside the notes, and **Side by Side**, in a band under them. It does nothing while the notes are shown alone.

Drag the gap between the notes and the scopes to resize the scopes. For a moment after you enter Viz mode or press either key, the top of the screen shows the choices, with the current ones lit.

**View → Viz Options** has the same choices and two more:

- The colours: **Slate**, as in the picture, or **Classic Black and White**, with white scopes on black. The notes keep their channel colours.
- **Note Decorations**: the noise band, envelope hatching, arrows, a line where the envelope restarts, and the marks of timer effects. **Auto** draws them once a frame is 3 pixels wide, as the timeline does. **Always** draws them at any zoom.

More about Viz mode:

- `Space` still plays and pauses. The view follows the playhead even if **Follow** is off.
- The transport, ruler, scrollbar and chip controls are hidden, and so are tracks without clips.
- With the scopes alone, **Stacked** lists every channel down the screen, and **Side by Side** makes a grid with a row for each chip.
- The rows behind the notes are never shaded. A line parts every two lanes, unless **View → Note Lanes** is **Hidden**.
- Viz mode stays on when you open another file, until you leave it or quit. The options are remembered, and [videos](#render-a-video) use them too.

### Find the Tuning and Key

μZX works out which tuning table the tracker used and which key the tune is in. If no table fits, it fits a tuning to the notes. The result decides how the notes are named.

To see it, right-click a clip and choose **Tuning and Key…**. The window ranks the tables and tunings and scores the keys, and you can pick another of each. Your choice is kept with the clip, and **Use detected** removes it.

![The Tuning and Key window](images/screenshots/tuning-and-key.png)

**Tuning and Key** for Chocolate Chip: ProTracker's table #2, in F major. The tall peaks stand on the grid's lines, so the table fits.

A warning such as `⚠ Pentagon @ ZX Spectrum +23¢` on a clip means the tune was written for one clock and plays at another. Here every note sounds 23 cents higher than its name. To make them agree, set the clock in the [AY chip](#ay-chip-and-level-meter), or change **Chip clock** in **Tuning and Key…**.

See [How μZX detects tempo, tuning and key](detection.md#tuning-table-and-key) for how it decides and what the names mean.

### Check the Tempo and Grid

When you open a tune, μZX sets the tempo, groove and time signature so that the grid lines up with the tracker's rows. If the result looks wrong:

1. Right-click a clip and choose **Tempo Inspector…**. It shows what was detected and the evidence for it.
2. Turn on **Metronome** and press `Space`. If the clicks don't fall on the beat, pick another beat: click a bar, a line of the table or a peak in the repeat plot.
3. Click **Set as project tempo**. The grid moves, and the tune plays as before.

![The Tempo Inspector](images/screenshots/tempo-inspector.png)

The Tempo Inspector on Chocolate Chip: a beat of 18 frames, in rows of 5 and 4 frames by turns.

If you already know the tempo, type it in the [transport bar](#transport-bar) instead. [The Tempo Inspector](detection.md#the-tempo-inspector) explains each of its panels.

## Change the Sound and Keep It

Each track ends in its own AY chip. What you change there is kept for that tune.

1. On the chip, click the stereo button, such as **ACB**, until it shows the layout you want: **ABC**, **ACB** or **BAC**. The middle letter is the channel in the centre.
2. Turn **Width** to spread the channels, or down to 0 for mono.
3. Click **A**, **B** or **C** to mute a channel. It turns red.
4. Open another tune, then this one again. Your changes are back.

`Cmd+Z` undoes a change, except soloing a channel.

### Mute and Solo Channels

Each of **A**, **B** and **C** is on, muted (red) or soloed (green).

- Click a channel to mute it. Click a muted or soloed channel to turn it back on.
- `Option`+click a channel to solo it, even a muted one. `Option`+click it again to end the solo.

You can solo several channels, on any chips. While any channel is soloed, only soloed ones play.

The small **T**, **N** and **E** buttons turn a channel's tone, noise and envelope on or off. Soloing doesn't change them.

### Save Your Changes

You don't have to save. The Player keeps your changes to each tune, such as its tempo, chip settings, stereo and mutes, and brings them back when you open the tune again. On the next launch it opens the last project.

To put the project in a file of its own, for example to share it:

1. Choose **File → Save As...** (`Cmd+Shift+S`), pick a place and save. The Player writes a `.uzx` project.
2. Optional: choose **File → Reveal in Finder** to see the file. It is off until the project has one. The item is **Show in Explorer** on Windows and **Show in Folder** on Linux.

**File → Save** (`Cmd+S`) writes changes at once. For a tune with no `.uzx` file yet, it asks where to put one.

More about saving:

- The Player keeps the changes of the last 100 tunes, in an `Edits` folder next to its settings.
- If the tune's own file has changed since, opening that file starts afresh. **Open Recent** still brings back the project as you left it.
- Changes to a `.uzx` project are written to it when you open another file or quit. A project you only listen to isn't rewritten.

### Edit the Project Info

**File → Project Info...** has the tune's title, author, year, album, genre, tracker, platform and description, and the party, compo and place of its release, as on [zxart.ee](https://zxart.ee). Click **OK** to keep your changes, which are one step to undo.

**Other** takes pairs of your own, one `key=value` to a line, such as `group=Skrju`. Keys use lowercase letters, digits and `_`, and μZX changes anything else to fit: `Ripped by` becomes `ripped_by`.

When you open a tune, μZX fills in what it can:

- A tracker module gives its title, author, tracker (such as `ProTracker 3.5`) and platform.
- A TAYM file gives its title, author, tracker, system and comment.
- The file name fills what is still empty, if it follows zxart.ee's pattern, `Author - Title (Year) (Party, Place)`. An example is `nq - Frontiers (2016) (ZX Enhanced compo 2016, 2).pt3`.

In file names, underscores count as spaces, and a track number in front, such as `04_`, is skipped. Other words in brackets stay in the title, as in `Jam (main theme)`. So does a year before 1978 or after the current one.

[Videos](#render-a-video) are tagged with this information.

## Render a Video

μZX can save a tune as an MP4 video for YouTube and other sites. The video shows what [Viz mode](#fill-the-screen-with-viz-mode) shows. You need FFmpeg: see [Installing FFmpeg](installation.md#installing-ffmpeg-for-video-export).

1. Optional: press `F` for Viz mode, so that you see your choices of what to draw behind the dialog.
2. Choose **File → Render Video...**.
3. Choose a size, a zoom and what to show. The settings from last time are kept.
4. Click **Render...**, then choose a name and place for the `.mp4` file. A progress bar shows how far it is; **Cancel** stops it. A tune you open from Finder or Explorer meanwhile opens once the render ends.
5. When it is done, μZX offers to show the file.

The video runs from the start of the tune to 3 seconds after its end, and renders faster than real time. The master volume doesn't change its sound.

| Setting | What it does |
|---------|--------------|
| **Show**, **Scopes**, **Colours**, **Decorations** | Viz mode's options, as in **View → Viz Options**. Changing them here changes Viz mode too |
| **Zoom** | **As on screen**, or a level of **View → Zoom**, at the tempo and meter of the start of the tune |
| **Loops** | How many more times the [loop range](#loop-a-section) plays before the tune goes on to its end. It is 0 each time the dialog opens |
| **ffmpeg** | The FFmpeg to encode with. If μZX doesn't find it, click **Choose...** to point to it |
| **Render** | The size the frames are drawn at, from 1280 × 720 to 3840 × 2160. Notes, scopes and labels are laid out as in a window that size |
| **Output** | The size of the video, from 720p to 8K: the drawn size, or a whole multiple of it |
| **Frame rate** | 60, 50, 48, 30, 25 or 24 fps. Notes scroll most smoothly at 60 on most screens |
| **Video** | **H.264** plays everywhere. **HEVC (H.265)** and **AV1** make smaller files, for 4K and 8K. A codec your FFmpeg can't encode is greyed out |
| **Quality** | **High**, **Very high** or **Near lossless** |
| **Audio** | AAC 384 kbps, Opus 256 kbps or lossless ALAC, in 48 kHz stereo |
| **Normalize audio** | Scales the whole sound so that its loudest peak is 1 dB below full scale. On by default |

- **Large, sharp pixels.** With a smaller **Render** size and a larger **Output**, each drawn pixel becomes a square block. 1280 × 720 at ×3 makes a 4K video of a 720p view.
- **Line widths.** Lines and scope traces are as thick for the height of the frame as in a window 960 pixels high, so they still show when the video is watched small. At 2560 × 1440, lines are 2 pixels wide and scope traces 3.
- **Levels.** With **Normalize audio** on, a quiet tune comes up and a loud one comes down. The chips' **Volume** knobs then set only their balance. With it off, the sound is as the chips play it, and anything over full scale clips.
- **Tags.** The title, author, year, album, genre and description from [Project Info](#edit-the-project-info) go into the MP4's own tags. The rest, such as the party, goes into its description, one `Label: value` to a line.

### Rendering from the Command Line

The Player can render files to WAV, video or both without opening a window, for example to render a whole folder from a script:

```bash
"/Applications/μZX Player.app/Contents/MacOS/μZX Player" --render-video --render-wav --loops 1 --turbo-sound --out ~/Renders ~/Tunes/*.pt3 ~/Tunes/Compo
```

Each argument that isn't an option is a tune, a `.uzx` project or a folder. From a folder, the tunes and projects directly in it are rendered. A tune renders as the Player last played it, with its stereo and mutes, unless its file has changed since.

What to write, and where:

| Option | What it does |
|--------|--------------|
| `--render-wav` | Writes `<name>.wav`: 24-bit, 48 kHz stereo, with the length and loudness the video would have |
| `--render-video` | Writes `<name>.mp4` with the settings **Render Video** last used, apart from those you give as options |
| `--out <folder>` | Puts the files in this folder, and makes it if needed. Without it, each goes beside its source. Files of an earlier run are replaced. When two tunes of one run have the same name, the second becomes `song (2)` |
| `--loops <n>` | Plays the loop range `n` more times, but only in tunes with looping on. The rest play once |
| `--turbo-sound` | Mixes the chip files of a Turbo Sound tune into one file: `song_1.psg` and `song_2.psg` make `song.wav`. Without it, each renders on its own |

How the video looks and sounds. These options stand in for the dialog's settings, and don't change what it remembers:

| Option | Values |
|--------|--------|
| `--show` | `notes-and-scopes`, `notes`, `scopes` |
| `--scopes` | `stacked`, `side-by-side` |
| `--scopes-size <percent>` | The scopes' share: of the frame's width when stacked, or of the row's height when side by side, where it goes from 15 to 70. Decimals work, such as `18.75` |
| `--colours` | `slate`, `classic` |
| `--decorations` | `auto`, `always` |
| `--zoom` | `screen`, `frames`, `rows`, `beats`, `bars` |
| `--zoom-in <n>`, `--zoom-out <n>` | Zooms `n` steps further from there, as `=` and `-` do. Each step halves or doubles the time a pixel shows |
| `--render` | `720`, `1080`, `1440`, `2160` |
| `--output <height>` | `720`, `1080`, `1440`, `2160` or `4320`: the render height or a whole multiple of it |
| `--fps` | `60`, `50`, `48`, `30`, `25`, `24` |
| `--codec` | `h264`, `hevc`, `av1` |
| `--quality` | `high`, `very-high`, `near-lossless` |
| `--audio` | `aac`, `opus`, `alac` |
| `--normalize` | `on`, `off`, for the WAV as well |
| `--ffmpeg <path>` | The FFmpeg to encode with |

- For tunes you have never opened in the Player, give a `--zoom`. At **As on screen**, the frame shows about the whole tune at once.
- `--zoom rows --zoom-out 1` is `Cmd+2` and then `-`: a row is 16 pixels wide.
- `--render 1440 --output 4320` makes an 8K video. A new `--render` alone keeps the output size, or the nearest whole multiple to it.

The Player prints each file and its progress. It can run beside an open Player. The exit code is 0 when every render was written, 1 when any failed, and 2 for an unknown option, a wrong value or no files.

On Windows, run it with `start /wait`. It prints nothing there, so check the exit code.

## Explore Tuning Tables

**Settings → Tuning Tables...** (`Cmd+Shift+T`) opens a window that shows AY note tables, plays their notes and exports them. It doesn't change the tune you have open.

![The Tuning Tables window with the Equal Temperament table](images/screenshots/tuning-tables.png)

The tables are on the left. The controls on the right set how the note grid under them looks and plays.

### Hear and Export a Table

1. Under **Tuning Tables**, click a table. The grid shows its period for each note, with notes across and octaves down.
2. Click a cell to hear the note, or an octave's number to hear the scale in that octave.
3. Click **Export to CSV** to save the table for a spreadsheet or your own code.

Playing another note replaces the one that sounds. Changing the tuning stops it.

### Read the Grid

- The rows at the top name each note three ways: by its pitch above the root, as a degree of the scale, and by name. The pitch is in cents for equal temperament, and a ratio such as `3:2` for the others. Notes outside the chosen scale are dimmed, and a line marks the root.
- A number left of the cell's centre is flat, and one to the right is sharp. Over 5 cents off, a flat note's number turns red and a sharp one's turns blue.
- While **Envelope** is off, a green square marks a tone period that keeps in step with the envelope. For a triangle these are the multiples of 32, and for a sawtooth the multiples of 16.
- Rest the pointer on a cell for its MIDI number, tracker note, period, frequency and error in cents.

### Tuning Controls

| Control | What it sets |
|---------|--------------|
| **Reference tuning system** | The ideal pitches the table is compared with: equal temperament, or a just or Pythagorean tuning |
| **Scale** | The root note, and the scale whose notes are lit |
| **Chip clock** | The AY clock, from a list of machines. Choose **Custom** to type your own |
| **Concert A frequency** | The pitch of A4, 440 Hz by default. Drag the slider or type a number; double-click the slider to go back to 440 Hz |
| **Tone** | Plays the note's tone |
| **Chords** | Plays a chord of the scale on the note you click. Dimmed notes, outside the scale, play nothing |
| **Envelope** | Plays the envelope at the note's pitch, as a **Triangle** or **Sawtooth**. The grid then shows envelope periods |

With **Tone** and **Envelope** both on, the last box sets the interval between them, from **0 Unison** to an octave up or down. A triangle's period at a note is half a sawtooth's.

## Window Reference

![The Player's window with its parts numbered](images/screenshots/window-parts.png)

| | Part | See |
|---|------|-----|
| 1 | Rewind | [Transport Bar](#transport-bar) |
| 2 | Play/Pause | [Transport Bar](#transport-bar) |
| 3 | Loop | [Loop a Section](#loop-a-section) |
| 4 | Follow | [Follow the Playhead](#follow-the-playhead) |
| 5 | **DSP** and **GUI** load | [Transport Bar](#transport-bar) |
| 6 | Master volume | [Transport Bar](#transport-bar) |
| 7 | Level meter of the output | [Read the Level Meters](#read-the-level-meters) |
| 8 | Ruler, with the loop strip in its lower half | [Zoom In and Out](#zoom-in-and-out), [Loop a Section](#loop-a-section) |
| 9 | Keys | [Note lanes and keys](psg-visualization.md#note-lanes-and-keys) |
| 10 | Notes of the chip | [Read the Notes](#read-the-notes) |
| 11 | AY chip | [AY Chip and Level Meter](#ay-chip-and-level-meter) |
| 12 | Level meter of the track | [Read the Level Meters](#read-the-level-meters) |

### Transport Bar

Rest the pointer on a readout or its unit to see what it is and how to change it. Until a tune is open, the bar shows no tempo, groove or position.

| Control | What it does |
|---------|--------------|
| **bpm** | The tempo. Click and type another; it snaps to the nearest one where a beat lasts a whole number of frames |
| **fps** | Frames per second: 24, 25, 30, 48, 50, 60, 100 or 200. Click to pick; see [Fix a Tune That Plays Too Slowly](#fix-a-tune-that-plays-too-slowly) |
| **fpb** | Frames per beat, from 4 to 150. Click and type another; the tempo follows, and the groove goes back to its default |
| **groove** | The frames in each group of a beat, such as `6 6 6 6`. Click and type your own |
| **sig** | The time signature. Click and type another, such as `3/4`; a number alone keeps the denominator |
| Rewind | Goes to the start of the tune |
| Play/Pause | Starts and pauses playback. Lit while playing |
| Loop | Turns looping on and off. Lit while on; see [Loop a Section](#loop-a-section) |
| Follow | Makes the view follow the playhead. Lit while on, dim while suspended; see [Follow the Playhead](#follow-the-playhead) |
| **pos** | The position of the playhead. Click and type another; see [Position Formats](#position-formats) |
| **DSP** | How much of its time the sound engine is using. Near full, the sound can crackle |
| **GUI** | How busy the app is drawing the window. Near full, the timeline and scopes can stutter |
| Master volume | The output volume, up to +6 dB. Rest the pointer on it to see the value, and double-click it for 0 dB, the tune as it is |
| Level meter | The level of the output; see [Read the Level Meters](#read-the-level-meters) |

Changing the tempo, frames per beat, groove or time signature moves only the grid. The tune plays as before. The master volume is remembered for every tune, and the rest are kept with the tune.

**Default groove.** Unless you type a groove, a beat is split into 4, 2, 3, 5 or 7 equal groups: the first that fits, with at least 2 frames in a group. A beat of 25 frames becomes `5 5 5 5 5`. A beat shorter than 6 frames, or one that doesn't divide, such as 23, stays whole.

### Position Formats

Choose what the ruler and the position show under **View → Timecode Format**. When you type a position, you can leave parts of it out.

| Format | Example | Shorter forms |
|--------|---------|---------------|
| **Bars.Beats.Frames** | `1.2.05` | `5` is bar 5 |
| **Minutes:Seconds:Frames** | `01:05:12`, or `01:05:024` at 200 fps | `5:20` is 5 seconds and 20 frames; `1.5` is 1.5 seconds |
| **Frames** | `3262` | |

### AY Chip and Level Meter

![The AY chip with channels A and C soloed and B muted](images/screenshots/ay-chip.png)

Channels **A** and **C** are soloed, in green, and **B** is muted, in red. Its scope is flat.

| Control | What it does |
|---------|--------------|
| Chip type | **AY** or **YM** |
| Clock | The chip's clock, from a list of machines or typed. It changes the pitch of everything the chip plays |
| Stereo layout | Which channels are left, centre and right: **ABC**, **ACB** or **BAC** |
| **Width** | How far apart the channels are. 0 is mono |
| **Volume** | The chip's level, from silence to +6 dB. At 0 dB its loudest peaks stay just under full scale; above that, only quiet tunes don't clip |
| **A**, **B**, **C** and **T**, **N**, **E** | See [Mute and Solo Channels](#mute-and-solo-channels) |
| Scopes | The wave of each channel. Right-click for window size, gain and trigger |

- Double-click a knob to return it to its default.
- The Player remembers the layout and width you chose last, and gives them to every tune you open for the first time. Tunes you have opened before, and `.uzx` projects, keep their own.
- Drag the gap left of the chips to make the scopes wider or narrower.
- A track is always tall enough for all of its chip's controls. If the tracks don't fit the window, they scroll up and down.
- Chips can't be added or removed in the Player, and their controls can't be mapped to MIDI.

**What the scopes show.** Each scope shows its channel as the chip outputs it, before the stereo mix and the volume.

- Each wave is centred on half the level its volume reaches, or half of full scale while the envelope drives it. At a gain of 1, a channel at volume 15 fills the height of the scope, and a silent one is a line across the middle. The gain starts at 0.5.
- When playback stops, the last frame stays. While you scrub, the scopes show the frame you hear.
- The default trigger, **Chip Sync**, centres the picture on a rise of the channel's tone, or of its envelope if the tone is off. Noise doesn't shake it. A channel that plays only noise runs free.
- For a channel played by a timer effect, the picture is centred where the timer's pattern starts over, so pulse-width and sync-buzzer waves hold still. Samples, and timers slower than 20 repeats a second, use the tone and envelope instead.

**Timer effects.** A small stopwatch in a scope's corner shows that a timer drives the channel's volume or pitch, or the envelope or noise it uses. The channel's **N** and **E** buttons also turn off timers on the noise and the envelope. An orange `⚠` at the top of the chip means it can't play some of the tune's timer effects. They are left out, and the rest of the tune plays. Rest the pointer on the sign for the reason.

### Read the Level Meters

The meter in the transport bar shows the whole output, after the master volume. The meter beside each chip shows that track. Both run from −54 to +6 dB:

- green up to −6 dB
- yellow from −6 to 0 dB
- red above 0 dB

Red in the transport bar means the output clips and the sound distorts. The last LED then stays red: turn down the master volume or the chips, and click the meter to clear it. Red on a track alone does no harm, as long as the output stays under 0 dB.

A peak shows at once and falls back at 48 dB a second.

## Keyboard and Mouse

Keys work whichever control you clicked last, except while you type in a text field. `Tab` does nothing.

### Keyboard

| Key | Action |
|-----|--------|
| `Space` | Play / Pause |
| `Home` or `Cmd+Left` | Go to the start |
| `End` or `Cmd+Right` | Go to the end |
| `Left` / `Right` | Step to the previous / next grid line |
| `Option+Left` / `Option+Right` | Step one frame back / forward |
| `Cmd+L` | Loop on / off |
| `Cmd+Shift+F` | Follow on / off; if suspended, follow again |
| `=` or `+` | Zoom in around the playhead |
| `-` | Zoom out around the playhead |
| `Cmd+1` | Zoom to Frames (16 px per frame) |
| `Cmd+2` | Zoom to Groove Rows (32 px per average row) |
| `Cmd+3` | Zoom to Beats (16 px per beat) |
| `Cmd+4` | Zoom to Bars (16 px per bar) |
| `X` | Previous zoom |
| `Shift+Z` | Zoom to Project: fit the whole tune |
| `F` | Viz mode on / off |
| `V` | In Viz mode, show notes and scopes, then notes, then scopes |
| `S` | In Viz mode, stack the scopes or set them side by side |
| `Esc` | Leave Viz mode; close the Settings, About or Check for Updates window |
| `Cmd+O` | Open |
| `Cmd+S` | Save |
| `Cmd+Shift+S` | Save As |
| `Cmd+Z` / `Cmd+Shift+Z` | Undo / Redo. `Ctrl+Y` also redoes on Windows and Linux |
| `Cmd+Shift+T` | Tuning Tables |
| `Cmd+,` | **Audio Settings...** in the **Settings** menu; on macOS, **Settings...** in the app menu |
| `Cmd+Q` | Quit |

### Mouse and Trackpad

**Ruler and tracks**

| Gesture | Where | Action |
|---------|-------|--------|
| Click | Ruler or tracks | Move the playhead, snapped to the grid if **View → Snap Playhead to Grid** is on |
| Drag the playhead line | Upper half of the ruler, or tracks | Pause and scrub. Hold past either edge to scroll |
| `Cmd`+click, or `Cmd`+drag the playhead line | Ruler or tracks | The same, snapped to single frames |
| Drag | Upper half of the ruler | Sideways scrolls; up zooms in and down zooms out. A drag keeps to the direction it starts in, or does both if it starts diagonally |
| Middle-drag | Tracks | The same as dragging the upper half of the ruler |
| Wheel or swipe | Ruler or scrollbar | Scroll sideways |
| Wheel | Tracks | Scroll sideways, or up and down when the tracks don't fit the window |
| Sideways swipe, or `Shift`+wheel | Ruler or tracks | Scroll sideways |
| `Cmd`+wheel, or pinch | Ruler, tracks or scrollbar | Zoom around the pointer, or around the playhead while the view follows it |
| Drag | Scrollbar under the tracks | Scroll sideways |
| Right-click | Ruler | Zoom, timecode format, **Clear Loop**, Follow and snap |

**Loop strip**, the lower half of the ruler

| Gesture | Where | Action |
|---------|-------|--------|
| Drag | Outside the loop range | Set a new range and turn looping on |
| Drag | An edge of the range | Move that edge |
| Drag | Inside the range | Move the whole range |
| `Cmd`+drag | Any of these | The same, snapped to single frames |
| Double-click | Outside the loop range | Loop what is in view |

Where the range covers the whole project or has an end out of view, a drag or double-click inside it sets a new range.

**Clips, chips and the rest of the window**

| Gesture | Where | Action |
|---------|-------|--------|
| Rest the pointer for 2 s | Clip | Show the frame under it; see [Inspect One Frame](#inspect-one-frame) |
| Right-click | Clip | Notes or registers, zoom, note lanes, hex values, frame rate, **Tuning and Key…**, **Tempo Inspector…** |
| Right-click | Keys left of the timeline | How the keys and note lanes look |
| Click | **A**, **B** or **C** on a chip | Mute the channel, or turn a muted or soloed one back on |
| `Option`+click | **A**, **B** or **C** on a chip | Solo the channel, or end its solo |
| Right-click | Scope | Window size, gain and trigger |
| Double-click | Knob or slider | Return it to its default |
| Drag | Gap left of the chips, or beside or above the scopes in Viz mode | Resize the scopes |
| Click | A number in the transport bar | Change it |
| Right-click | Follow button | Follow by scroll or by page |
| Click | Level meter in the transport bar | Clear the red clipping LED |
| Drop files | Anywhere in the window | Open them |

## File Formats

μZX opens all of these:

| Format | Extension | Description |
|--------|-----------|-------------|
| PSG | `.psg` | A recording of the chip's registers, the common format for AY music |
| TAYM | `.taym` | Frames with timer effects. See [TAYM Files](#taym-files) |
| Multitrack Container | `.mtc`, `.mct` | zxtune's format for a tune of several chips in one file. See [MTC Files](#mtc-files) |
| Pro Tracker 3 | `.pt3` | Module of Pro Tracker 3, which Vortex Tracker II saves too. Can hold Turbo Sound |
| Pro Tracker 2 | `.pt2` | Module of Pro Tracker 2 |
| Pro Tracker 1 | `.pt1` | Module of Pro Tracker 1 |
| Vortex Tracker II | `.vt2`, `.txt` | Text module of Vortex Tracker II; its early versions saved it as `.txt`. Can hold Turbo Sound |
| Sound Tracker, compiled | `.stc` | Module of Sound Tracker 1, compiled for playing |
| Sound Tracker | `.st1` | Module of Sound Tracker 1, as the tracker itself saves it |
| Sound Tracker 3 | `.st3` | Compiled module of Sound Tracker 3 |
| Sound Tracker Pro | `.stp` | Compiled module of Sound Tracker Pro |
| ASC Sound Master | `.asc` | Module of ASC Sound Master 1.x |
| ASC Sound Master 0 | `.as0` | Module of the first versions of ASC Sound Master, 0.x |
| SQ-Tracker | `.sqt` | Compiled module of SQ-Tracker |
| Pro Sound Creator | `.psc` | Module of Pro Sound Creator |
| Pro Sound Maker | `.psm` | Compiled module of Pro Sound Maker |
| Global Tracker | `.gtr` | Module of Global Tracker |
| Fast Tracker | `.ftc` | Module of the ZX Spectrum's Fast Tracker, not the PC one |
| μZX project | `.uzx` | Tracks, clips and settings. A project saved by a newer μZX doesn't open in an older one, which says so and leaves the file as it is |

The installed Player registers all of these but `.txt` with the system: see [Open Tunes from the File Manager](#open-tunes-from-the-file-manager).

### Tracker Modules

The formats from Pro Tracker 3 to Fast Tracker in the table are ZX Spectrum tracker modules. μZX plays them with [zxtune](https://github.com/vitamin-caig/zxtune)'s players, up to where the tune loops. It recognises the format from what is in the file.

Turbo Sound modules of Pro Tracker 3 and Vortex Tracker open with a track for each chip. Tracks are named after the module's title, or after the file if it has none.

A module brings more than a PSG file does:

- **Tempo.** The rows set the tempo and groove: see [Tempo, groove and meter](detection.md#tempo-groove-and-meter).
- **Tuning table.** If μZX has the module's table, the clip uses it, and only the key is detected.
- **Loop.** The module plays looping, from the point it loops back to until its end. In a project that already has clips, a module sets the loop range only if it loops back past its start, and looping stays as it was.
- **Clock and frame rate.** Vortex Tracker modules state both, such as a Pentagon's 1.75 MHz and 48.828 Hz. The clock is set on tracks that hold only this module, and the rate on the project. Other modules state neither.

No module states the chip type or stereo layout, so those stay as they are.

### MTC Files

An `.mtc` file holds a tune whose chips each come in a file of their own, such as the two PSG files of a Turbo Sound tune. [zxart.ee](https://zxart.ee) keeps such tunes this way, and names a few of them `.mct`.

μZX opens it as one tune, with a track for each chip. Each chip keeps its own length.

- The title, author and description of the MTC come first, then what each file in it says of itself.
- The tuning table, rows and loop come from the first file that has them.
- MTC files state no frame rate, so a tune for 200 Hz usually opens four times too slow: see [Fix a Tune That Plays Too Slowly](#fix-a-tune-that-plays-too-slowly).
- An MTC with a file μZX can't play, such as one for a TurboFM chip, doesn't open.

### TAYM Files

[TAYM](https://github.com/ruguevara/taym) is a format for AY music with timer effects, exported by trackers such as Bitphase. It opens like a PSG file, with a track for each chip, named after the tune's title. The timer effects play with it, each write at its own sample.

A TAYM file sets:

- **Clock, chip type and frame rate.** The clock and type go on tracks that hold only this tune, and the rate on the project.
- **Stereo.** If a chip is meant to be heard in mono, its **Width** is set to 0. Other layouts leave the width as it was.
- **Loop.** If the file states a loop, the tune plays looping, from the start of the loop to its end.
- **Tuning and tempo.** A file from Bitphase names its tuning table and row lengths, and these are used in place of detected ones. For a custom equal-tempered table, its A4 is used.

If the loop starts after the beginning of the tune and lasts a whole number of bars, its start and end fall on bar lines. Rests are added before the first frames to make this fit.

More about timer effects:

- When playback starts inside a timer effect, or jumps into one, the effect plays from there and starts its pattern over. So does a clip trimmed to start inside one.
- A clip without timer effects stops those of the clip before it.
- A chip plays up to twelve timers. If a file needs more, it opens without those effects, and μZX says so.
- Chips other than the AY and YM are left out.

## If Something Goes Wrong

**No sound.** If the audio device is the problem, an **Audio Problem** message says what is wrong with it.

1. In the message, click **Open Audio Settings**. To open them later, press `Cmd+,`, or choose **Settings → Audio Settings...** (on macOS, **Settings...** in the app menu).
2. Pick an output device that runs at 44.1 kHz or more.

If the device works and you still hear nothing, look at the level meters. No level there means that the master volume or the chip's **Volume** is down, or channels **A**, **B** and **C** are muted, in red.

**The sound crackles.** If **DSP** in the transport bar is near full, the sound engine can't keep up. Pick a larger buffer in the audio settings.

**The sound is distorted.** If the last LED of the level meter in the transport bar is red, the output clips. See [Read the Level Meters](#read-the-level-meters).

**A tune plays two or four times too slowly.** See [Fix a Tune That Plays Too Slowly](#fix-a-tune-that-plays-too-slowly).

**A file doesn't open.**

- **Can't Open File** means that μZX doesn't read this format, or that the file has no music in it. `.ay` files hold Z80 code, and μZX doesn't play them.
- **Can't Open Project**, with a note that the project was saved by a newer μZX, means that you need to [update](installation.md#updating) the app.

**The app doesn't start.** The first launch needs an extra step: **Open Anyway** [on macOS](installation.md#installing-on-macos), or **More info → Run anyway** [on Windows](installation.md#installing-on-windows). Check the [system requirements](installation.md#system-requirements) too.

**A double-click doesn't open a tune in the Player.** Another app may already open that file type, or the Player runs from the Windows `.zip`, which registers none: see [Open Tunes from the File Manager](#open-tunes-from-the-file-manager).

## See Also

- [Installation](installation.md): system requirements, installing and FFmpeg
- [Reading PSG clips](psg-visualization.md): every mark on the notes, with pictures
- [How μZX detects tempo, tuning and key](detection.md): what the detection looks at, and the windows that show it
- [Studio Guide](studio-guide.md): μZX Studio, in development
- [Tuning systems](design/tuning.md): the theory behind the tuning tables
- [Roadmap](ROADMAP.md): planned features
