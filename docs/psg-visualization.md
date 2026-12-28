# Reading PSG clips

This is a visual reference for the notes view of a PSG clip, including its ambiguous cases.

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

A bright line across an envelope note, reaching a little past its edges, marks a frame that restarts the envelope by writing its shape, even the same shape again.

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

- At least **3 pixels per PSG frame** horizontally, unless Viz mode's **Note Decorations** are **Always**.
- At least **2 pixels per note row** vertically, before overlap subdivision.

Tone fills and envelope-pitch outlines remain when details disappear. Zoomed out until a frame is narrower than a pixel, a note that ends is still drawn one whole pixel wide at the opacity of its volume, so short notes keep their colour. Outside-note rectangles require room for a full 2×2 mark within the configured spread above or below a silhouette; crowded neighbors can suppress them. The native-size samples below show the same states at normal detail, 2 px/frame, 3 px/frame, and a short lane. Narrow/short samples are centered in their panels without enlargement.

![Matching and different pitches at the LOD thresholds](images/psg-visualization/lod.png)

**Ambiguity:** at low detail, a channel-colored outline may resemble a filled tone line. Missing hatching or noise does not prove that the corresponding flag is off.

## Envelope shapes

All 16 shape values are shown with a tone and a different envelope pitch. Values with the same hatch direction can look identical; the renderer does not encode every shape bit in the pattern.

The envelope's period is the same in all of them. The triangles, A and E, are drawn an octave lower: they go up and then down, so they take two periods to repeat.

![All 16 envelope shapes](images/psg-visualization/shapes.png)

## Timer effects

A [TAYM file](user-guide.md#taym-files) can hold timer effects, which write chip registers many times within a frame. Each effect is drawn as a note at the pitch of what the timer writes.

The color shows what the timer drives:

| Color | The timer drives |
| --- | --- |
| A channel's color | That channel's volume or pitch, or an envelope that only this channel plays |
| The envelope's color | The envelope's shape |
| Gray | The mixer or the noise period, which belong to no channel |

A timer's note is a dim bar between two bright edges, where a tone's is solid. The denser the bar, the longer the pulse stays on in each cycle. A tall note is filled from the bottom to the height of that share, so a sweeping pulse width rises and falls like a meter. A short tick marks where a timer starts.

A timer that writes a channel's volume is as opaque as a tone at the loudest volume it writes, so a quiet effect is faint.

What else the timer writes is drawn on its note:

- The envelope's stripes, in the direction of its shape, where the timer restarts the envelope or puts a channel on it.
- Thin vertical lines where the timer changes a period: in the note's color for a tone period, light gray for the noise period, and the envelope's color for the envelope's period.

These are note decorations. Zoomed out, they disappear as the envelope's stripes do, and the note is filled like a tone's.

Some timers look different:

- A timer's note shares its lane with a tone or another timer at the same pitch, and each takes part of its height.
- A timer whose writes don't repeat, such as a sample, is a thin bar along the bottom of the clip. So is one that writes the same value over and over.
- A tone that the tune's frames leave at volume 0 is drawn where a timer gives its channel a volume. It counts for the clip's tuning there.

## Note lanes and keys

In the **Notes** view, the rows behind the notes are the notes of the tuning table, as in a piano roll. The keys at the left of the timeline name them. Notes are drawn where the chip plays them and never snapped to a row, so drift, bends and portamento stay visible.

All the PSG clips of a track share one pitch axis, so a note is at the same height in every clip.

### Note lanes

**View → Note Lanes**, or a right-click on a clip or the keys, chooses the shading:

| Choice | How it looks |
| --- | --- |
| **Piano Pattern**, the default | The rows of the black keys are dark, the others light |
| **Scale** | The rows of the notes in the clip's key are light, the others dark |
| **Grid Only** | No shading, with a line between every two rows |
| **Hidden** | No rows and no lines |

- With **Piano Pattern** and **Scale**, the row of the key's tonic is lighter than the rest, and a line parts two neighboring rows of the same shade.
- A brighter line below each C marks the octaves, in every choice but **Hidden**.
- With **Scale**, a minor key uses its natural minor. Any other scale uses its own notes: a pentatonic has five light rows an octave.
- Each clip is shaded for its own key, or for the project's if it has none. Where the key changes along a track, the next clip shows it.
- The timeline grid shows through the rows. Where its beat and bar lines cross a row's line, the brighter one shows.
- In a track lower than 3 pixels a semitone, only the octave lines are drawn. In a very low one, nothing is.

The rows follow the tuning table the clips have in common, whatever their keys. If the tables differ, the rows follow the project's tuning at the clock of the track's AY chip. The frame hover and **Tuning and Key…** still show each clip's own.

### Keys

**View → Keys**, or a right-click on the keys, chooses how they look:

| Choice | How it looks |
| --- | --- |
| **Key Blocks**, the default | A block for each row, white or black, as wide as the column |
| **Piano Keys** | A piano keyboard, with shorter black keys |
| **Hidden** | No keys. The timeline starts where they were |

- The white keys are named, and every C is darker than the rest. A track too low to name every row leaves the keys unnamed.
- With **Scale** note lanes, **Key Blocks** follow the key: its notes are white and the others black, and the tonic's name is the boldest. This needs every PSG clip on the track to be in the same key and scale; otherwise the blocks stay a piano's.
- Below 3 pixels a semitone, the column shows a line under each C, with its name, in place of the keys. If the note lanes are hidden, it shows only the names. In a very low track it is empty.
- The keys stay when the note lanes are **Hidden**.
- The column is there while any track shows a PSG clip as notes, and is as wide on every track. A track with no PSG clip, or one showing registers, leaves its part empty.

**Note Lanes** and **Keys** apply to every track and are remembered for every file.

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
