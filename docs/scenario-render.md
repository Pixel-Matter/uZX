# Scenario render

A hidden Player option for making the Player's own videos, such as its promo: it renders the Player's window
as a JSON scenario plays it, offline and frame by frame, so nothing drops a frame. It is not in the menus
or the usage, and users don't need it.

```sh
"μZX Player" --render-scenario promo.json --out promo.mp4 [--ffmpeg <path>] [<tune file>...]
```

Without `--out`, the video goes beside the scenario, named after it. Tune files given on the command line
replace the scenario's `tune`. It needs no sound device and shows no window or dialog. On Linux under Xvfb, the
app doesn't quit by itself once it is done, as with `--render-wav` and `--render-video`: stop it once it prints
`-> <file>`.

## Recording a scenario by hand

A rough cut can be played in the Player and recorded as a scenario, then edited and rendered. Quit the Player,
then start it with `UZX_RECORD_SCENARIO` set to the scenario's file:

```sh
UZX_RECORD_SCENARIO=~/rough.json "/Applications/μZX Player.app/Contents/MacOS/μZX Player"
```

Open the tune, set it up, and press Play: the recording starts there, at the playhead and the window's size.
While the tune plays, zoom, switch Viz mode and its layout, scopes and colours, turn channels and their T, N
and E switches on and off, solo them, turn Follow on and off, loop, and click or drag the playhead. The file is
written each second and on quitting, with an event a line, and keeps one tune: opening another ends it.

- **Time.** The video's clock runs only while the tune plays: a pause is cut out, and where the playhead was
  moved during it is a `seek` on playing again.
- **Jumps.** Clicking the playhead, a loop going round and dragging the playhead while it plays are `seek`s,
  a dragged one many of them. A render plays each stretch on, so the sound of a drag is not a scrub's.
- **Zoom.** A zoom gesture is one `zoom` over the time it took, in `seconds` of the timeline across the view,
  around the playhead. In Viz mode the window is full screen, so a render in the recorded window size shows
  a little less of the timeline there.
- **Start.** The render opens the tune as the Player left it, so the recording sets at `0` Viz mode, Follow,
  the zoom, and each switch it changes later, as it was at the start.

## How it renders

The window's content, the `PlayerDocumentComponent` the Player shows, is built off screen at the scenario's
window size and drawn at its `scale`, so `1280 x 720` at scale `1.5` makes 1920 x 1080 frames as a Retina
screen would draw them, not scaled-up pixels. The window's title bar and, on Linux and Windows, its menu bar
are not drawn. `VideoRenderJob` plays the edit offline one video frame of sound at a time: before a frame's
sound renders, the scenario's events due by then happen; once it has rendered, the frame is drawn with the
playhead at its start. ffmpeg encodes the frames, then adds the sound.

- **Sound.** A solo or mute changes the chip's switches, or its track's, as a click does, and the sound renders
  with it from that frame on; so the video's sound is what the Player would play. A seek renders the sound of
  each stretch of the timeline on its own and joins them, as Render Video does with loops. With `normalize`,
  the whole sound is scaled so its loudest peak is at -1 dB.
- **Clock.** Nothing runs on the wall clock: the playhead is the frame's, the track meters read the levels
  30 times a second of video time, and the master meter reads the frame's own sound. The CPU meter shows no
  load, and the Play button shows the tune playing. The sound renders the same each time; frames can differ by
  a stray pixel at a note's edge, which no one sees.
- **What it starts from.** A tune opens as in the Player, from its working copy if it was opened there, with
  its stereo and mutes: unmute in the events, or render under a fresh `HOME`, for a scenario that doesn't depend
  on that. **View → Note Lanes** and **Keys** are the app's settings; Viz mode's options are the scenario's
  `viz`, not the app's.
- The Viz hint, Render Video's dialog and other dialogs, and the full-screen animation of entering Viz mode are
  not drawn: Viz mode starts on the next frame, in the same window size.

## The scenario

```json
{
  "tune": "../resources/demos/nq - Bad Apple!! (TS) (2016).pt3",
  "window": {"width": 1280, "height": 720, "scale": 1.5},
  "fps": 60,
  "start": 20,
  "duration": 12,
  "viz": {"layout": "notes-and-scopes", "scopes": "stacked", "colours": "slate", "decorations": "auto"},
  "events": [
    {"time": 0, "action": "zoom", "level": "bars"},
    {"time": 1, "action": "zoom", "level": "beats", "duration": 2, "ease": "in-out"},
    {"time": 4, "action": "solo", "chip": 1, "channel": "A"},
    {"time": 6, "action": "solo", "chip": 1, "channel": "A", "on": false},
    {"time": 7, "action": "viz", "on": true},
    {"time": 9, "action": "command", "name": "viewNextVizLayout"}
  ]
}
```

| Key | Default | What it is |
| --- | --- | --- |
| `tune` | required | A tune's file, a list of its chip files (a Turbo Sound pair), or a `.uzx` project; relative to the scenario's folder |
| `window` | `1280 x 720`, scale 1 | `width` and `height` of the window in its own pixels, and `scale`, 0.25 to 4: the frames' pixels to one of the window's. The frames must come out an even number of pixels each way. `scopesWidth`, 1 to 90: the percent of its width the track devices and Viz mode's stacked scopes take, the devices no narrower than 264; without it, as the tune was left |
| `fps` | 60 | 60, 50, 48, 30, 25 or 24 |
| `start` | 0 | Where on the timeline the video starts, in seconds |
| `duration` | required | How long the video is, in seconds |
| `codec`, `quality`, `audio` | `h264`, `very-high`, `aac` | As `--codec`, `--quality` and `--audio`: `h264`, `hevc`, `av1`; `high`, `very-high`, `near-lossless`; `aac`, `opus`, `alac` |
| `normalize` | `true` | Scale the sound so its loudest peak is at -1 dB |
| `viz` | Viz mode's defaults | What Viz mode shows until an event changes it: `layout` `notes-and-scopes`, `notes` or `scopes`; `scopes` `stacked` or `side-by-side`; `colours` `slate` or `classic`; `decorations` `auto` or `always` |
| `events` | none | What happens, each at its `time` |

Every event has a `time`, in seconds of the video, before its end, and an `action`. An event happens on the
first frame at or after its time; events at the same time happen in the order given. Anything the scenario
doesn't know, a misspelt key or a value out of range, fails the render before it starts, naming the event.

| `action` | Keys | What it does |
| --- | --- | --- |
| `viz` | `on`: `true` or `false`; none to toggle | Viz mode on or off, as **View → Viz Mode** and `Esc` |
| `layout` | `layout`: `notes-and-scopes`, `notes`, `scopes` or `next` | What Viz mode shows, as **View → Viz Options** and `V` |
| `scopes` | `scopes`: `stacked`, `side-by-side` or `other` | Viz mode's scopes, as `S` |
| `colours` | `colours`: `slate` or `classic` | Viz mode's colours |
| `zoom` | one of `level` (`frames`, `rows`, `beats`, `bars`), `project: true`, `seconds` (the timeline across the view) or `steps` (each halves the time a pixel shows, as `=`; out if negative); `duration`, `ease` | Zooms, around the playhead, or to fit the tune; with a `duration`, gradually, evenly in scale |
| `scroll` | `to` (the timeline's time at the view's left edge, in seconds); `duration`, `ease` | Scrolls the view; with Follow off, else following moves it back |
| `seek` | `to` (seconds) | The playhead and the sound jump there |
| `follow` | `on`; none to toggle | **Transport → Follow**. Viz mode always follows |
| `solo` | `chip` (from 1, in track order; default 1), `channel` (`A`, `B`, `C`), `on` (default `true`) | Solos a chip's channel, as Alt-click on its switch, which also solos its track; without `channel`, the chip's track |
| `mute` | `chip`, `channel`, `part` (`tone`, `noise`, `envelope`), `on` (default `true`: muted) | Turns off a chip's channel, or its T, N or E switch; without `channel`, mutes the chip's track |
| `command` | `name` | A Player command, by its name in `MainAppCommands`: `viewVizMode`, `viewExitVizMode`, `viewNextVizLayout`, `viewSwitchVizScopes`, `viewZoomIn`, `viewZoomOut`, `viewZoomFrames`, `viewZoomRows`, `viewZoomBeats`, `viewZoomBars`, `viewZoomToProject`, `transportFollow`, `transportToStart`. The others open dialogs, edit, or play in real time |

`ease` is `linear`, `in`, `out` or `in-out`, the default, a cubic curve. The Player has no vertical zoom: its
tracks share the window's height.

Render Video's dialog is not drawn; record it on screen.

## Captions

The renderer draws no text over the window. A scenario's captions are an ASS subtitle file beside it, such as
`docs/scenarios/chocolate-chip.ass`, with times on the scenario's own clock, and ffmpeg burns them into the
rendered video. `docs/scenarios/chocolate-chip-captions.sh` does that for the Chocolate Chip promo, puts the
app icon into its two titles, and gives the letters a lip like the one under the icon's arrow:

```sh
docs/scenarios/chocolate-chip-captions.sh chocolate-chip.mp4 chocolate-chip-captions.mp4 [preview]
```

`preview` makes a 1280 x 720 H.264 file, to check wording and timing; without it the video keeps the render's
size, in AV1. Either takes about four minutes. The ffmpeg must have libass: `ffmpeg -filters` lists `ass`. Homebrew's
`ffmpeg` 9 does not, `ffmpeg@6` does, and the script uses it unless `FFMPEG` names another. It also needs `python3`.

The file's `PlayResX` and `PlayResY` are the scenario's window size, so sizes and margins are in the window's
pixels at any `scale`. The captions are set in Avenir Next Condensed, a macOS font, so burn them in on a Mac;
for one of the app's fonts, add `:fontsdir=resources/fonts` to the `ass` filter. In Viz mode a caption's
`MarginV` puts its text between two octave lines of the notes, not over one.

The code: `Scenario::Scenario` and `Scenario::parse` in `src/formats/video/Scenario.h` read the JSON;
`ScenarioScene` in `src/gui/video/ScenarioScene.h` plays it on the document; `BatchRender::runScenario` is the
command line; `Scenario::Recording` in `src/formats/video/ScenarioRecording.h` turns what the Player does into
a scenario, and `ScenarioRecorder` feeds it.
