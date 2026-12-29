# How μZX detects tempo, tuning and key

A PSG file holds what was written to the chip's registers, frame by frame. It has no tempo, note names or key. μZX works these out when it opens a tune, and shows how sure it is. A tracker module or TAYM file states some of them itself, and then μZX uses what the file says.

This page explains how the detection decides and how to read the two windows that show it. For the steps to correct a result, see [Find the Tuning and Key](user-guide.md#find-the-tuning-and-key) and [Check the Tempo and Grid](user-guide.md#check-the-tempo-and-grid) in the User Guide. The terms are under its [Concepts](user-guide.md#concepts).

Files opened together, such as the chips of a Turbo Sound tune, are detected as one tune. Each chip plays only part of the music, so the tune gets one tempo, one tuning and one key.

## Tempo, groove and meter

μZX sets the tempo when a tune is opened into an empty project, as every tune in the Player is.

### PSG files

μZX looks for the tracker's rows: the frames where notes start and registers change together.

- **The rows fit one grid.** The rows give the tempo and the groove, with four rows to a beat, or three or five where the beat divides that way.
- **The rows don't hold one grid**, because a row is a frame longer now and then or the groove varies. The tempo is that of the beat the tune repeats at. The groove is that of the rows inside the beat, where stretches of the tune agree on them. For example, `7 8 8 8` comes from rows of 4-4-4-4-4-4-4-3 frames. Swings as wide as 4-7 are found too.
  If the pulse is clear and a beat holds several pulses, the first one is taken as a downbeat, and the clip is placed by it.
- **There are no rows and no such beat.** The tempo stays as it was.

**Time signature.** μZX sets 3/4 if the drum and bass patterns clearly repeat every three beats, and 4/4 if they clearly repeat every four. Otherwise it leaves the time signature as it was.

### Tracker modules

A module states its rows, so they need no detection. The tempo follows the speed most of its rows play at. If the module alternates speeds for a swing, the tempo follows the repeating pattern. An intro at another speed, or a pattern that varies now and then, doesn't change this.

How many rows make a beat, and the meter, are still detected. A beat and a bar always fill the module's patterns, which start on bar lines. If the rows follow no pattern at all, a beat lasts as long as that many rows usually do.

### Where bar 1 falls

The first row starts bar 1, with these exceptions:

- **The tune starts a few frames before its first row.** If those frames are silent, the clip is trimmed. If they aren't, the clip begins with rests, and the first row starts bar 2. All the clips of a tune get the same rests.
- **A module has a pickup, or an intro of an odd length.** The bar lines fall where the patterns that hold two thirds of the tune start. A pickup of one beat ends bar 1, and the first full pattern starts bar 2.

## Tuning table and key

A register value only fixes the ratio between the chip's clock and the pitch. From those ratios, μZX finds the tuning that fits the tune best, and then the key. The Tuning and Key window shows the result with names such as `PT #1` and `E minor`.

### Tracker tables

μZX compares the tune with these tables:

- Pro Tracker 2 and 3: #0 to #3, and the earlier versions of #0 and #2 that PT 3.3 and older play
- Vortex Tracker: #4
- Sound Tracker: `ST`, used by `.stc` and `.stp`. Pro Tracker's #1 copies it with two notes changed

From the notes alone, `ST` can rarely be told from `PT #1`, so detection never picks it and names `PT #1` instead.

A tracker module names its table. If μZX has that table, the clip uses it, and only the key is detected. For other trackers' tables, such as ASC Sound Master's, the table is detected as for a PSG file.

ProTracker tables #0 and #3 differ only by a semitone. A tune written for #0 is shown on #3, with every note named a semitone higher. Pick the table yourself to correct it.

### Fitted tunings

If no table fits, μZX fits a tuning to the tune. This is equal temperament (12TET), or a just intonation on a tonic when that fits clearly better.

The name of a fitted tuning says at which clock the chip gives which A4, because the same registers sound different at each clock:

- `12TET 440 Hz Pentagon` or `5LJI E 440 Hz Pentagon`: at the clock of the ZX Spectrum 128 or the Pentagon, A4 comes within a few cents of 440 Hz. μZX takes that clock as the one the tune was written for.
- `12TET 436 Hz`: neither clock does that, so A4 is given at the ZX Spectrum clock.
- `12TET 440 Hz Atari ST`: a TAYM file states its chip's clock, so that clock is used and nothing is guessed.

The clock also decides the names of the notes. μZX never guesses the Atari ST or Amstrad clock for a PSG file, since a ZX Spectrum table two semitones low looks like 440 Hz on an Atari ST. Choose those clocks in **Tuning and Key…**.

When the Player opens a tune with a fitted tuning, its AY chip runs at the clock in the name, or at the ZX Spectrum's when the name has none. A PSG tune on a tracker table keeps the default clock.

### Clock warnings

If the chip runs at another clock than a fitted tuning's, the clip shows a warning such as `⚠ Pentagon @ ZX Spectrum +23¢`. The tune was written for a Pentagon, the chip plays it at the ZX Spectrum clock, and every note sounds 23 cents higher than its name. Set the chip's clock in the AY panel, or the tuning's in **Tuning and Key…**, to make them agree.

## The Tuning and Key window

Right-click a clip and choose **Tuning and Key…**.

![The Tuning and Key window](images/screenshots/tuning-and-key.png)

- **Tuning.** The list has the tracker tables, best first, and then the fitted tunings with their tonics and A4: 12TET, 5-limit and Pythagorean. Each has its score.
- **Chip clock.** For a fitted tuning, choose the machine the tune was written for. The window shows the A4 that gives. The score stays the same, but the notes are named for that clock. For a tracker table the box is dimmed and shows the clock the table was made for, with its A4: the table plays the same register values on any clock.
- **Key.** The first box is the key's note, one of the twelve. In a major or minor key each has its score, as detection tells only these apart.
- **Scale.** The box right of the note sets the scale: **Major**, **Minor** or any other. For D Dorian, pick `D` and then **Dorian**.
- **The histogram** shows how often each pitch sounds, more finely than a semitone, over the grid of the chosen tuning. Peaks between the lines mean that the grid is wrong. The notes of the key have brighter lines and labels.

What you pick is kept with the clip, and with the other clips of the same tune. **Use detected** removes it. If you pick a table but no key, the key is worked out again on that table, since another table can name every note differently.

**Tuning Tables…** closes this window and opens the [Tuning Tables window](user-guide.md#explore-tuning-tables). The Tuning and Key window follows the clip as you edit it, and closes when the clip is deleted or another file is opened.

## The Tempo Inspector

Right-click a clip and choose **Tempo Inspector…** to see why the tempo came out as it did, or why there is none. The inspector reads only the registers, as for a PSG file, because the rows of a tracker module aren't kept with the clip.

![The Tempo Inspector](images/screenshots/tempo-inspector.png)

The Tempo Inspector on Chocolate Chip: a beat of 18 frames, in rows of 5 and 4 frames by turns.

**Row evidence** is what the registers say, frame by frame, for a tracker row starting there. All the panels are drawn from it. Each panel has a title that says what it shows, and the line under the table explains what is under the pointer.

### The answer

The facts at the top are:

- **Tempo**, and what a beat is made of.
- **Rows**: whether they were detected, and how much of the row evidence lies on the best grid. A grid needs 80%.
- **Meter**.
- **Project**: the tempo the project has now, and how many frames its beat lines are before or after the detected beats. They differ when the tune doesn't start on the detected grid, and opening it left the clip where it was.

### Try another beat

The **beat cursor** is a beat length in frames that you choose. Click or drag in the repeat plot, where it goes to the nearest peak, or click a bar or a line of the table. The top bar shows its tempo. The other panels mark it: its doublings in the plot, its row in the grid map, and its beats under the evidence strip.

- **Set as project tempo** gives the project that tempo, without moving any frame.
  - On the detected beat, it applies the whole detection, as opening the file would: the groove of the detected rows, and the time signature when the meter is clear. Use this to repair a project saved with a wrong tempo by an earlier version.
  - On another beat, it sets the tempo alone, with the grid's usual groups.
- **Metronome** clicks on every beat while the inspector is open, louder on the first beat of each bar. The clicks are on the project's beat lines, so you can judge them by ear.
- The Play button or `Space` starts and stops playback. A click in the grid map or the strip moves the playhead there.

The inspector closes when the clip is deleted or another file is opened.

### Grid map

The map has a column for every few seconds of the tune, and a row for every grid from 2 to 40 frames. A cell is brighter the more of that stretch's row evidence is on one such grid.

- A tune at one speed is a bright line across, with its multiples under it.
- A line that stops, or moves to another row, is a part at another speed.
- A line that fades and returns is a row that slips a frame.
- A groove of many rows is a faint line, at the number of frames its round lasts.

The colours run up to the map's brightest cell, whose share is named under the map as **Brightest**. So even a tune that no grid holds shows its faint lines.

### Phase map

**Phase map** puts this map in place of the grid map. It starts on when no row grid was found. It is the tune folded at the beat cursor: a column for every four beats, and a row for every frame of the beat. A cell is brighter the more of that stretch's row evidence starts on that frame.

- The rows of the beat are bright lines across, and the gaps between them are the groove. Lines at frames 0, 7, 15 and 23 of 31 are `7 8 8 8`.
- A line that steps down is a row a frame longer than the beat allows.
- Lines that slope all through the tune mean that the beat isn't a whole number of frames.

Ticks at the left edge mark the detected rows.

### Evidence strip

The strip shows a few seconds around the playhead, frame by frame.

- **A**, **B** and **C** show what each channel says for a row starting on a frame (warm colours) or against it (cool colours).
- **E+N** shows the same for what belongs to no one channel: envelope restarts, and changes of the envelope's or noise's period.
- **Sum** adds them up, where the sum makes a row start probable.
- Marks above the strip are the detected rows, longer where a detected beat starts. Marks below it are the beats of the cursor.
- Lines through the strip are the project's beat lines, brighter at a bar. The metronome clicks on these. If a click comes before a long mark, the project's grid is ahead of the detected beats.

### Repeat plot and bars

The **repeat plot** has a score for every distance in frames, up to four beats. A high score means that the row evidence repeats after that many frames. The band marks beat lengths between 80 and 170 BPM, and a triangle marks the detected beat. The dashed line is the lowest score that counts as a beat when no row grid holds.

The **bars** right of it show how much of the whole tune's row evidence lies on each even grid, from 2 to 16 frames a row, against the 80% a grid needs. The detected grid's bar is lit.

### Beats table

The table lists the beats that were weighed. For each, it says how well the drums and bass, the accents of the rows, and the row evidence (**Repeat**) repeat at that length.
