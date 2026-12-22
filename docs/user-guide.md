# μZX User Guide

![μZX Player: see what the chip plays](images/screenshots/cover.png)

μZX Player plays AY-3-8910 / YM2149 chip music and shows what the chip plays. This guide covers it in full, and μZX Studio and μZX Tuning too.

The screenshots show the macOS build using the [Guide demo project](../tests/fixtures/Guide%20demo.uzx), and two of the Player's demo tunes: Chocolate Chip by Megus, and Virtualism by nIkO and Pator.

## Applications

| App | Description |
|-----|-------------|
| **μZX Player** | AY / YM chiptune player and visualizer for `.psg` files, [`.taym`](https://github.com/ruguevara/taym) files, tracker modules (`.pt3`, `.stc`, …) and `.uzx` files |
| **μZX Tuning** | Tuning table (note table) viewer in equal temperament and just intonation; a window in the Player and Studio |
| **μZX Studio** | Editor for writing AY music, with a timeline, instruments and automation. An early prototype, not ready for testing yet |

To download and install μZX Player, see [Installation](installation.md): system requirements, the first launch past Gatekeeper or SmartScreen, FFmpeg for video export, and updating.

### Updating

**Help → Check for Updates...** (on macOS, in the app menu under **About**) looks for a newer release of the app you are in and links to it; see [Updating](installation.md#updating).

## μZX Player

![μZX Player](uzx-player.gif)

### Quick Start

1. Drop a `.psg` file, a `.taym` file or a tracker module onto the window, or open one with **File → Open** (`Cmd+O`).
2. Press `Space` to play and pause.
3. Press `F` for Viz mode, the tune alone on the whole screen; `Esc` leaves it.

![Chocolate Chip playing in μZX Player](images/screenshots/player-window.png)

Chocolate Chip playing: the notes on the timeline, coloured by channel, and at the right the chip with a scope for each channel.

### Opening Files

Until a tune is open, the window says how to open one and the transport bar shows no tempo, groove or position, and while a file it can open is dragged over the window, an outline shows it will take the drop.

- **Drag and drop** a `.psg` file, a `.taym` file, a tracker module, an `.mtc` file or a `.uzx` file onto the window.
- **File menu → Open** (`Cmd+O` / `Ctrl+O`).
- **File menu → Open Demo** opens one of the tunes the Player comes with, listed under their format (**MTC**, **PSG**, **PT3**, **TAYM**), a Turbo Sound tune marked `(TS)` and one for three AY chips `(3xAY)`, by permission of their authors, who are credited in [CREDITS.md](../resources/demos/CREDITS.md). The Player writes it to a `Demos` folder next to its settings and opens it from there as any tune file, so opening it again brings back your changes (see [Saving](#saving)).
- **Double-click** a file in Finder (macOS). μZX Player is the default app for `.psg`, `.taym` and `.mtc` files and tracker modules. `.uzx` files open in it when no other app claims them, such as μZX Studio, which opens them when it is installed. When another app already opens a file type, such as a zxtune player for modules, Finder may keep it; to pick the Player, use **Open With**, or **Get Info → Open with → Change All…** for every file of that type. Early Vortex Tracker's `.txt` modules are not registered.
- On Windows and Linux the Player registers no file types: choose it in the file manager's **Open with**, which passes the file on the command line. While the Player runs, Windows opens the file in it; Linux opens a new Player window for it.
- Pass one or more file paths as command-line arguments. A file that isn't there, or isn't one the Player opens, is named in a message; the rest open.

Drop or open several `.psg` files at once, or select them in Finder and open them, to play them together, each on its own track with its own AY chip, as a Turbo Sound tune has one file per chip. The chips' sound adds up, so each starts lower, at **Volume** −6 dB for two chips and −9.5 dB for three, and together they are no louder than one chip alone (a tracker module of several chips does the same). They replace the open project, which is named after the start their names share: `song_1.psg` and `song_2.psg` open as `song`.

![A Turbo Sound tune with a track for each chip](images/screenshots/turbo-sound.png)

Virtualism, a Turbo Sound tune: each of its two chips has its own track, with its notes, controls and scopes.

A PSG file plays at 50 frames a second, or at the rate its header gives when the file is version 10 or later. The project takes the frame rate of the file opened last. Most files don't say their rate, so a tune written for 100 or 200 Hz opens two or four times too slow: pick its rate under **fps** in the transport bar, or under **Frame Rate** in the clip's right-click menu. The clips play at the new rate. When they are the only clips in the project, the whole timeline scales: the clips start as many frames in, and the tempo scales with the rate, so a beat keeps its frames and the grid its groove, and a module's own row timing is kept: 41 BPM at 50 Hz becomes 164 BPM at 200 Hz. Past 300 BPM, the most the tempo goes to, a beat takes twice the frames. Otherwise the clips keep where they start and the tempo stays.

**Tracker modules, TAYM files and MTC files** open like PSG files, each chip on its own track; what they bring that a PSG file lacks, such as a note table, the rows' tempo, a loop and, in a TAYM, timer effects, is under [Tracker Modules](#tracker-modules) and [TAYM Files](#taym-files).

**Turbo Sound sets.** When a single `.psg` file's name ends in a chip number 1 to 3 after `_`, `-`, `.` or a space (`song_1.psg`, or `song.1.psg` as Vortex Tracker exports them), and files with the other numbers lie next to it with as many frames (give or take one, where the recording stopped mid-frame) and the same PSG header, μZX asks whether to open the whole set or only that file. This applies however a single file comes in: opening, dropping, Finder / Explorer, and Studio's **Import PSG**.

### Saving

Changes save on their own: there is nothing to press before you open another file or quit, and the Player opens the last project again on the next launch. Each tune keeps its own changes, such as tempo, AY chip settings, stereo and mutes: opening a PSG file, TAYM file or tracker module again brings them back, and **File → Open Recent** lists the tunes. If the tune file has changed since, it is opened afresh. The Player keeps the changes of the last 100 tunes, in an `Edits` folder next to its settings.

A `.uzx` project you open takes your changes in the same way, written to the file when you open another one or quit. A project you only listen to stays as it is on disk, so a file someone shared with you is not rewritten by playing it.

**File → Save** (`Cmd+S`) writes the changes at once. A tune you opened has no `.uzx` file yet, so Save asks where to put one, as **File → Save As** (`Cmd+Shift+S`) always does. **File → Reveal in Finder** (**Show in Explorer** on Windows, **Show in Folder** on Linux) shows the saved file; it stays off until the project has one.

### Project Info

**File → Project Info...** holds what the project says of itself: a field each for its title, author and year, the party, compo and place of its release, as on [zxart.ee](https://zxart.ee), its album, genre, tracker, platform and description, and under **Other** any pairs of your own, a `key=value` line each, such as `group=Skrju`. A key is lowercase letters, digits and `_`; μZX makes anything else you type into one, so `Ripped by` becomes `ripped_by`. **OK** saves them with the project, as one step you can undo.

A tune opened into a project with no clips, as every tune the Player opens is, fills in what it states and the project leaves empty: a tracker module's title, author and tracker, such as `ProTracker 3.5`, and its platform; a TAYM's title, author, tracker, system and comment. A file named as [zxart.ee](https://zxart.ee) names its downloads, `Author - Title (Year) (Party, Place)`, adds what the tune leaves out, such as the year, party and place of `nq - Frontiers (2016) (ZX Enhanced compo 2016, 2).pt3`. Underscores in the name count as spaces, a track number in front such as `04_` is skipped, a year before 1978 or after this one is taken as part of the title, and other bracketed words stay in the title, as in `Jam (main theme)`. **File → Render Video...** tags the video with them.

### Transport Bar

<!-- guide-figure:player-overview -->
![Player transport and timeline](images/user-guide/player-overview.png)

The transport sits above the timeline; each track ends in its AY chip and level meter.
<!-- /guide-figure:player-overview -->

Rest the pointer on a readout or its unit to see what it is and how to change it.

| Control | Description |
|---------|-------------|
| Rewind | Jump to the beginning |
| Play/Pause | Start or pause playback; lit while playing |
| Loop | Loop playback on or off, lit while on: playback repeats the loop range on the ruler (see **Loop range** under [Timeline](#timeline)) |
| Follow | The view follows the playhead during playback while lit, by scroll (an arrow) or by page (an arrow to a bar); dim while scrolling by hand has suspended it, and a click follows again. Right-click to choose by page or by scroll (see [Timeline](#timeline)) |
| Position readout (pos) | Current time in the ruler's timecode format: Bars.Beats.Frames (`1.2.05`), Minutes:Seconds:Frames (`01:05:12`; frames take three digits at 200 fps, `01:05:024`), or Frames (`3262`). Click and type a position to seek there. You can leave parts off: in Bars.Beats.Frames `5` is bar 5; in Minutes:Seconds:Frames `5:20` is 5 seconds 20 frames and `1.5` is 1.5 seconds |
| Tempo (bpm) | Tempo in BPM. Click and type another; it snaps to the nearest tempo at which a beat lasts a whole number of frames. Importing a PSG into an empty project sets it from the detected tracker speed, together with the frames-per-beat grid; a dump whose rows hold no one grid, with a row a frame longer now and then or a groove that varies, gets the tempo of the beat it repeats at, and for its groove the rows inside that beat where stretches of the tune agree on them (`7 8 8 8` for rows of 4-4-4-4-4-4-4-3 frames, or a swing as wide as 4-7); when its pulse is clear and a beat holds several, the first pulse is taken as a downbeat, and the clip is placed by it as below; dumps with neither a row grid nor such a beat keep the current tempo. A tracker module needs no detection of its rows: the tempo follows the speed most of its rows play at, or the repeating pattern of speeds when the module alternates them for a swing, also when an intro at another speed comes first or the pattern varies now and then, and its first row starts bar 1, unless most of the tune's patterns start elsewhere in the bar. How many rows make a beat, and the meter, are still detected, but a beat and a bar always fill the module's patterns, which start on bar lines; when the rows follow no pattern at all, a beat lasts as long as that many rows usually do. Files imported together, such as the chips of a Turbo Sound tune, are detected as one tune. If a dump starts a few frames before its first tracker row, the clip is trimmed so that row starts bar 1, or, when those frames are not silent, it stays at bar 1 and begins with rests, so that row starts bar 2; the clips of a tune get the same rests. A module with a pickup, or an intro of an odd length, is placed the same way by its patterns: the bar lines fall where the patterns holding two thirds of the tune start, so a pickup of one beat ends bar 1 and the first full pattern starts bar 2 |
| Frames per beat (fpb) | How many frames a beat lasts at the project's frame rate. Click and type a number from 4 to 150: the tempo becomes the one at which a beat lasts that many frames, and the groove the default for them (see Groove). The PSG clips keep playing at the same times; only the grid moves |
| Groove | Frame counts of the grid groups within one beat, such as 6 6 6 6, or 7 6 7 6 for a swing; a single number, the frames per beat, when the beat has no groups. Without a groove of its own, the beat is split into 4, 2, 3, 5 or 7 equal groups of at least 2 frames, the first that fits, such as 5 5 5 5 5 at 25 fpb; a prime, such as 23, stays whole. Click and type your own. Importing a PSG into an empty project sets it from the detected rows, grouped four to a beat (three or five where the beat divides that way) |
| Time signature (sig) | Click and type a new one, such as 3/4 or 6/8; a bare number keeps the denominator. PSG clips keep playing at the same times. Importing a PSG into an empty project sets 3/4 when its drum and bass patterns clearly repeat every three beats, 4/4 when they clearly repeat every four, and otherwise leaves it as is |
| Frame rate (fps) | Frames a second of the project's timecode and grid. Click it to pick another rate: the PSG clips that played at the old one play at the new one (see [Opening Files](#opening-files)), and clips at their own rate keep it. A clip's own rate is under **Frame Rate** in its right-click menu, which changes all the clips of its tune; a clip at another rate than the project's shows a warning such as `⚠ 50 @ 200 fps` |
| Master volume knob | Output volume in dB, from silence to +6 dB; rest the pointer on it or drag it to see the value. 0 dB, the tune as it is, sits about three quarters of the way round: double-click the knob to return to it. Each app remembers the volume across files and launches |
| Level meter | Stereo output level in dBFS, after the master volume, from −54 to +6 dB, 3 dB an LED. Green up to −6 dB, yellow for the last 6 dB below 0, and red only above 0 dB, where the output clips and the sound distorts. A peak shows at once and falls back at 48 dB a second. Once a channel has clipped, its last LED stays red: turn the master volume or the chips down, and click the meter to clear it |
| CPU meter | Left of the master volume knob. DSP: how much of each audio buffer's time the sound engine needs; near full, the sound can crackle. GUI: how busy the app's main thread is, which draws the window; near full, the timeline and scopes can stutter |

For keys, see [Keyboard and Mouse](#keyboard-and-mouse).

### Timeline

The timeline shows the loaded file as a clip on a track. Click anywhere on the ruler or timeline to seek to that position, or drag the playhead line to scrub. The playhead lands on the nearest grid line while **View → Snap Playhead to Grid** is on, and on the nearest frame while it is off or while you hold `Cmd`.

**Scrubbing.** Press on the playhead line and playback pauses; while you hold the button, the chips sound the frame under the playhead and hold it, as a chip does when nothing writes to it: tones and noise go on, an envelope or a timer effect that starts in that frame starts once and runs on. Drag, and the sound follows the playhead from frame to frame; let go, and the chips fall silent, with playback still paused. A click on the ruler or the tracks only moves the playhead.

**Stepping.** `Left` and `Right` move the playhead to the previous or next grid line, `Option+Left` and `Option+Right` by one frame. Stopped, a step sounds the frame it lands on, as scrubbing does, while you hold the key; holding it steps on and on, and a step past the edge of the view turns it a whole page, as **Follow by Page** does. During playback a step only moves the playhead, and the view follows it as Follow says.

Clips in the Player have no header: the notes take the whole track. A clip's warnings, such as an fps or chip clock that differs from the project's, sit over the top-left corner of its notes. The legend of the colours (channels A, B and C, the envelope E and noise N) appears once, at the top right of the tracks. For a Turbo Sound tune the tuning table and key, which name the notes, are detected from all its chips together, since each chip plays only part of the music, so the tune gets one key.

**Loop range.** The lower half of the ruler is the loop strip. It shows the loop range as a band with a triangle at each end, lit while looping is on (the Loop button in the transport bar, `Cmd+L`, or **Loop** in the Transport menu) and dim while it is off; with looping on, playback goes back to the start of the range each time it reaches its end. A line runs down the tracks from each end of the range, in the loop's colour while looping is on and grey while it is off. It starts where the playhead is: from before the range it plays into it, and from after the range it plays on to the end of the tune, as it does from a click there during playback. Drag on the strip to set a new range, which also turns looping on: outside the range, or anywhere on it while one of its ends is out of view or while it is the whole project. Drag an edge to move it, or, with both ends in view, drag the range to move it whole; edges snap to the grid, or to single frames while you hold `Cmd`. Double-click the strip, anywhere a drag would set a new range, to loop what is in view: the range runs between the grid lines in view, or up to the project's end when that is in view, and looping turns on. Zoomed to fit the project (`Shift+Z`), that loops all of it again. **Clear Loop** in the ruler's right-click menu puts the range back over the whole project and turns looping off. A click on the strip moves the playhead, as anywhere on the ruler; the playhead line itself can't be grabbed on the strip, so a loop edge under it can. The range covers the whole project, and follows its end as clips change, until you set another one; a tracker module that loops back past its start sets it from its loop to its end. The range and whether looping is on are saved with the project.

Scroll with the scrollbar under the tracks, the wheel, or by dragging the upper half of the ruler; zoom with the wheel, the ruler, or `=` and `-` (see [Keyboard and Mouse](#keyboard-and-mouse)). During playback the view follows the playhead, while **Follow** is on: the Follow button in the transport bar, lit while on, **Follow** in the Transport menu or the ruler's right-click menu, or `Cmd+Shift+F`. It is on by default and saved with the project; off, the view stays where you put it while the tune plays. **Follow by Scroll**, the default, keeps the playhead in the left third of the view and moves the tune under it; **Follow by Page** leaves the view still until the playhead reaches its edge, then turns to the next screen. Pick one in the Transport menu, the ruler's right-click menu, or with a right-click on the button, whose arrow runs into a bar by page. Each app remembers the choice; Viz mode and Render Video always scroll. Scrolling the view yourself during playback, with the wheel or the scrollbar, or by dragging the ruler or the tracks with the middle button, suspends following and dims the button: the view stays where you scrolled it until playback starts, stops, jumps to where you click or loops back, or you click the button. While you drag the playhead the view stays still.

**View → Zoom**, or **Zoom** in the ruler or PSG clip context menu, offers **Frames**, **Groove Rows**, **Beats** and **Bars**, plus fit, previous zoom and zoom in/out. The four levels give one frame, a beat or a bar 16 pixels, and an average groove row 32, so its frames are wide enough for the note decorations, using the tempo and meter at the playhead. Without a subdivision pattern, Groove Rows uses a quarter beat. A level the view is already at changes nothing while the playhead is in view; with the playhead out of view, it brings the playhead back to the middle. The scale is the same in musical, seconds and frames timecode formats; the visible grid and snap spacing can differ.

![A whole tune zoomed to fit the window](images/screenshots/whole-tune.png)

The whole tune in view, zoomed to fit.

**Previous Zoom** restores the previous horizontal position and scale without moving playback or undoing edits. Each zoom command or drag is one step; a continuous wheel or pinch gesture, or a held `=` or `-`, is one step. Scrolling and automatic playback following do not add steps. During playback, returning to a previous zoom suspends following, as scrolling does. History holds the last 64 views for the session and is not saved with the project.

### Viz Mode

**View → Viz Mode** (`F`), available once a tune is open, fills the screen with the tune alone: each track's notes, and at the right of each row its chip's A, B and C scopes. The notes sit on the scopes' dark background, so each row reads as one screen; drag the gap between the notes and the scopes to make the scopes wider or narrower. The transport, ruler, scrollbar and chip controls are hidden, and so are tracks without clips. `Space` still plays and pauses, and the view follows the playhead, even with **Follow** off. `F` again or `Esc` leaves Viz mode. It stays on for the next file you open, until you leave it or quit.

![Viz mode with stacked scopes](images/screenshots/viz-mode.png)

Viz mode, with the scopes stacked.

Each chip has a row of its own, in track order, and two keys arrange the rows:

- `V` switches what each row shows: **Notes and Scopes**, then **Notes** alone across the whole row, then **Scopes** alone across the whole row.
- `S` switches how a chip's A, B and C scopes are tiled: **Stacked**, A over B over C, in a column at the right of the notes; or **Side by Side**, A | B | C, in a band under the notes, whose gap above you drag to make the band taller or shorter. With the scopes alone, Stacked lists every channel down the screen and Side by Side makes a grid, a chip per row. `S` does nothing while the notes are shown alone.

For a moment after you enter Viz mode or press either key, the top of the screen shows both choices, each with the current one lit, and the key to leave. **View → Viz Options** picks a layout and a tiling directly, and a colour scheme: **Slate**, as above, or **Classic Black and White**, black throughout with white scopes and thin grey lines between them; the notes keep their A, B and C colours. **Note Decorations**, the noise band, the envelope's stripes on its notes and a tick where a frame restarts it, by writing its shape, the same one too, the markers of an envelope too low or a tone too high to show as a note, and a timer effect's edges, pulse fill and start tick, are drawn **Auto**, as on the timeline, once a frame is 3 pixels wide, or **Always**, at any zoom. μZX remembers these options, and **File → Render Video...** draws them too. In Viz mode the note lanes are a line between every two lanes, as **Grid Only** draws them, whether **View → Note Lanes** is **Piano Pattern**, **Scale** or **Grid Only**; **Hidden** hides them. The scopes' traces are a little bolder than in the chip's device.

### Rendering a Video

**File → Render Video...** renders the tune as a video, for YouTube and the like. Each frame shows what Viz mode shows, each track's notes and its chip's A, B and C scopes or what **View → Viz Options** chooses, and the view follows the playhead from the start of the tune to 3 seconds after its end. **Loops** in the dialog plays the loop range on the ruler that many more times: up to the end of the loop, the loop again, then on to the end of the tune and the 3 seconds; it is 0, no repeats, each time the dialog opens. The render runs faster than real time, with a progress bar and **Cancel**; when it is done, μZX offers to show the file. The sound is the tune without the master volume: that knob doesn't change it.

- **Show**, **Scopes**, **Colours** and **Decorations** are Viz mode's options, as in **View → Viz Options**: notes and scopes, notes or scopes; the scopes stacked or side by side; Slate or Classic Black and White; the notes' decorations Auto, once a frame is 3 pixels wide, or Always, which keeps them in a video zoomed out to beats or bars. Changing them here changes Viz mode too; in the Player, the view behind the dialog shows each choice.
- **Zoom** is the timeline zoom of the video: **As on screen**, the zoom of the view you see, or **Frames**, **Groove Rows**, **Beats** or **Bars**, the **View → Zoom** levels, which give one frame, beat or bar 16 pixels of the **Render** size, and a row 32, using the tempo and meter at the start of the tune.
- **ffmpeg** encodes the video. μZX finds it on the `PATH` and in the usual install folders; if it isn't found, install it as in [Installing FFmpeg](installation.md#installing-ffmpeg-for-video-export), or click **Choose...** to point to it.
- **Render** is the size the frames are drawn at, from 1280 × 720 to 3840 × 2160: the notes, scopes and labels are laid out as in a window that size. The lines, the grid, the lines between lanes and keys, the playhead, the scopes' traces and the rules between them, are as thick for the frame's height as in a window 960 pixels high, so they still show when the video is watched smaller: at 2560 × 1440 the lines are 2 pixels and the scope traces 3. **Output** scales the frames up by a whole number, up to 8K, each drawn pixel becoming a sharp square block: 1280 × 720 at ×3 makes a 4K video of a 720p view.
- **Frame rate**: 60, 50, 48, 30, 25 or 24 fps. At 60 the notes scroll most smoothly on most screens.
- **Video**: H.264 plays everywhere; HEVC (H.265) and AV1 make smaller files, for 4K and 8K. **Quality** is High, Very high or Near lossless. A codec your ffmpeg can't encode is greyed out.
- **Audio**: AAC 384 kbps, Opus 256 kbps or ALAC (lossless), 48 kHz stereo. **Normalize audio**, on unless you turn it off, scales the whole sound so its loudest peak is 1 dB below full scale: a tune that would clip comes down, a quiet one comes up, and the chips' **Volume** knobs then set only their balance. Off, the sound is as the chips play it, and anything over full scale clips.
- **Render...** asks where to save the `.mp4` file.

μZX remembers these settings, and the folder, for the next render.

The video is tagged with the project's info (see [Project Info](#project-info)): the title, author, year, album, genre and description go in the MP4's own tags, and the rest, such as the party and place, in its description tag, a `Label: value` line each.

### Rendering from the Command Line

The Player renders files to WAV, video or both without opening a window, to batch-render a folder from a script:

```bash
"/Applications/μZX Player.app/Contents/MacOS/μZX Player" --render-video --render-wav --loops 1 --turbo-sound --out ~/Renders ~/Tunes/*.pt3 ~/Tunes/Compo
```

- `--render-wav` writes `<name>.wav`, the sound of the video on its own: 24-bit 48 kHz stereo, from the start of the tune to 3 seconds after its end, normalized as **Normalize audio** in Render Video says.
- `--render-video` writes `<name>.mp4` with the settings Render Video last used: the size, frame rate, codecs, zoom and **Normalize audio**, and **View → Viz Options**, but for those its options give. None of them is saved, and the dialog keeps its own.
- Render Video's options, each taking one of the dialog's choices:
  - `--show notes-and-scopes`, `notes` or `scopes`; `--scopes stacked` or `side-by-side`; `--colours slate` or `classic`; `--decorations auto` or `always`: **Show**, **Scopes**, **Colours** and **Decorations**.
  - `--scopes-size <percent>`, a decimal if need be, `18.75` for 3/16: the scopes' share of the frame, as dragging the gap before them sets it in Viz mode: stacked, the column's width in percent of the frame's; side by side, the band's height in percent of the row's, from 15 to 70.
  - `--render 720`, `1080`, `1440` or `2160`: **Render**, the height the frames are drawn at; `--output <height>`: **Output**, a whole multiple of it up to 4320, so `--render 1440 --output 4320` makes an 8K video. A new render size alone keeps the output's size, or the nearest whole multiple to it, as the dialog does.
  - `--fps 60`, `50`, `48`, `30`, `25` or `24`; `--codec h264`, `hevc` or `av1`; `--quality high`, `very-high` or `near-lossless`; `--audio aac`, `opus` or `alac`; `--normalize on` or `off`.
  - `--ffmpeg <path>`: the ffmpeg to encode with, in place of the one found or chosen in the dialog.
- `--zoom frames`, `rows`, `beats` or `bars` renders the video at that **View → Zoom** level, and `--zoom screen` as on screen, in place of **Zoom** in Render Video; a tune never opened in the Player, at **As on screen**, would fit whole in one frame. `--zoom-in <n>` or `--zoom-out <n>` then zooms in or out n steps, as `=` and `-` do, each halving or doubling the time a pixel shows: `--zoom rows --zoom-out 1` is `Cmd+2` then `-`, a row 16 pixels wide.
- `--loops <n>` plays the loop range on the ruler n more times, as **Loops** in Render Video does, in both the WAV and the video, but only for a project or tune with looping on: the rest play once, so a folder of tunes can be rendered in one go. Without it, nothing loops.
- `--turbo-sound` renders the chip files of a Turbo Sound tune together, as the Player opens them, mixed into one stereo file named for the set: `song_1.psg` and `song_2.psg` make `song.wav`. Without it, each chip file renders on its own.
- `--out <folder>` puts the files there, making it if needed; without it, each goes beside its source. An existing file of the same name is replaced.
- Each other argument is a tune, a `.uzx` project, or a folder, whose tunes and projects are rendered, not those in folders inside it. A tune renders as the Player last played it, with its stereo and mutes, if it hasn't changed since.

It prints each file and its progress, and exits with 0 when every render was written, 1 when any failed, and 2 for an unknown option, a value an option doesn't take, or no files. It runs beside an open Player. On Windows, run it with `start /wait`; it prints nothing there, but the exit code tells.

### AY Chip and Level Meter

Each track ends on the right in its own AY chip and level meter, so a Turbo Sound tune shows one chip per track. Drag the gap to the left of the chips to make them wider, for wider scopes, or back down to their narrowest. Here you can adjust:

- **Chip clock frequency**: affects pitch of the whole output
- **Volume**: the chip's output volume in dB. At 0 dB, where a chip starts, its loudest peaks stay just under full scale; the knob goes from silence to +6 dB, which clips unless the tune is quiet. Double-click it, or any knob, to return to the default
- **Stereo mode**: mono, ABC, ACB, or custom channel panning. The Player remembers the layout and width last chosen and gives them to every PSG file it opens next; a saved `.uzx` file keeps its own
- Channel-level output settings: T, N and E turn a channel's tone, noise and envelope on or off. Each of A, B and C is on, muted (red) or soloed (emerald): a click mutes a channel that is on and turns a muted or soloed one back on; `Option`+click (`Alt`+click on Windows and Linux) solos it, a muted one too, or unsolos it. Several channels can be soloed, on any chips: while any is, only the soloed channels play. Soloing doesn't change the other buttons, and it isn't a step in Undo

The level meter to the right of the chip shows the track's level on the same scale and in the same colours as the transport's (see [Transport Bar](#transport-bar)): red is a level over 0 dB. A track over 0 dB does no harm by itself: the output clips only when the transport's meter, the sum of all tracks after the master volume, goes over 0 dB.

The A, B and C scopes show each channel as the chip outputs it, before the stereo mix and the volume. Each scope centres its channel on half the level the channel's volume reaches, or half the full scale while the envelope drives it, so the waveform holds still as it plays; at Gain 1 a channel at volume 15 fills the scope's height, and a silent one is a line across the middle. When playback stops, the scopes keep the last frame that played; while you hold a frame under the playhead (see [Timeline](#timeline)), they show it. If a refresh overlaps a sample update, the scopes hold the previous frame until the next successful refresh. Their trigger is Chip Sync unless you pick another in a scope's right-click menu: each picture is centred on a rise of its channel's tone, or of its envelope when the tone is off, so noise and the envelope don't shake it; a channel with only noise runs free. A channel a timer effect drives is centred where the timer's pattern starts over instead, so a pulse-width or sync-buzzer wave holds still; a timer slower than 20 repeats a second, and one playing a sample, leave the trigger to the tone and the envelope.

AY and standalone Scope displays start at 0.5× gain when the project has no saved gain.

While a timer effect drives a channel, a small stopwatch shows in the top right corner of that channel's scope, in the channel's colour (in Viz mode and rendered video too, where it is white under Classic Black and White): a timer has its volume or pitch, or the envelope or noise it is using. Each channel also has a **Timers on A/B/C enable** parameter, which has no switch on the panel for now; automate it to turn a channel's timers off: timers then no longer write that channel's volume and pitch, which play as the tune's frames have them, and the scope's stopwatch dims. Timers on what the channels share stay under the T, N and E switches: a timer that restarts the envelope under E, one on the noise under N.

When a tune's timer effects reach a chip that cannot play them, an orange `⚠` appears at the right of the chip's top row; hover it for the reason. It means the lanes and actions the timers read were not found, or a command names a timer, lane or action that is not there; those timer effects are left out and the rest plays. The sign stays until play starts again or the chip finds what was missing.

Right-click a scope for its settings: window size, gain and trigger. The Player's chips have no title bar; in Studio it turns the chip on or off (`⏻`) and has a menu (`☰`) with the scope settings and the chip's MIDI channels. Chips can't be removed or added in the Player, and its controls take no MIDI mapping.

A track is never shorter than its AY chip needs to show every control. When the tracks need more height than the window has, they scroll up and down.

<!-- guide-figure:player-ay-panel -->
![Player track devices](images/user-guide/player-ay-panel.png)

Chip type and clock, stereo controls, the three channel strips, and the track's level meter.
<!-- /guide-figure:player-ay-panel -->

## μZX Studio

A DAW-style editor for composing PSG chip music.

### Layout

<!-- guide-figure:studio-layout -->
![Studio layout with a selected PSG clip](images/user-guide/studio-layout.png)

Track headers are on the left, clips above, and the selected clip's parameter editor below.
<!-- /guide-figure:studio-layout -->

### Transport Bar

Same controls as μZX Player, plus the ones below. In a window too narrow for all of them, the ones at the left end of the bar go out of view first: widen the window to reach them.

| Control | Description |
|---------|-------------|
| Project tuning | The tuning of the project's notes, the first box at the left end of the bar: equal temperament (`12TET`) in a new project. It has no caption: the box is as wide as the tuning's name, and its tooltip says what it is. Click it to pick another: equal temperament, a just intonation or the Pythagorean tuning, each worked out for the clock of the chip a track plays on with A4 at 440 Hz, or a tracker's table (ProTracker, Vortex Tracker, Sound Tracker), which plays its own periods. A MIDI to PSG with **Project tuning** on plays it (see **Track Devices / Plugins** below). A PSG clip keeps the tuning detected or picked for it (see **Tuning table and key** under Timeline below). The change can be undone |
| Project key | The project's key, the box right of the tuning: `C major` in a new project. Click it to pick the key's tonic, one of the twelve notes in the menu's first column, or its scale, in the second: **Major**, **Minor**, the other five modes, and under them the other scales in submenus by family (minor variations, modes of the harmonic and melodic minor, pentatonic, blues, symmetrical, exotic and bebop). A click changes one of the two and keeps the other, so `D minor` becomes `D Dorian` with one click on **Dorian**. A just intonation or the Pythagorean tuning is built on the key's tonic, so the tonic changes how they sound; equal temperament and the tracker tables sound the same in every key. The scale changes no sound: it says which rows **Scale** note lanes shade. The change can be undone |
| Record | Arm recording |
| Automation Read | The first of the two square buttons right of the position, a line: lit while on, when parameters follow their automation curves during playback |
| Automation Write | The second of the two, a line through its points: red while on, when the controls you move are recorded as automation |

### Importing PSG Files

**File → Import PSG** (`Cmd+I`) picks one or more `.psg` files, `.taym` files or tracker modules (see [Opening Files](#opening-files)). One file goes on the selected track, or a new track when no track is selected; several files go on new tracks, one each, as do the other chips of a Turbo Sound module. Dropping `.psg` files, `.taym` files or tracker modules onto the window adds each on a new track. Clips start at the beginning of the project. Into a project with no clips, the files bring their title, author and the like into **File → Project Info...** (see [Project Info](#project-info)). A file of a Turbo Sound set brings up the same question as in the Player (see [Opening Files](#opening-files)).

### Rendering a Video

**File → Render Video...** works as in the Player: see [Rendering a Video](#rendering-a-video). Every track with clips is drawn as Viz mode shows it, a chip's scopes at the right of its row; tracks without clips are left out.

### Timeline

The timeline contains **tracks** stacked vertically. Each track has a **header** on the left and a **body** on the right. Between them, while a track shows a PSG clip as notes, every track has a narrow column for its keys (see **Tuning table and key** under [Clips](#clips)), unless **View → Keys** hides it; the timeline starts after it.

#### Track Header

| Control | Description |
|---------|-------------|
| Track name | Displays the track name; double-click to rename |
| R (Arm) | Arm track for recording |
| M (Mute) | Mute track output |
| S (Solo) | Solo this track (mutes all others) |
| I (Input) | Show/configure MIDI input |

#### Clips

Clips appear in the track body as coloured blocks. PSG clips visualize chip register activity as miniature graphics inside each block.

Along the top of each clip runs its **header**, in the clip's colour. A selected clip is lighter, header and body, with a ring in a pale tint of its colour around it. It shows the clip's name, then warnings, such as a PSG clip whose fps or chip clock differs from the project's, then details such as the tuning table and key. A selected PSG clip's header also shows the legend of its colours at the right edge of the view: channels A, B and C, the envelope E and noise N. The Player has no clip headers (see [Timeline](#timeline)). When a header is too short for everything, the legend goes first, then the details, then the warnings, and the name is shortened last. In Studio, click the header to select the clip; a click on a header never moves the playhead.

See [Reading PSG clips](psg-visualization.md) for an illustrated reference to tone, envelope, noise, channel ownership, and matching pitches.

**Tuning table and key.** When a PSG file is imported, μZX detects which tuning table the tracker used (ProTracker and Vortex Tracker tables, including the earlier versions of ProTracker tables #0 and #2 that PT 3.3 and older play; when none fits, a tuning fitted to the tune: equal temperament, or a just intonation on a tonic when that fits clearly better) and the key of the tune. A tracker module names its table, so nothing is detected: when μZX has that table, it is set on the clip as if picked in **Tuning and key…**, and only the key is detected on it. μZX has the tables of Pro Tracker 2 and 3 (#0 to #3, with the PT 3.3 versions of #0 and #2), Vortex Tracker's #4 and Sound Tracker's own (`ST`, used by `.stc` and `.stp`, which Pro Tracker's #1 copies with two notes changed); for other trackers' tables, such as ASC Sound Master's, the table is detected as for a PSG file. Detection never picks `ST`: from the notes alone it can rarely be told from PT #1, so it names PT #1. The clip header shows both, for example `PT #1  E minor`; a clip with no audible notes shows neither. Register values only fix the ratio of chip clock to pitch, so a fitted tuning names the clock too when the ZX Spectrum 128 or Pentagon clock brings A4 within a few cents of 440 Hz, for example `12TET 440 Hz Pentagon` or `5LJI E 440 Hz Pentagon`; the clock also decides the note names. The Atari ST and Amstrad clocks are never guessed, since a ZX table two semitones low looks like 440 Hz on the Atari ST; choose them in **Tuning and key…**. Otherwise A4 is given at the ZX Spectrum clock, for example `12TET 436 Hz`. When the Player opens a PSG file, from **Open** or from Finder or Explorer, its AY chip plays at that clock, so a tune detected as `12TET 440 Hz Pentagon` plays at 1.75 MHz; a tune on a tracker table keeps the default clock. A TAYM file states its chip's clock, so its fitted tuning is named at that clock instead of a guessed one, for example `12TET 440 Hz Atari ST`, and the Player plays it there. If the track's AY chip then runs at another clock than the fitted tuning's, the header shows a warning such as `⚠ Pentagon @ ZX Spectrum +23¢`: the tune was written for a Pentagon, the chip plays it at the ZX Spectrum clock, and every note sounds 23 cents higher than its name. Set the chip's clock in the AY panel, or the tuning's in **Tuning and key…**, to make them agree. A track shows its PSG clips as notes or as the chip's registers: right-click a clip and choose **Notes** or **Registers**, and every PSG clip on the track follows. In the Notes view, the PSG clips of a track share one pitch axis: the row spans the pitches of all of them, so a note is at the same height in every clip. The lanes are those of the clips' tuning table when the clips have the same one, as clips imported together do, whatever their keys; when the tables differ, the lanes are the project's tuning at the clock of the track's AY chip. Each clip's header, frame hover and **Tuning and Key…** still show its own. The table's notes become piano-roll lanes, a row for each note, so each note sits inside its row. **View → Note Lanes**, or **Note Lanes** in the right-click menu of the clip or of the keys' column, chooses how the rows are shaded. **Piano Pattern**, the default, carries the keys across the clip: the rows of the black keys are dark, the others light. **Scale** shades them by the clip's key instead: the rows of the notes in the key are light, the others dark, a minor key's notes being those of its natural minor and any other scale's its own, five rows an octave for a pentatonic. Either way the row of the key's tonic is lighter than the rest, a line parts two neighbouring rows of the same shade, as between B and C and between E and F in the piano pattern, and a brighter line below each C marks the octaves, whatever the key. Each clip shades the rows for its own key, or the project key's when it has none, so clips in different keys on one track each show their own, and where the key changes along a track, the next clip shows it. **Grid Only** shades no row: a line parts every two neighbouring rows, and the octave lines stay. **Hidden** draws no lanes. The lanes run across the whole clip. The timeline grid runs under the notes and shows through the rows, and where its beat and bar lines cross a lane line the brighter line shows. In a row too short to shade every note, less than 3 pixels a semitone, only the octave lines are drawn; in a very short row, nothing. Notes are drawn where the chip plays them and never snapped to a lane, so drift, bends and portamento stay visible. Beside the row stand its keys, in a column between the track header and the timeline (the first thing in the row in the Player, which has no track headers), a key beside each lane: the column takes none of the timeline, so it never covers a note, and it stays in place while the timeline scrolls. **View → Keys**, or a right-click on the column, chooses how they look. **Key Blocks**, the default, draws them as the edge of a piano roll: a block for each lane, white or black as the note's key on a piano, as wide as the column and as tall as its lane, with a line where two white blocks meet, between B and C and between E and F. When **Note Lanes** is **Scale** and every PSG clip on the track is in the same key, tonic and scale, its own or the project's for a clip without one, the blocks follow that key as the lanes do, as Ableton Live's piano ruler follows a clip's scale: the notes in the key are white blocks, the others black, and the key's tonic is named the boldest instead of C. When the clips' keys differ, the blocks stay a piano's. **Piano Keys** draws a piano keyboard: the black keys are shorter, and the white keys meet halfway along the black key between them. Either way the groups of two and three black keys show where C is, and the white keys are named, each at its right end, right of where a piano's black keys end, every C darker than the rest; the black keys have no names. The names say which note a key is, the same whatever key the clips beside them are in; a row too short to name every lane leaves the keys unnamed. Below 3 pixels a semitone, where the clips stop shading their rows, the keys are too short to tell apart: the column shows a line under each C instead, level with the clips' octave lines, with the C's name on it, and the names alone when the lanes are hidden; in a very short row it is empty. **Hidden** removes the column, and the timeline starts where the column did; **View → Keys** brings it back. The keys don't need the lanes: they stay when **Note Lanes** is **Hidden**. The column is as wide in every row and is there only while some track shows a PSG clip as notes; a row with no PSG clip, or one showing registers, leaves its part empty. **Note Lanes** and **Keys** apply to every track and are remembered across files.

A `?` after the label means the detection was a close call. Right-click the clip and choose **Tuning and Key…** to see the ranked tracker tables, then the fitted tunings (12TET, 5-limit and Pythagorean just intonations, each with its tonic and A4), and the keys, all with their scores, and the clip's pitch classes at sub-semitone resolution on the selected grid: a wrong grid shows as peaks between the lines, and the key's own pitch classes have brighter lines and labels than the others. For a fitted tuning, **Chip clock** chooses the machine the tune was written for and shows the A4 that gives: the score stays the same, but the notes are named for that clock. It is unavailable for tracker tables, which play the same register values on any clock. Detection tells the major keys from the minor ones only. The box right of the keys sets the key's scale to any other, a mode or one of the scales in its submenus, keeping the tonic: pick `D minor`, then **Dorian**, for D Dorian. A key in such a scale is none of the detected ones, so the key box shows its name instead of a score. Picking a tuning, clock, key or scale stores the choice with the clip; **Use detected** removes it. **Tuning Tables…**, under the histogram, closes this window and opens the Tuning Tables window, as **Settings → Tuning Tables…** does. Files imported together, such as the chips of a Turbo Sound tune, are one tune: their tuning and key are detected from all of them, and a choice on one clip applies to all. Unless you picked a key yourself, the key is worked out again on the table you pick, since another table can name every note differently. The window follows the clip as you edit it and closes when the clip is deleted or another file is opened. ProTracker tables #0 and #3 differ only by a semitone, so a tune written for #0 is shown on #3 with every note named a semitone higher; pick the table to correct it.

![The Tuning and Key window](images/screenshots/tuning-and-key.png)

**Tuning and Key** for Chocolate Chip: ProTracker's table #2, in F major. The tall peaks stand on the grid's lines, so the table fits.

**Tempo inspector.** Right-click a PSG clip and choose **Tempo Inspector…** to see what the tempo detection reads in the clip's tune and why it answers as it does, or gives no tempo. It reads the registers alone, as for a PSG file: a tracker module's own rows are not kept with the clip. Facts at the top state the answer: **Tempo**, with what a beat is made of; **Rows**, whether they were detected, with the share of the row evidence the best row grid has against the 80% a grid must have; and **Meter**. **Project** is what the project has now: its tempo, and how many frames its beat lines are before or after the detected beats. They differ when the tune does not start on the detected grid, so that the import left the clip where it was. Row evidence is what the registers say, frame by frame, for a tracker row starting there. Below the facts:

- **The grid map** has a column for every few seconds of the tune and a row for every grid from 2 to 40 frames; a cell is brighter the more of that stretch's row evidence is on one such grid. A tune at one speed is a bright line across, with its multiples under it. A line that stops, or moves to another row, is a part at another speed; a line that fades and returns is a row that slips a frame. The colours run up to the map's own brightest cell, whose share is named under the map (**Brightest**), so a tune no grid holds still shows its faint lines: a groove of many rows is one, at the frames its round lasts.
- **The phase map** takes the grid map's place while **Phase map** is on, as it is when no row grid was found. It is the tune folded at the beat cursor: a column for every four beats, a row for every frame of the beat, brighter the more of that stretch's row evidence starts on that frame. The rows of the beat are bright lines across, and the gaps between them are the groove: lines at frames 0, 7, 15 and 23 of 31 are 7-8-8-8. A line that steps down is a row a frame longer than the beat allows; lines that slope all through the tune are a beat that is not a whole number of frames. Ticks at its left edge mark the rows detected.
- **The evidence strip** shows a few seconds around the playhead frame by frame: what channels A, B and C say for a row starting on each frame (warm) or against (cool), what the chip's envelope and noise say (**E+N**: an envelope restart, a change of the envelope's period or of the noise period, which belong to no one channel), and in the **Sum** row their sum where it makes a row start probable. Marks above it are the detected rows, longer where a detected beat starts; marks below are the beats of the cursor. Lines through it are the project's beat lines, a bar line brighter: the metronome clicks on these, so a click that comes before a long mark is a project grid that is ahead of the detected beats.
- **The repeat plot** shows a repeat score for every lag in frames, up to four beats: a high score means the row evidence repeats after that many frames. The band is the beat lengths the 80 to 170 BPM range permits; the dashed line is the minimum score for a beat when no row grid holds. A triangle marks the beat detected.
- **The bars** right of the repeat plot show the share of the whole tune's row evidence on each uniform row grid, of 2 to 16 frames a row, against the 80% a grid must have; the detected grid's bar is lit.
- **The beats table** lists the beats that were weighed, with how well drums and bass, the rows' accents and the row evidence (**Repeat**) repeat at each.

![The Tempo Inspector](images/screenshots/tempo-inspector.png)

The Tempo Inspector on the same tune: a beat of 18 frames, in rows of 5 and 4 frames by turns.

The **beat cursor** is a beat in frames you choose: click or drag in the repeat plot, where it goes to the nearest peak, or click a bar or a line of the table. The top bar shows its tempo; its doublings are marked in the plot, its row in the grid map, and its beats under the strip. **Set as project tempo** makes it the project's tempo without moving any frame. On the detected beat it puts the whole detection on the project, as opening the file would: the groove of the detected rows, and the time signature when the meter is clear, which repairs a project saved with a tempo that an earlier version got wrong. On another beat it sets the tempo alone, with the grid's usual groups. **Metronome** turns on a click on every beat, louder on the first beat of each bar, while the inspector is open, so the tempo and the bar lines can be judged by ear; the Play button, the transport bar's own, or `Space` starts and stops playback, and a click in the grid map or the strip moves the playhead there. Each panel has a title that says what it shows, and the line under the table explains what is under the pointer. The inspector closes when the clip is deleted or another file is opened.

Click a clip's header to select it; a click in its body only moves the playhead. The Details Panel updates to show clip-specific editors.

#### Ruler

A time ruler runs along the top of the timeline. The display format switches between bars/beats/frames and mm:ss depending on settings. Its lower half is the loop strip, as in the Player: see **Loop range** under [Timeline](#timeline).

#### Zoom and Scroll

- **Wheel** over the tracks: scroll tracks vertically when they don't fit
- Horizontal scroll and zoom work as in the Player; see [Keyboard and Mouse](#keyboard-and-mouse).
- Drag the resizable edge on the track header area to resize the header column.
- Drag the bottom edge of a track row to resize track height.

### Details Panel

The panel below the timeline is tabbed. Available tabs depend on what is selected.

#### PSG Parameter Editor

When a PSG clip is selected, the parameter editor appears. It shows an automation curve for a chosen PSG parameter over time.

- **Parameter list**: left sidebar lists available parameters (Tone Period A/B/C, Noise Period, Envelope Period, Volume, etc.). Click to switch.
- **Curve area**: shows the value of the parameter across the clip duration. Click to add points; drag points to edit.
- The curve aligns with the timeline grid.
- On the envelope's rows (**Envelope: Period**, **Envelope: Shape**, **Envelope: Retrigger**) a line down the row marks each restart of the envelope, including one with the same shape, where the curve stays flat.

<!-- guide-figure:studio-psg-editor -->
![PSG parameter editor](images/user-guide/studio-psg-editor.png)

Choose a register parameter in the list to inspect its values against the timeline grid.
<!-- /guide-figure:studio-psg-editor -->

#### Track Devices / Plugins

When a track is selected, the Devices panel shows the plugin chain on that track (e.g., the AY chip instrument plugin). Click **+** between device slots to insert a new plugin.

**MIDI to PSG** turns MIDI notes into notes for the first AY chip after it on the track, at that chip's clock: set the clock in the AY chip, never in MIDI to PSG. With **Project tuning** on, as in a new MIDI to PSG, it plays in the project's tuning and key, set by the two boxes at the left end of Studio's transport bar, and follows them when they change. Turn it off to play the plugin's own **Tuning preset** instead; the preset can't be picked while Project tuning is on. In a project saved by an earlier version, Project tuning is off, so the project sounds as it was saved. Equal temperament and the just intonations are computed for the chip's clock, so they stay in tune on any clock. A tracker table plays its own periods, made for one clock; when the chip runs at another, the panel shows how far every note sounds off, such as `⚠ Pentagon @ ZX Spectrum +23¢`. Set the chip's clock to the table's to play the table as written.

MIDI to PSG plays the notes of every MIDI channel on the chip's three channels, several notes of one MIDI channel too. Velocity sets a note's volume, then polyphonic aftertouch, or channel pressure on channels 2 to 16. The pitch wheel bends the notes of its channel: up to two semitones on channel 1, where a keyboard plays, and up to 48 on channels 2 to 16. Both are as MPE has them, so a clip in MPE mode plays each note with its own bend and pressure. When more than three notes sound, the ones with the highest priority play: a note's priority is its MIDI channel's number, or the value of controller 86 on that channel, and among equals the newest note plays. A note that lost its place comes back when a chip channel frees. A note stays on its chip channel while it plays. Controller 10 (pan) on its MIDI channel puts its notes on the chip channel nearest to that place in the AY chip's **Layout**, and nowhere else: of the notes that ask for one chip channel, the one with the highest priority plays and the others are silent, and notes without a pan play on the chip channels left.

Controllers on a MIDI channel set how its notes sound. A switch is on from 64 and off below, so a button or the upper half of a knob turns it on. Controllers 80, 81 and 82 switch the tone, noise and envelope, and controller 2 sweeps the noise period from the highest noise at 0 to the lowest at 127. Controller 85 is a switch that makes the channel's notes drive the chip's envelope: their pitch is the envelope's pitch, whatever its shape. A triangle takes two of the envelope's periods to repeat, so it gets half the period a sawtooth has at the same note. With the tone off as well, such a note takes no chip channel and only moves the envelope under the other notes; with its envelope on, it is a buzzer by itself. A note that drives the envelope lets it run on; controller 83 on its channel, from 64, restarts the envelope, with a note or inside one.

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

**μZX Instrument** before MIDI to PSG shapes each note with its amp and pitch envelopes, a vibrato and a tremolo, and sends it on a MIDI channel of its own, from 2 to 16, so every note of a chord has its own pitch. **Vibrato** bends the pitch up and down by its **Depth** in semitones, **Rate** times a second, starting **Delay** seconds into the note. **Tremolo** lowers the level by up to its **Depth** in percent, **Rate** times a second. Each is off at a depth of zero, and each note has its own, starting with the note. The instrument plays up to fifteen notes at once and leaves it to MIDI to PSG which three sound. The controllers above still go to the instrument on the channel the notes are played on: they apply to those notes, and a note's priority is that channel's number.

**PSG output channels** in the device's menu are the four MIDI channels MIDI to PSG sends the chip's controllers on; set them to the AY chip's **MIDI channel range**. No MIDI on any channel passes through MIDI to PSG.

**Track → Render to Audio** renders the selected track to a WAV. When the render succeeds, Studio adds and selects a new audio track and mutes the source. **Undo** removes the new track and restores the source's previous mute state. Choose **Cancel** in the progress window to discard the render and keep the source as it was.

**Track → Render to PSG** renders what the selected track's MIDI to PSG tells the chip, as register writes at 50 frames a second. It is available when the selected track has MIDI to PSG. When the render succeeds, Studio writes a `.psg` file named after the track into the project's Renders folder (a folder named after the project with `.Renders` at its end, beside the `.uzx` file), adds and selects a new track with the rendered PSG clip and an AY chip at the clock the notes were tuned for, and mutes the source. **Undo** removes the new track and restores the source's previous mute state; the file stays. **Cancel** in the progress window discards the render.

<!-- guide-figure:studio-devices -->
![Studio track device chain](images/user-guide/studio-devices.png)

Selecting the track reveals its devices, including the AY chip emulator.
<!-- /guide-figure:studio-devices -->

## μZX Tuning

An editor for generating and previewing AY chip tuning tables, in a window of its own.

### Layout

The Player and Studio open the Tuning window from **Settings → Tuning Tables** (`Cmd+Shift+T`).

<!-- guide-figure:tuning-layout -->
![Tuning tables, controls, and note grid](images/user-guide/tuning-layout.png)

Choose a table on the left; pitch and preview controls sit above the note grid, with CSV export below.
<!-- /guide-figure:tuning-layout -->

### Controls

#### Tuning Table List

Lists all available built-in tuning tables (equal temperament, just intonation, historical scales, etc.). Click a row to load and preview that tuning.

#### Chip Clock

Sets the AY chip clock frequency in Hz. This affects how register period values map to musical pitches. Common values:

| Platform | Clock |
|----------|-------|
| ZX Spectrum (PAL) | 1,773,400 Hz |
| ZX Spectrum (NTSC) | 1,789,773 Hz |
| Amstrad CPC | 1,000,000 Hz |

Select a preset from the dropdown or type a custom value.

#### A4 Frequency

Sets the concert pitch reference for A4 in Hz (default 440 Hz). Drag the slider or click the number to type a value; double-click the slider to return to 440 Hz.

#### Reference Tuning

Selects the base tuning system (e.g., equal temperament, Pythagorean, various just intonation variants). This determines the interval ratios used when computing the tuning grid.

#### Key / Scale

- **Key**: root note (C, C#, D … B)
- **Scale**: scale type (chromatic, major, minor, pentatonic, various microtonal scales)

The tuning grid updates to show only the notes in the selected scale.

#### Play Controls

Audition notes through the AY chip emulator.

| Control | Description |
|---------|-------------|
| Play Chords | Play selected note as a chord |
| Play Tone | Enable tone generator for preview |
| Retrigger Tone | Retrigger note on each click |
| Play Envelope | Enable AY envelope generator |
| Envelope Shape | Triangle or sawtooth |
| Modulation Mode | Choose modulation behavior |

Click a cell in the tuning grid to hear the corresponding note. Starting another preview replaces the current one. Changing the tuning stops the preview and clears its note highlights.

#### Export Button

Click **Export to CSV** to save the current tuning table as a `.csv` file for use in a spreadsheet or further conversion.

### Tuning Grid

The main grid displays the computed AY period register values for each note across multiple octaves. Columns are notes, rows are octaves. The cell colour shows the tuning error relative to the ideal frequency (cents deviation). Envelope periods are those of the chosen **Envelope Shape**, as the preview plays them: a triangle's period at a note is half a sawtooth's, and a tone keeps in step with it when its period is a multiple of 32, where a sawtooth needs 16.

Click a cell to preview the note through the AY emulator using the current play control settings.

## Keyboard and Mouse

`Cmd` is `Ctrl` and `Option` is `Alt` on Windows and Linux; on a Mac, `Ctrl`+click works as a right-click. Keys are ignored while a text field is being edited. Buttons, knobs and menus never take the keys, and `Tab` moves nothing: after a click on one, the keys still play and step.

### Keyboard

| Key | Action | Apps |
|-----|--------|------|
| `Space` | Play / Pause | Player, Studio |
| `Home` or `Cmd+Left` | Rewind to start | Player, Studio |
| `End` or `Cmd+Right` | Jump to end | Player, Studio |
| `Left` / `Right` | Step the playhead to the previous / next grid line; stopped, the frame it lands on sounds while the key is down; **Transport → Step Back / Step Forward** in the menu | Player |
| `Option+Left` / `Option+Right` | Step the playhead one frame back / on, sounding it the same way; **Transport → Frame Back / Frame Forward** in the menu | Player |
| `Cmd+L` | Loop on / off: playback repeats the loop range on the ruler | Player, Studio |
| `Cmd+Shift+F` | Follow on / off: playback scrolls the view to the playhead; while suspended, follows again | Player, Studio |
| `=` or `+` | Zoom in around the playhead | Player, Studio |
| `-` | Zoom out around the playhead | Player, Studio |
| `Cmd+1` | Zoom to Frames (16 px per frame) | Player, Studio |
| `Cmd+2` | Zoom to Groove Rows (16 px per average row; a quarter beat without subdivisions) | Player, Studio |
| `Cmd+3` | Zoom to Beats (16 px per beat) | Player, Studio |
| `Cmd+4` | Zoom to Bars (16 px per bar) | Player, Studio |
| `X` | Previous zoom: restore horizontal position and scale | Player, Studio |
| `Shift+Z` | Zoom to Project: fit the whole project | Player, Studio |
| `Z` | Zoom to Selection | Studio |
| `Cmd+O` | Open file | Player, Studio |
| `Cmd+I` | Import PSG files, TAYM files or tracker modules: one goes on the selected track, several on new tracks | Studio |
| `Cmd+N` | New project | Studio |
| `Cmd+S` | Save | Player, Studio |
| `Cmd+Shift+S` | Save As | Player, Studio |
| `Cmd+Z` / `Cmd+Shift+Z` | Undo / Redo, such as AY chip settings or a clip's tuning; `Ctrl+Y` also redoes on Windows and Linux | Player, Studio |
| `Delete` or `Backspace` | Delete the selected clip, track, or device | Studio |
| `Cmd+T` | Add track | Studio |
| `Cmd+Shift+T` | Open Tuning Tables | Player, Studio |
| `Cmd+,` | **Audio Settings...**, and in Studio the MIDI ports too; on macOS, **Settings...** in the app menu, next to **About** | Player, Studio |
| `F` | Viz mode on / off: full screen, only the notes and each chip's scopes | Player |
| `V` | In Viz mode, show notes and scopes, then notes, then scopes | Player |
| `S` | In Viz mode, stack each chip's scopes or set them side by side | Player |
| `Esc` | Close the Settings, Plugins, About, or Check for Updates window; in the Player, leave Viz mode | Player, Studio |
| `Cmd+Q` | Quit | Player, Studio |

### Mouse and trackpad (timeline)

| Gesture | Where | Action |
|---------|-------|--------|
| Click | Ruler or tracks, outside clip headers and the keys' column | Move the playhead, snapped to the grid when **View → Snap Playhead to Grid** is on, else to single frames |
| Click | Clip header (Studio) | Select the clip, leaving the playhead where it is |
| Drag the playhead line | Upper half of the ruler, or tracks | Pause and scrub: the frame under the playhead sounds and holds while the button is down; hold past either edge to scroll. Snaps as a click does |
| `Cmd`+click, `Cmd`+drag the playhead line | Ruler or tracks | Same, snapped to single frames |
| Wheel or swipe | Ruler or scrollbar | Scroll horizontally |
| Wheel or swipe | Tracks (Player) | Scroll horizontally; when the tracks don't fit the window, the wheel scrolls them vertically and a sideways swipe scrolls the timeline |
| Sideways swipe | Tracks | Scroll horizontally |
| Drag | Upper half of the ruler | Sideways scrolls, up/down zooms (down zooms out), diagonally both; a drag keeps to the direction it starts in |
| Drag | Loop strip (lower half of the ruler): outside the loop range, or on it while one of its ends is out of view or it is the whole project | Set a new loop range, snapped to the grid, and turn looping on |
| Drag a loop edge, or the loop range with both ends in view | Loop strip | Move that edge, or the whole range, snapped to the grid |
| `Cmd`+drag | Loop strip | Same, snapped to single frames |
| Double-click | Loop strip, where a drag would set a new range | Loop what is in view, between grid lines, or up to the project's end when that is in view; looping turns on |
| Middle-drag | Tracks | Same as dragging the upper half of the ruler |
| `Shift+Wheel` | Ruler or tracks | Scroll horizontally |
| Drag | Scrollbar under the tracks | Scroll horizontally |
| Drag | Gap left of the AY chips, or of the stacked scopes in Viz mode (Player) | Make them wider or narrower |
| Drag | Gap above the side-by-side scopes in Viz mode (Player) | Make them taller or shorter |
| `Cmd+Wheel` | Ruler, tracks or scrollbar | Zoom around the mouse pointer, or around the playhead while it is followed |
| Pinch | Ruler, tracks or scrollbar | Same as `Cmd+Wheel` |
| Wheel | Tracks (Studio) | Scroll tracks vertically |
| Right-click | Ruler | Zoom, timecode format, **Clear Loop**, Follow, and snap options |
| `Option`+click | A, B or C button of an AY chip | Solo the channel, a muted one too, or unsolo it (emerald when soloed); while any channel is soloed, on any chip, only soloed ones play. A plain click turns a soloed or muted channel back on |
| Right-click | Scope of an AY chip | Scope settings: window size, gain, trigger mode and level |
| Right-click | Knob, slider, or switch (Studio) | MIDI mapping: learn a controller, pick a CC, or clear it |
| Right-click | Keys' column, left of the timeline | **Keys**: **Piano Keys**, **Key Blocks** or **Hidden**; **Note Lanes**: **Piano Pattern**, **Scale**, **Grid Only** or **Hidden** |
| Right-click | PSG clip | Notes / Registers view of the clip's track, **Note Lanes** (in the Notes view), **Show Hex Values on Hover**, the tune's frame rate, tuning table and key picker, tempo inspector |
| Rest the pointer for 2 s | PSG clip | The frame under it as a table: where it is (`Time` in minutes, seconds and frames, `Frame`, `Bar` in bars, beats and frames); each channel's period, Hz, nearest note of the clip's tuning with the cents off it, volume and tone, noise and envelope switches; the envelope's and the noise's; then each timer running there with what began it, its pitch, note and duty, and a column for each of its steps: the interval, and the value each register it holds gets. What the frame changed is bright, the rest dimmed. Moving the pointer closes it; Shift, Ctrl, Option and Cmd don't, so a screenshot shortcut can capture it |
| Click | fps in the transport bar | Pick the project's frame rate; the PSG clips at the old one follow |
| Click | The tuning or the key, the two boxes at the left end of the transport bar (Studio) | Pick the project's tuning or key |
| Click | Automation Read or Write, the two buttons right of the position in the transport bar (Studio) | Turn reading or writing automation on or off |
| Double-click | Track name (Studio) | Rename |
| Double-click | Knob or slider | Return it to its default: 0 dB for the master volume and a chip's Volume |
| Click | Level meter in the transport bar | Clear the red LED that a clipped output leaves lit |
| Drop `.psg` files | Anywhere in the window | Player: open them together, each on its own track (or drop a `.uzx` project to open it); Studio: add each on a new track |

## File Formats

| Extension | Description |
|-----------|-------------|
| `.psg` | Raw PSG register dump, the standard format for AY chip music |
| `.taym` | [TAYM](https://github.com/ruguevara/taym): an AY tune's frames with timer effects (PWM, sync-buzzer, samples), opened as a PSG clip that plays them (see [TAYM Files](#taym-files)) |
| `.pt3`, `.pt2`, `.pt1`, `.vt2`, `.txt`, `.stc`, `.st1`, `.st3`, `.stp`, `.asc`, `.as0`, `.sqt`, `.psc`, `.psm`, `.gtr`, `.ftc` | ZX Spectrum tracker modules, opened and imported as PSG register dumps with their title, author, note table and rows (see [Tracker Modules](#tracker-modules)) |
| `.mtc`, `.mct` | zxtune's Multitrack Container: a tune of several chips, each from a PSG file or a tracker module of its own, in one file, as zxart.ee keeps Turbo Sound sets (see [Tracker Modules](#tracker-modules)) |
| `.uzx` | μZX project: a timeline with its tracks, clips and settings. A project saved by a newer μZX doesn't open in an older one: it says so and leaves the file untouched |

### Tracker Modules

μZX opens ZX Spectrum tracker modules as well: Pro Tracker 1, 2 and 3 (`.pt1`, `.pt2`, `.pt3`, Turbo Sound PT3 files included), Vortex Tracker II text modules (`.vt2`, or `.txt` from its early versions; Turbo Sound files included), Sound Tracker (`.stc`, `.st1`, `.st3`), Sound Tracker Pro (`.stp`), ASC Sound Master (`.asc`, `.as0`), SQ-Tracker (`.sqt`), Pro Sound Creator (`.psc`), Pro Sound Maker (`.psm`), Global Tracker (`.gtr`) and Fast Tracker (`.ftc`). The format is recognised from the file's content.

μZX plays the module with [zxtune](https://github.com/vitamin-caig/zxtune)'s players up to where the tune loops and opens the result like a PSG file: each AY chip on its own track, two or three for Turbo Sound, named after the module's title, or after the file when the module has none. The title, the author and the tracker the module names become the project's info when it opens into a project with no clips (see [Project Info](#project-info)).

The module also brings what a PSG file lacks: its note table becomes the tune's tuning table when μZX has that table (see **Tuning table and key** under μZX Studio's Timeline), and its rows set the tempo (see the BPM control under [Transport Bar](#transport-bar)). A module loops, so opened as a project of its own, as the Player opens it or Studio imports it into an empty project, it plays looping: the loop range runs from where it loops, after an intro or at its start, to its end (see **Loop range** under [Timeline](#timeline)). Imported into a project with clips, only a module that loops back past its start sets the loop range, and looping stays as it was. A Vortex Tracker module also brings the chip clock and the frame rate it was written for, such as a Pentagon's 1.75 MHz and 48.828 Hz; the clock is set on the tracks the module gets to itself, and the frame rate on the project. Other tracker modules store neither, and none stores the chip type or stereo layout, so those stay as they are.

**MTC files.** An `.mtc` file, zxtune's Multitrack Container, holds a tune whose chips each come in a file of their own, such as the two PSG files of a Turbo Sound set; zxart.ee keeps such tunes this way, and names a few of them `.mct`. μZX opens it as one tune, each chip on its own track in the file's order. Each PSG file or tracker module in it opens as it would on its own, and each chip keeps its own length, as in a Turbo Sound set. The tune's title, author and description come first, then what each file in it says of itself; the note table, rows and loop are those of the first file that has them. An MTC with a file μZX can't play, such as a TurboFM chip's, doesn't open. An MTC states no frame rate, and the PSG files in it seldom do, so a tune written for 200 Hz usually opens four times too slow (see [Opening Files](#opening-files)).

### TAYM Files

μZX opens `.taym` files: [TAYM](https://github.com/ruguevara/taym) is an interchange format for AY music with timer effects, exported by trackers such as Bitphase. A timer effect writes chip registers many times within a frame, which makes sounds a PSG file cannot hold: pulse-width modulation, sync-buzzer, samples. A TAYM opens like a PSG file, each AY chip on its own track named after the tune's title, and its timer effects play with it, each write at its own sample.

The clip draws each timer effect as a note at the pitch of what the timer writes, in the colour of what it drives: a channel's colour for its volume or pitch, the envelope's for its shape, or the channel's when one channel plays the envelope alone, and grey for the mixer and the noise period, which no channel owns. A timer that writes a channel's volume is as opaque as a tone at the loudest volume it writes, so a quiet effect is faint. A timer's note is a dim bar between two bright edges, where a tone's is solid; the denser the bar, the longer the pulse stays on in each cycle, and a tall note fills from its bottom as high as that share of the cycle, so a sweeping pulse width rises and falls like a meter. A short tick marks where a timer starts.

What else the timer writes is drawn on its note as on a frame's notes: the envelope's stripes, in the direction of its shape, where it restarts the envelope or puts a channel on it, and thin vertical lines where it changes a period: in the note's colour for a tone period, light grey for the noise period, the envelope's colour for the envelope's period. These are note decorations: zoomed out, as the envelope's stripes are, a timer's note is filled like a tone's (see **Note Decorations** under Viz mode).

A timer's note shares its lane with a tone or another timer at the same pitch, each taking part of its height. A timer whose writes do not repeat, such as a sample, or that writes one value over and over, is a thin bar along the bottom of the clip. A tone the tune's frames leave at volume 0 is drawn where a timer effect gives its channel a volume, and counts for the clip's tuning there.

Resting the pointer on a frame lists the timers running there under the chip's rows (see [Keyboard and Mouse](#keyboard-and-mouse)); what a timer command at that frame set is bright, the rest dimmed.

Each chip's clock and chip type (AY or YM) are set on the track it gets, if the tune has that track to itself, and the frame rate on the project. A chip the TAYM says is heard in mono, plain or as the Atari ST's single output, gets **Width** 0 in the AY panel; the other layouts leave the width as it was. A TAYM that states a loop plays looping in the same way, from its loop to its end, as a tracker module does; one without a loop, like a PSG file, leaves looping off. A TAYM exported by Bitphase also names its tuning table and the row lengths the tune mostly repeats: the clip takes that table, or that A4 for a custom 12TET table, instead of the detected one, and the tempo and groove follow those rows instead of detected ones. A TAYM has no patterns to say where its bars start: when it loops back past its start and the loop runs a whole number of bars to the end, its loop starts a bar, so the loop's start and end are bar lines, and the frames before the first bar line get rests before them, as an audible lead-in does.

When play starts, lands or resumes inside a timer effect, the effect plays from there, starting its pattern over; so does a clip trimmed at its start inside one. A PSG clip without timer effects stops those of the clip before it. A chip plays up to twelve timers; a file that needs more opens without those effects and μZX says so. Chips other than AY and YM are left out.

## If Something Goes Wrong

- **No sound.** An **Audio Problem** message says what is wrong with the audio device: none is selected, it could not be opened, it isn't running, or it runs at a sample rate under 44.1 kHz. Click **Open Audio Settings**, or open them later with `Cmd+,` (**Settings → Audio Settings...**; on macOS, **Settings...** in the app menu), and pick an output device at 44.1 kHz or more. If the device works and you still hear nothing, look at the level meters: no output there means the master volume knob, a chip's **Volume**, or its A, B and C channels, muted in red, are turned down.
- **Crackles.** The **DSP** bar of the CPU meter near full means the sound engine can't keep up: pick a larger buffer size in the audio settings.
- **A file doesn't open.** **Can't Open File** means it isn't a PSG file, a TAYM file, a tracker module μZX reads or an MTC of those, or it holds no music; `.ay` files, which hold Z80 code, aren't among them, nor is an MTC with an FM chip's track. **Can't Open Project** saying a project "was saved by a newer μZX" means this app needs [updating](installation.md#updating).
- **A tune plays two or four times too slowly.** It was written for 100 or 200 Hz, which most PSG files don't record: pick its rate under **fps** (see [Opening Files](#opening-files)).
- **The app doesn't start.** On macOS the first launch needs **Open Anyway** ([Installing on macOS](installation.md#installing-on-macos)); on Windows, **More info → Run anyway** ([Installing on Windows](installation.md#installing-on-windows)). Check the [system requirements](installation.md#system-requirements) too.

## See Also

- [Installation](installation.md): system requirements, installing, FFmpeg and updating
- [ROADMAP.md](ROADMAP.md): planned features and release milestones
- [Tuning systems](design/tuning.md): background on tuning theory used in μZX Tuning
- [Vision](motool/vision.md): long-term project vision
