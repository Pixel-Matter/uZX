# Reading PSG clips

This is a visual reference for the PSG renderer, including its ambiguous cases. When the renderer changes, regenerate the images: see [UX testing](ux-testing.md#regenerate-the-psg-reference-sheets).

Each image is painted by `PsgClipComponent::paintNotes()`, the same code used in the application. The examples use synthetic register frames, not a recording or an audio simulation. Captions explain register state; they do not guarantee what you will hear.

## The visual vocabulary

| Mark | Meaning |
| --- | --- |
| Orange, green, blue-violet | Channel A, B, C |
| Filled channel-colored note | Tone pitch; opacity follows fixed volume |
| Filled note with brighter channel-colored hatching | Tone pitch with envelope-controlled volume |
| Envelope-colored note with brighter envelope-colored hatching | Envelope pitch shared by channels, or beside its channel's tone at another pitch |
| Channel-colored note with brighter channel-colored hatching, at the envelope's pitch | Envelope pitch that one channel plays alone, its tone off or at the same pitch |
| Faint gray band | Shared noise period |
| Channel-colored rectangles outside note silhouettes | Noise enabled on those visible pitch sources |
| Channel-colored rectangles around the noise-band center | Noise ownership when that channel has no visible pitched mark |
| Downward cross-hatched envelope-colored arrow with channel outline | Envelope is on, but its pitch is below the display window |
| Upward channel-colored arrow at the top edge, hatched in the envelope's shape when its channel is on the envelope | The channel sounds a tone with a period below 8, too high to draw as a note |
| Gray square fading upward/downward, labeled N | Noise-band legend sample |

![The A/B/C/E/N legend](images/psg-visualization/legend.png)

The envelope color is purple. An envelope-controlled tone keeps its channel color. The separate envelope-pitch mark is a purple note with brighter purple hatching, unless one channel plays the envelope alone: then the envelope is that channel's sound, and its mark has the channel's color, as a timer effect that restarts the envelope does.

Hatching indicates envelope shape: attack-first shapes use rising diagonals, decay-first shapes use falling diagonals, and shapes A/E use zigzags. This is a shape cue, not a trace of the instantaneous envelope level. One-shot shapes also receive a schematic pitch mark when their period lies within the display window.

## One channel: every flag combination

`T` means tone enabled, `N` means noise enabled, and `E` means envelope-controlled volume. These examples use **channel B**, so channel-owned parts are green. The same rules apply to A and C with their respective colors.

| T | N | E | What the image means |
| --- | --- | --- | --- |
| 0 | 0 | 0 | No tone, envelope-pitch, or noise mark |
| 1 | 0 | 0 | Tone pitch only |
| 0 | 1 | 0 | Noise band with scattered channel-colored ownership rectangles |
| 1 | 1 | 0 | Tone pitch and noise band |
| 0 | 0 | 1 | Envelope pitch in B's color: B plays it alone |
| 1 | 0 | 1 | Tone pitch and envelope pitch: purple where they differ, both green where they match |
| 0 | 1 | 1 | Envelope pitch in B's color and envelope-controlled noise |
| 1 | 1 | 1 | Tone pitch, envelope pitch, and noise; purple where they differ |

![All channel B flags, including matching and different tone/envelope pitches](images/psg-visualization/flags.png)

`B=E` means the tone and envelope pitch coincide. `B | E` means they differ. The sheet includes both possibilities wherever tone and envelope are enabled together. Disabled sources have no pitch relationship to display.

In this flag sheet, envelope pitch stays fixed. The tone moves to meet it in the matching-pitch examples.

## Shared envelope and channel ownership

There is one shared envelope-pitch mark for all channels using the envelope. Two envelope-enabled channels with tone off produce **one E mark**, not two independent envelope pitches.

The E mark is purple when two or more channels use it: a tint of their colors would read as none of them. Its users show on their own marks: a tone with envelope-controlled volume is hatched, and a channel's noise decorates the E mark when that channel has no visible tone.

Noise ownership follows a per-channel priority:

1. With a visible tone pitch, noise is shown around that tone silhouette only.
2. Without a visible tone, a timer effect's note in the channel's color receives its noise decoration: the timer plays the channel, as a pulse-width or sync-buzzer effect on its volume does.
3. Without either, a visible envelope-pitch mark receives its channel's noise decoration.
4. With no pitched mark visible, the same rectangular stipple appears around the gray noise-band center, extending 0.75 of a note height upward and downward. It does not add a note silhouette.

The stipple uses whole 2×2 logical-pixel rectangles. Its decoration area extends 0.75 of a note height above and below the silhouette. Rectangle opacity follows channel level and stays uniform with distance from the silhouette or noise-band center. Marks that cannot fit fully inside the frame, viewport, spread area, or free space between notes are omitted rather than cut smaller. Coincident notes share one exterior fringe around their combined pitch row.

The pattern repeats deterministically. Only noise-enabled, nonzero-level channels contribute; zero fixed-volume channels contribute when their envelope is enabled. A channel with a tone and a separate envelope pitch does not decorate both. A shared envelope can still receive noise decoration from another owner whose tone is absent.

Noise-only channels retain the gray period band, with scattered rectangles in the actual A/B/C owner colors rather than an invented note pitch. Multiple owners share the repeating pattern positions; their colors are interspersed without blending. This sheet shows both note decoration and all seven noise-only owner groups.

![Noise decoration and noise-only ownership](images/psg-visualization/noise-detail.png)

The next sheet shows envelope ownership, noise alone, and noise around tones for all seven channel groups.

![All seven channel groups: envelope ownership, noise alone, and noise outside tones](images/psg-visualization/ownership.png)

**Ambiguity:** when channels share the envelope, one that uses it with tone and noise both off leaves no mark of its own, so the purple E mark alone does not say which channels use it. It does not show individual owners the way the channel-colored noise rectangles do.

## Matching and different pitches

The following sheet includes all **15 equality groupings** of A tone, B tone, C tone, and shared E pitch. An equals sign joins matching pitches; a vertical separator divides different pitches. For example, `A=B=E | C` means A, B, and E coincide, while C differs.

![All 15 tone and envelope pitch-equality groupings](images/psg-visualization/pitch-relations.png)

The renderer divides overlapping notes into thin vertical slices within the pitch row. Tone slices are painted before the envelope slice at an exactly matching pitch. If there is less than one pixel per slice, marks are painted on top of each other instead.

**Ambiguity:** the thin slices can lose their pattern. A picture may therefore fail to reveal every enabled source.

## Level of detail

Envelope hatching, the noise band, and outside-note noise rectangles are drawn only when both conditions hold:

- At least **6 pixels per PSG frame** horizontally.
- At least **2 pixels per note row** vertically, before overlap subdivision.

Tone fills and envelope-pitch outlines remain when details disappear. Zoomed out until a frame is narrower than a pixel, a note that ends is still drawn one whole pixel wide at the opacity of its volume, so short notes keep their colour. Outside-note rectangles require room for a full 2×2 mark within the configured spread above or below a silhouette; crowded neighbors can suppress them. The native-size samples below show the same states at normal detail, 5 px/frame, 6 px/frame, and a short lane. Narrow/short samples are centered in their panels without enlargement.

![Matching and different pitches at the LOD thresholds](images/psg-visualization/lod.png)

**Ambiguity:** at low detail, a channel-colored outline may resemble a filled tone line. Missing hatching or noise does not prove that the corresponding flag is off.

## Envelope shapes

All 16 shape values are shown with a tone and a different envelope pitch. Values with the same hatch direction can look identical; the renderer does not encode every shape bit in the pattern.

![All 16 envelope shapes](images/psg-visualization/shapes.png)

## Timer effects

The clip draws each timer effect as a note at the pitch of what the timer writes, in the colour of what it drives: a channel's colour for its volume or pitch, the envelope's for its shape, or the channel's when one channel plays the envelope alone, and grey for the mixer and the noise period, which no channel owns. A timer that writes a channel's volume is as opaque as a tone at the loudest volume it writes, so a quiet effect is faint. A timer's note is a dim bar between two bright edges, where a tone's is solid; the denser the bar, the longer the pulse stays on in each cycle, and a tall note fills from its bottom as high as that share of the cycle, so a sweeping pulse width rises and falls like a meter. A short tick marks where a timer starts.

What else the timer writes is drawn on its note as on a frame's notes: the envelope's stripes, in the direction of its shape, where it restarts the envelope or puts a channel on it, and thin vertical lines where it changes a period: in the note's colour for a tone period, light grey for the noise period, the envelope's colour for the envelope's period. These are note decorations: zoomed out, as the envelope's stripes are, a timer's note is filled like a tone's (see **Note Decorations** under Viz mode).

A timer's note shares its lane with a tone or another timer at the same pitch, each taking part of its height. A timer whose writes do not repeat, such as a sample, or that writes one value over and over, is a thin bar along the bottom of the clip. A tone the tune's frames leave at volume 0 is drawn where a timer effect gives its channel a volume, and counts for the clip's tuning there.

## Note lanes and keys

A track shows its PSG clips as notes or as the chip's registers: right-click a clip and choose **Notes** or **Registers**, and every PSG clip on the track follows. In the Notes view, the PSG clips of a track share one pitch axis: the row spans the pitches of all of them, so a note is at the same height in every clip. The lanes are those of the clips' tuning table when the clips have the same one, as clips imported together do, whatever their keys; when the tables differ, the lanes are the project's tuning at the clock of the track's AY chip. Each clip's frame hover and **Tuning and Key…** still show its own. The table's notes become piano-roll lanes, a row for each note, so each note sits inside its row. **View → Note Lanes**, or **Note Lanes** in the right-click menu of the clip or of the keys' column, chooses how the rows are shaded. **Piano Pattern**, the default, carries the keys across the clip: the rows of the black keys are dark, the others light. **Scale** shades them by the clip's key instead: the rows of the notes in the key are light, the others dark, a minor key's notes being those of its natural minor and any other scale's its own, five rows an octave for a pentatonic. Either way the row of the key's tonic is lighter than the rest, a line parts two neighbouring rows of the same shade, as between B and C and between E and F in the piano pattern, and a brighter line below each C marks the octaves, whatever the key. Each clip shades the rows for its own key, or the project key's when it has none, so clips in different keys on one track each show their own, and where the key changes along a track, the next clip shows it. **Grid Only** shades no row: a line parts every two neighbouring rows, and the octave lines stay. **Hidden** draws no lanes. The lanes run across the whole clip. The timeline grid runs under the notes and shows through the rows, and where its beat and bar lines cross a lane line the brighter line shows. In a row too short to shade every note, less than 3 pixels a semitone, only the octave lines are drawn; in a very short row, nothing. Notes are drawn where the chip plays them and never snapped to a lane, so drift, bends and portamento stay visible. Beside the row stand its keys, in a column at the start of the row, left of the timeline, a key beside each lane: the column takes none of the timeline, so it never covers a note, and it stays in place while the timeline scrolls. **View → Keys**, or a right-click on the column, chooses how they look. **Key Blocks**, the default, draws them as the edge of a piano roll: a block for each lane, white or black as the note's key on a piano, as wide as the column and as tall as its lane, with a line where two white blocks meet, between B and C and between E and F. When **Note Lanes** is **Scale** and every PSG clip on the track is in the same key, tonic and scale, its own or the project's for a clip without one, the blocks follow that key as the lanes do, as Ableton Live's piano ruler follows a clip's scale: the notes in the key are white blocks, the others black, and the key's tonic is named the boldest instead of C. When the clips' keys differ, the blocks stay a piano's. **Piano Keys** draws a piano keyboard: the black keys are shorter, and the white keys meet halfway along the black key between them. Either way the groups of two and three black keys show where C is, and the white keys are named, each at its right end, right of where a piano's black keys end, every C darker than the rest; the black keys have no names. The names say which note a key is, the same whatever key the clips beside them are in; a row too short to name every lane leaves the keys unnamed. Below 3 pixels a semitone, where the clips stop shading their rows, the keys are too short to tell apart: the column shows a line under each C instead, level with the clips' octave lines, with the C's name on it, and the names alone when the lanes are hidden; in a very short row it is empty. **Hidden** removes the column, and the timeline starts where the column did; **View → Keys** brings it back. The keys don't need the lanes: they stay when **Note Lanes** is **Hidden**. The column is as wide in every row and is there only while some track shows a PSG clip as notes; a row with no PSG clip, or one showing registers, leaves its part empty. **Note Lanes** and **Keys** apply to every track and are remembered across files.

## Volume and display limits

- Fixed volume zero hides tone and noise when the envelope is off.
- Envelope-controlled tone remains visible with fixed volume zero. Envelope-controlled noise uses an estimated full level; this view does not follow instantaneous envelope phase.
- Tone periods below 8 are omitted as tone-pitch marks. While such a tone sounds, an upward arrow in its channel's color marks it at the top edge, hatched in the envelope's shape when its channel is on the envelope, as when an ultrasonic tone carries an envelope buzzer.
- Envelope pitch is mapped to the tone scale using `tone period = 16 × envelope period`. Period 0 produces no pitch mark. Periods 256 or greater are below the display window and show a bottom-edge downward arrow instead of a pitched E note.
- The below-range arrow has bold envelope-colored cross-hatching and a channel-colored outline. It indicates a clamped, lower pitch; its vertical position is not an exact pitch. At insufficient detail it reduces to a compact envelope-colored marker. It is not a silhouette for noise decoration: noise uses a visible tone, or falls back to stipple around the band center.
- Noise periods 0 and 1 share the same band position. Larger periods move the band downward. This band is a period indicator, not a measured spectrum.

The pitch-limit examples can extend the standard reference range, so their vertical scale can differ from the main sheets.

![Fixed volume, envelope volume, pitch cutoffs, and noise period limits](images/psg-visualization/limits.png)

## Envelope below the display window

The arrow sits at the lower edge, below ordinary note silhouettes. Cross-hatching identifies this as an out-of-range indicator rather than an envelope-shape pattern. The three columns show envelope alone, tone plus low envelope, and noise plus low envelope, for every channel-owner group.

![Below-range envelope arrows with channel outlines, tones, and noise-only stipple](images/psg-visualization/low-envelope.png)

## Pitch range of the examples

All main examples share a pitch range fixed by an offscreen reference frame. That frame is excluded from painting. Equal source pitches are therefore comparable across cells, rather than being stretched independently to fill each picture.
