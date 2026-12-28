# μZX documentation

| For | Document | What it is |
| --- | --- | --- |
| Users | [installation.md](installation.md) | Downloads, system requirements, installing and updating on each platform, FFmpeg for video export |
| Users | [user-guide.md](user-guide.md) | Everything a user can see or do in the Player and its Tuning window, with all its shortcuts |
| Users | [studio-guide.md](studio-guide.md) | μZX Studio, in development and not part of the Player 1.0 release: what it adds to the Player |
| Users | [detection.md](detection.md) | How the tempo, tuning table and key of a tune are detected, the Tuning and Key window and the Tempo Inspector |
| Users | [psg-visualization.md](psg-visualization.md) | How to read the notes view of a PSG clip, its note lanes, keys and timer effects, with generated reference sheets |
| Planning | [ROADMAP.md](ROADMAP.md) | Open work by milestone, highest priority first |
| Planning | [TODO.md](TODO.md) | Granular open tasks for Studio and the shared engine |
| Planning | [refactoring.md](refactoring.md) | Code-review findings behind the TODO's refactoring list, and notes not promoted to findings |
| Planning | [ux-review.md](ux-review.md) | Open findings of the Player v1.0 UX review |
| Planning | [ux.md](ux.md) | Shared interaction decisions and the Player's main user tasks |
| Contributors | [ux-testing.md](ux-testing.md) | Driving the apps on macOS for UX checks and guide screenshots, and regenerating the PSG reference sheets |
| Design | [design/tuning.md](design/tuning.md) | Tuning background, the tuning model, detection on PSG clips |
| Design | [design/just-intonation-on-ay.md](design/just-intonation-on-ay.md) | Essay: why just intonation suits the AY chip |
| Design | [design/psg-timing.md](design/psg-timing.md) | Frame indexes, `framesPerBeat`, and what tempo changes do |
| Design | [design/midi-ay-pipeline.md](design/midi-ay-pipeline.md) | Partly implemented: note domain and PSG domain, instrument → chip effects → chip mixer → chip, the PSG controller wire, running on real hardware |
| Design | [design/chip-patch.md](design/chip-patch.md) | Partly implemented: a chip instrument's patch as a list of lines, each a modifier (ADSR, LFO, steps) on one field of a voice, played by one function in instruments and chip effects |
| Design | [design/instruments.md](design/instruments.md) | Proposal: every kind of chip instrument in one plugin, as layers of tone, noise and envelope oscillators; modifiers routed to any parameter; how a note of a clip finds its instrument, voice modes, the device, what stands in the way, the order of work |
| Design | [design/midi-editor.md](design/midi-editor.md) | Partly implemented: a clip editor panel between the tracks and Track Devices and editing notes in it, which are in the code, an instrument per note as its colour, the project's instrument palette and its selector controller |
| Design | [design/track-types.md](design/track-types.md) | Not implemented: three track types (PSG, MIDI, audio), several MIDI tracks nested in a PSG track that owns one chip, Track Devices over both tracks, and the order of work |
| Design | [design/module-import.md](design/module-import.md) | Not implemented: a tracker module opened as notes, a MIDI track per AY channel with a clip per pattern, samples and ornaments as palette instruments, and the order of work |
| Design | [design/chipnomad-import.md](design/chipnomad-import.md) | Research and a proposed mapping: how ChipNomad's songs, instruments, tables and effects work, what each becomes in Studio, and what its bundled songs use |
| Design | [design/parameter-binding.md](design/parameter-binding.md) | Parameter definitions, automation bridge, widget bindings |
| Design | [design/timer-fx.md](design/timer-fx.md) | TAYM's timers in the AY chip: timed register writes between frames, their controllers on the PSG wire, timers in a clip |
| Design | [design/timeline-markers.md](design/timeline-markers.md) | Proposal: markers on the timeline, a lane above the ruler, pattern markers on module import; options for each open choice |
| Design | [design/tempo-map.md](design/tempo-map.md) | Research and proposal: sections with their own meter, frames per beat and groove on one frame rate; what Tracktion's tempo sequence gives, how other software does it, open questions |
| Vision | [motool/](motool/vision.md) | The initial MoTool demotool vision and its early design notes; not implemented, not scheduled |

Build, test, style and branching rules are in [CONTRIBUTING.md](../CONTRIBUTING.md) and [AGENTS.md](../AGENTS.md); released changes in [CHANGELOG.md](../CHANGELOG.md).

## Keeping it current

- A doc describes what the code does now, or is marked with a status line at the top (**not implemented**, **initial vision**). Proposals that were dropped are deleted, not kept.
- Finished work is deleted from ROADMAP, TODO and refactoring; what it changed for users goes to the CHANGELOG.
- Design notes name files and types, not line numbers.
- `uv run scripts/make_user_guide_pdf.py` makes `build/uZX Player User Guide.pdf` from installation.md, user-guide.md, detection.md and psg-visualization.md. The PDF is not committed. A new page the Player's guide relies on goes into `CHAPTERS` in `scripts/guide_source.py`; links to any other file open it on GitHub.
- `uv run scripts/make_user_guide_site.py` makes pixelmatter.org/uZX in `build/site`: a home page of the README, those four documents a page per chapter, and the PDF. `GROUPS` in the script says which section is on which page; a new section of the user guide has to be added there. The address, the visit counter and the logo in the menu are the repository variables `SITE_URL`, `SITE_ANALYTICS` and `SITE_LOGO`. See it with `python3 -m http.server -d build/site`.
- `uv run scripts/make_user_guide_site.py --offline` makes `build/user-guide.zip`, the copy that the Player's **Help → User Guide** opens. Releases carry it. A local build does when configured with `-DUZX_USER_GUIDE=build/user-guide.zip`, and otherwise the command opens the site.
- Generated files (`images/user-guide/`, `images/screenshots/` but for `cover.png`, `images/psg-visualization/`) are regenerated by their scripts, never edited by hand. The Player's page on itch.io shares the screenshots, and `cover.png` is its cover at 2x. Measurements and other one-off reports do not live here.
- File names are lower-case kebab-case; `ROADMAP.md`, `TODO.md` and `README.md` keep their conventional names.
