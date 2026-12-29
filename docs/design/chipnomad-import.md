# ChipNomad: how it works, and what of it becomes what

> **Status: research and a proposed mapping, not implemented.** Read in ChipNomad's source, not run: [Megus/chipnomad-tracker](https://github.com/Megus/chipnomad-tracker), MIT licence, `main` at `158f6bb` (November 2026), chiefly `chipnomad_lib/playback*.cpp`. Its counts come from the seven songs that ship with it. Six of them are older than its new instruments, so what users do with those is not known yet.

ChipNomad is an AY tracker in the family of LSDJ and M8. It matters here twice: as a format to open, and as a second opinion on what a chip instrument is. [instruments.md](instruments.md) has our instrument, [module-import.md](module-import.md) the import of PT3 that this one would follow.

## The song

```
Song      up to three chips, three tracks each; a track is a column of chains
 └ Chain      16 rows: a phrase and a transpose
    └ Phrase     16 rows: note, instrument, volume, three effects
Instrument ─ its table, by the same number
Table     16 rows: pitch, volume, four effects
Groove    ticks for each row, 16 of them, round and round
```

- **A track runs by itself.** Its chains need not be as long as the next track's, so a row of the song is no common point in time.
- **A groove is the tempo**: ticks a row, by track. 0 skips a row.
- **A tick is a frame**, at the project's rate.

## A note

| In a phrase row | What happens |
| --- | --- |
| Note and instrument | Everything starts anew: effects off, modulations, table and auxiliary table from their start. A free LFO runs on if the instrument is the same |
| Note without an instrument | Only the pitch changes. The table and the modulations run on, a pitch bend starts again |
| Volume alone | The sounding note's volume |
| `OFF` | The ADSRs go to their release. With no ADSR on the volume the note ends |

**A frame, in order**: the tables move on, or the row is read; the effects run in a fixed order; the modulations; the instrument; the registers.

**The volume** is a product of four numbers from 0 to 15, rounded down: `phrase × envelope × table × auxiliary table / 15³`. An LFO and the `VOL` effect add to the phrase's part.

**The chip is shared by position.** Noise period, envelope period and shape are written by the last track that has them, as in PT3. The envelope restarts only when its shape changes or `ERT` asks. A new note does not restart it.

## The instruments

| | AY Classic | AY Plus | AY Sample |
| --- | --- | --- | --- |
| Tone | On or off | On, pitch, fine | On, pitch, fine |
| Noise | On or off | On, period | On, period |
| Envelope | Shape; period by a ratio to the tone's, or by effects | Shape; ratio, or a pitch of its own | |
| Software oscillator | | One of six kinds, with a pitch of its own | A sample, with a pitch of its own |
| Volume ADSR | One, built in | Any modulation on Volume | Any modulation on Volume |
| Modulations | Four | Four | Four |

**AY Plus is the model `instruments.md` arrives at**: oscillators of several kinds, each with its pitch, in one chip channel. It has one layer. A stack needs two tracks.

**A modulation** is a type, a destination, an amount and up to four numbers. Types: ADSR, AHD, LFO with ten shapes and four triggers. Two modulations may share a destination. One cannot scale another; the effects `M1A` to `M44` change a modulation's amount and numbers from a phrase or a table.

**A table** is where most sounds are made. Its pitch is an offset (`~`) or an absolute note (`=`). Each of its four effect columns runs at its own speed and loops with `HOP`, counted or endless.

**The auxiliary table** (`TBX`) is a second table a phrase lays over the instrument's own. It can start inside a held note. The songs use it in three ways:

- an arpeggio, as PT3 uses an ornament (SkyTrain Funk, 222 times);
- a duck, a volume that drops and comes back (109 times in two songs);
- a noise hit laid over a bass note (40 times in one).

## An instrument becomes a slot

One layer each.

| In ChipNomad | In the slot | Exact |
| --- | --- | --- |
| Tone, noise, envelope on | Oscillators, or their On | Yes |
| An oscillator's pitch and fine tune | Its Pitch and Detune | Yes with linear pitch; else through the period |
| Envelope by a ratio N:D | An envelope oscillator, Pitch and Detune `12 × log2(D / N)`, an octave less for a triangle | Within 1 of the period: see the lock in `instruments.md`'s questions |
| AY Plus: the envelope's own pitch | The envelope's Pitch, 48 semitones less, 60 for a triangle: ChipNomad writes the tone's period into the envelope as it is, and μZX counts the pitch that sounds | Within 1 |
| Volume ADSR, modulations | Modifiers with a route each. AHD is an ADSR with One-Shot and no sustain. `uniTri` and `uniSin` are a triangle and a sine with Bipolar off, which the ramps and the exponential shapes have too | Yes, but for two: its random values are drawn anew each time, and an LFO on `hold` stays at its last frame, ours at the end of the wave |
| Modulation on Pitch, and on one oscillator's pitch | Instrument Pitch, the oscillator's Pitch | Yes |
| Table: pitch | Steps on instrument Pitch. An absolute row is Steps on the pitch of a tone that Key keeps in place | Yes |
| Table: volume | Steps on Level | With ChipNomad's volume law |
| Table: `AYM`, `NOA`, `ENT` | Steps on On and Shape, on the noise's Pitch, on the envelope's Pitch | Yes |
| Table: `NOI`, `PBN`, `VOL`, `EPT` | Steps that add up | Yes |
| Table: `PVB`, `EVB` | An LFO; from a later row, played out as Steps | Yes |
| Table: `HOP`, `THO`, `TIC` | Played out at import until the column repeats: that is the loop | Up to the size of Steps |
| Table: `M1A` to `M44` | Steps on the route's scale, or on the modifier's setting | Yes, with free routing |
| Software oscillator, sample | A timer oscillator | Not built |

**The software oscillator** writes registers many times a frame: volumes for a pulse, a wavetable and a sample, periods for FM, a period or a shape for sync. μZX's chip has timers that do this ([timer-fx.md](timer-fx.md)). As a fourth kind of oscillator in a layer it fits the model; the note wire has no way to carry it yet. That ChipNomad's kinds all fit TAYM's timers looks likely and was not tried.

## A phrase becomes notes

Each track is an MPE clip track into one chip, as `module-import.md` has it for PT3.

| In a phrase | In the clip | Exact |
| --- | --- | --- |
| Note, with the chain's transpose | A note at its final key | Yes |
| Note without an instrument | An overlapping note, in a slot with Legato | Yes |
| Volume with a note; alone | Velocity; a pressure point | Yes |
| `TBX`, `TBL`, `THO` on a note | The note's slot: a variant with those tables. `THO` alone may be the timbre start, as PT3's sample offset | Yes |
| `TBX` inside a note | Pressure points if it moves the volume only, bend points if the pitch only; else counted | In part |
| `AYM` inside a note | Controllers for the switches and the shape | Unless the table sets them too: counted |
| `THO`, `TBL`, `TIC` inside a note | A jump in the table, another table, another speed: counted | No |
| `ENP`, `TNP`, `PWM` and the like; `EVB`, `EBN`, `ESL` | On a note, a variant of the slot. Inside one, counted: a note has one bend, for all its oscillators | In part |
| `PBN`, `PVB`, `PSL`, `FIN`, `PRD`, `ARP` | Bend points, one a frame where it moves | Within 1 of the period |
| `NOA`, `NOI` | Controller 2 on the track | Yes, unless the table sets the noise too: counted |
| `EPH`, `EPL` | A note on the envelope's own track | Within 1 on long periods |
| `RET` | Repeated notes | Yes for AY Classic. The other two let their modulations run on: counted |
| `DEL`, `OFF`, `KIL` | Where the note starts and ends | `KIL` cuts the release, which a note's end does not: counted if there is one |
| `M1A` to `M44` | A variant of the slot | Yes on a note |
| Groove, `GRV`, `GGR` | Where the notes are, in frames | Yes |

### A note without an instrument

In ChipNomad a row may have a note and leave its instrument empty. The pitch changes, and nothing starts again: the volume envelope goes on falling, the table goes on from its row. It is a slur.

| Row | Written | Heard |
| --- | --- | --- |
| 0 | `C-4 05` | Instrument 5 starts, with its attack |
| 4 | `E-4 --` | The same sound goes on, now at E-4: no attack |
| 8 | `G-4 05` | Instrument 5 starts again |

In a clip this is E starting while C is still held, by a hair, in a slot whose mode is Legato. The instrument then moves the voice to E and lets its envelopes run. This is built, with one difference: where C's volume is an AHD that has run out, ChipNomad's E is silent, and μZX's starts anew, as a One-Shot that is over has ended its voice. G starts after E has ended, so it has its attack. The other way is one long C with its bend jumping up four semitones: it sounds the same, and the clip shows one note where the tune has two.

### What cannot be said inside a held note

A note takes its slot when it starts, and has three curves: bend, pressure and timbre. What a phrase does to a sounding note beyond that has no place. In the seven songs:

| Effect | Uses inside a note |
| --- | --- |
| `THO`: jump to a row of the table | 44, one song, 37 of them on one instrument |
| `AYM`, where the table sets the switches too | Some of 63, the same song |
| `TBX` with a table of noise or envelope notes | 7, two songs |
| `TIC`: the table's speed | 2 |
| `TBL`, `M1A` to `M44`, an oscillator's own pitch or pulse width | None |

**A way to say them**: end the note there and start another in a variant of the slot, slurred. Legato between two slots would let the modifiers both have run on, and start the rest. It is not in the design; whether it is worth it depends on songs beyond these.

**Clips are chains.** One clip for each row of a track's song, named by its chain, linked where the content is equal. A phrase is a bar and is played inside chains, so a clip for each would be small and many.

**Nothing of the phrase's effects becomes an effect plugin**, by decision 1 of `module-import.md`.

## What the songs use

5768 notes in seven songs.

| | Count | Says |
| --- | --- | --- |
| Notes without an instrument | 83, in five songs | Legato is needed, and rare |
| Volume changes under a sounding note | 876 | Pressure points matter |
| Pitch effects on rows without a note: `FIN`, `PVB`, `PBN` | 832 | Bends matter |
| `NOA` on a note | 1127, nearly all in one song | A noise period for each note |
| `RET` on rows without a note | 204, all but a few in one song | Repeated notes |
| `TBX` on a note; inside one | 309; 69 | Variants of a slot; ducks, arpeggios |
| Different instrument and table pairs in a song | 10 to 66 | A palette of 127 is enough |
| Absolute pitch in a table | 29 rows, one song | Key ─► Pitch by −12 semitones is needed, and rare |

The bundled instruments use absolute pitch more: a kick and a snare are drawn that way.

## What is worth taking for Studio

- **Oscillators in a channel**, each with its pitch. Taken.
- **Modulation of a modulation's settings.** Taken, as routes.
- **A duck laid over any note**, whatever its instrument. In Studio this is a chip effect that lowers voices when another starts, once chip effects exist.
- **Presets for the arpeggio's direction and octaves** (`ARC`): shapes offered when Steps are drawn, not a modifier of its own.

## Checking it

`chipnomad_lib` writes a song as a PSG itself (`ExporterPSG`). That is the reference for the frame by frame test of `module-import.md`, for songs without software oscillators: the PSG has frames only. For the others there is its WAV.

## Order of work

After the PT3 import, whose stages it shares. What it needs of `instruments.md` is built.

1. **Read the file.** `.cnm` and `.cni` are text. A reader of our own gives plain structs; the library's needs the whole of its project type.
2. **Instruments first**: open a `.cni` as a slot. 22 come with ChipNomad, and it tests the instrument with no song.
3. **Phrases to notes**, against the PSG reference.
4. **Timer oscillators**, when the note wire carries timers.

## Open questions

- **A new version.** ChipNomad is being moved to C++ on a branch (`cpp-migration`, December 2026) that was not read. Whether its file format changes is unknown.
- **Slots or edits.** A variant for each table laid over a note keeps the sound exact and makes up to twice the slots. Points on the note keep one slot and are easier to edit.
- **What users make with AY Plus** is worth asking its author before step 4.
