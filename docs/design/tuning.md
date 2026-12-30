# Tuning systems

Background on tuning for the AY chip, then how μZX models, detects and applies tunings. For the user-facing side see [Explore Tuning Tables](../user-guide.md#explore-tuning-tables) in the user guide and [How μZX detects tempo, tuning and key](../detection.md#tuning-table-and-key); for the just-intonation argument in full, [Playing music on AY chip like on a digital flute](just-intonation-on-ay.md).

## Background

### Tuning Systems in Music

A **tuning system** defines the mathematical relationships between musical pitches. The practical purpose is to translate
MIDI note numbers C-1..G10 (A4 is 440Hz) to frequency based on mathematical relationships between musical pitches.
And for our case tuning system must translate note numbers to chip register values for hardware clock dividers (periods) as an end result.
In legacy tracker software this is implemented as lookup tables with fixed period values, note number to value.

Throughout history, different cultures and periods have used various approaches:

#### Just Intonation

- Based on simple integer ratios derived from the harmonic series
- Pure intervals: octave (2:1), perfect fifth (3:2), major third (5:4)
- Multiple variants: 5-limit, 7-limit, 11-limit systems
- Limited modulation capability, may contain "wolf" intervals
- Used in Renaissance and Baroque periods, still relevant for specialized applications

#### Historical Temperaments

- **Pythagorean**: Based on perfect fifths (3:2), gives pure fifths but impure thirds
- **Meantone**: Compromises to get better thirds, commonly used in Renaissance
- **Well-Tempered**: Various unequal divisions allowing all 24 keys (Bach era)

Every integer-ratio tuning is built on a tonic, so a just intonation is always a pair: the system and its tonic.

#### Equal Temperament (12-TET)

- Standard in modern Western music since ~1850
- Divides the octave into 12 equal semitones
- Each semitone = 2^(1/12) ≈ 1.05946
- Enables unlimited modulation between keys
- Enables full 12 semitones chromaticism
- All intervals except octaves are mathematically impure, dissonant
- Can not be exactly represented on AY-3-8910 chip due to discrete period values, especially at higher octaves

#### Conclusion on tuning systems

Just intonation tunings could provide much better accuracy for real hardware chiptune than equal temperament,
but they are not suitable for modulation if we are not switching tunings on the fly.

### Musical Modes and Scales

**Modes** are specific patterns of intervals within a tuning system:

**Diatonic Modes** (from major scale):

- Ionian (Major): T-T-S-T-T-T-S
- Dorian: T-S-T-T-T-S-T
- Phrygian: S-T-T-T-S-T-T
- Lydian: T-T-T-S-T-T-S
- Mixolydian: T-T-S-T-T-S-T
- Aeolian (Natural Minor): T-S-T-T-S-T-T
- Locrian: S-T-T-S-T-T-T

**Non-Diatonic Scales**:

- Pentatonic: 5-note scales (major, minor variants)
- Chromatic: All 12 semitones
- Blues: Pentatonic + "blue notes"
- Exotic: Hungarian minor, Arabic maqams, etc.

### Relevance to AY-3-8910

The AY chip uses **discrete integer period dividers** (1-4095), making it naturally suited
to just intonation where intervals are simple ratios. Equal temperament requires approximation,
leading to slight detuning. For demoscene productions, this creates a choice between:

- **Familiar modern harmony** (equal temperament, approximated)
- **Pure intervals** (just intonation, exact in the lower octaves and closer than 12-TET in the higher ones)

## In the code

Everything is under `src/models/tuning/`; each class has an adjacent `*.test.cpp`.

### Two layers: reference tuning and chip tuning

- **`ReferenceTuningSystem`** (`TemperamentSystem.h`) maps MIDI notes to frequencies, with an A4 and a tonic. Implementations: `EqualTemperamentTuning`, and `RationalTuning` with its ratio sets `JustIntonation5Limit`, `JustIntonation5LimitT45_64` and `PythagoreanTuning`. Ratios are exact fractions (`Ratios.h`); scales and tonics are in `Scales.h`.
- **`TuningSystem`** (`TuningSystemBase.h`) maps MIDI notes to chip periods and back, for tone and for envelope (`PeriodMode`), at a chip clock. It owns a reference tuning, used to name notes and measure how far a period is off. Implementations:
  - `AutoTuning` computes each period from the reference frequency and the clock.
  - `TuningTable` is a fixed period list, as trackers use; it needs no clock to play, only to say what it sounds like. A pitch between two notes gets a period between theirs, and one less than a cent from a note gets the note's own.

`TuningRegistry.h` lists the built-in tunings (`BuiltinTuningType`): the four computed presets (12TET, two 5-limit just intonations, Pythagorean) and the tracker tables (ProTracker #0–#3, Ivan Roschin's #4 and its fixed version, the PT 3.3 variants of #0 and #2, Sound Tracker). `makeBuiltinTuning` builds any of them.

### Where a tuning is used

- **The project:** an edit has one tuning and key, `ProjectTuning` (`ProjectTuning.h`): a built-in tuning, an A4 for the computed ones, and a key whose tonic is also a just intonation's. It is what the project's notes mean where nothing closer says, and it is equal temperament at 440 Hz in C major until set. It has no chip clock, since tracks can run chips at different clocks: `makeTuningSystem(chipClock)` and `makePeriodGrid(chipClock)` work the periods out for the chip they play on. `pickTable` goes over to a tuning and the A4 it is made for (433 Hz for the just intonations and the Pythagorean), as the Tuning window does. `Helpers::getProjectTuning` and `setProjectTuning` read and write it on the edit's root (`projectTuningTable`, `projectTuningA4`, `projectKeyTonic`, `projectKeyMinor`), undoably; a listener to the edit's state follows it with `Helpers::isProjectTuningProperty`. There is no tuning per track.
- **MIDI → PSG:** `NotesToPsgMapper` holds a `TuningSystem` and asks it for the period of every note (a `double`, so slides and pitch bend work). `NotesToPsgPlugin` gives it the project's tuning at its chip's clock, and follows the project's changes, while its `useProjectTuning` is on, as in a new plugin; off, it gives its own preset, `tuningTable`. Edits saved before format 4 have the choice turned off when they open (`EditFileOps::convertOlderEditFormat`), so they sound as saved.
- **μZX Tuning:** `TuningViewModel` builds a tuning from `TuningOptions` (table, system, tonic, scale, clock, A4) and feeds the grid, the preview player and CSV export. In Studio the window opens on the project's tuning, which `AppController::openTuningWindow` gives as `TuningController::openingTuning`. The tuning set there can go back to the project: `TuningViewModel::getProjectTuning` is what **Send to Project** hands to `setProjectTuning`, through `TuningController::sendToProject`.
- **PSG clips:** a clip's tuning, `PsgClip::getTuning()`, is a fact about its data, detected or chosen for that clip, and the project's tuning does not change it. The clip header, the frame hover and the Tuning and Key picker show it.
- **The pitch axis of a track row:** the Notes view draws every PSG clip of a track on one axis, `TrackPitchAxis` (`src/viewmodels/timeline/TrackPitchAxis.h`), which the row owns. Its pitch range is the union of the ranges of the clips that draw a note. Its lanes are the clips' own when every clip that has a tuning table has the same grid, as clips imported as one tune do, whatever their keys; a clip with no table has no say. Otherwise they are the project's, `ProjectTuning::makePeriodGrid` at the clock of the track's AY chip (the ZX Spectrum's when the track has none). The axis listens to the edit, works itself out again when next read, and advances `getRevision()` when the range or the lanes have changed. The row's clips draw their notes and lanes on it, and the row's `TrackKeysComponent` its keys, so the three line up. Each `PsgClipComponent` shades the lanes for its own key, `Tuning::keyOr()`: `PsgClip::getTuning()`'s when it `hasKey`, else the project's. The row has a key, `TrackPitchAxis::getKey()`, only while every PSG clip on it has the same one; Key Blocks beside **Scale** lanes follow it, and stay a piano's when the clips differ. The keys are named by pitch alone: `getLaneRow` (`src/gui/timeline/NoteLanes.h`) makes the tonic's lanes the lightest and, under the app's **Note Lanes** setting (`getNoteLanes`), darkens the black keys' lanes or those out of the key's major or natural minor scale. It repaints, and its cached tiles are painted again, when its own tuning properties or the project's change, the tonic and the minor alike. When the row's grid is not the clip's own table, a note can be named a semitone apart on the two; the lanes are shaded by pitch class on the row's lanes all the same.

### Detection on PSG clips

A PSG file carries periods, not a tuning, so the clip's tuning and key are detected (`TuningDetector.h`).

1. `PitchHistogram` counts frames per audible period, by the same rules the Notes view paints. Envelope pitches are kept apart: a tracker rounds them to tone / 16, so they match a grid only within half an envelope step.
2. Every tracker table is scored by the share of note-frames that land exactly on its periods. Tables sharing over 90% of their periods count as one candidate.
3. Each computed system is **fitted**: 12TET over A4, the just intonations over tonic and A4 (`TuningFit`). A just intonation has to beat 12TET, and a fit has to beat the best table, by more than `TuningDetection::tieGap` (5%).
4. Periods fix pitch only relative to the clock, so a fit is reported at the ZX Spectrum clock unless the Pentagon clock brings its A4 to 440 Hz. The Atari ST and Amstrad clocks are never guessed; the user picks them, and `atClock()` re-expresses the fit.
5. The key is the best of the 24 major/minor keys by Krumhansl-Kessler profile correlation over the pitch classes; `keyTie` marks a call too close to make. A key (`DetectedKey`) is a tonic and a `Scale::ScaleType`: detection gives the Ionian or the Aeolian only, since a mode has the notes of its relative major and the profiles cannot tell their tonics apart. The user picks any other scale (`KeyMenu.h`), stored by name as `clipKeyScale` on a clip and `projectKeyScale` on the edit; files saved before have the `clipKeyMinor` / `projectKeyMinor` flag, which is read and replaced on the next choice.

Clips that play together, such as the chips of a Turbo Sound set, are detected as one tune (`detectTuningTogether`). The result is cached on the clip; the user's choice (`chooseTuningTable`, `chooseFit`) overrides it and is saved with the edit, `clearTuningChoice` returns to detection.

### Not there yet

Open tasks are under **Tuning System** in [TODO.md](../TODO.md): an edit stores a built-in tuning by name only, so custom tables (for example a Vortex module's own) cannot be saved; envelope-period snapping is not done.
