# Chip patches: modifiers on a voice

> **Status: proposal, not implemented.** Settled: a patch is a list of lines, each one a modifier driving one field of a voice, and one player evaluates it for instruments and chip effects alike. The rest is a recommendation, and [Open questions](#open-questions) lists what still needs an answer. Today μZX Instrument is two ADSRs wired by hand, and there are no chip effects.

How a chip instrument and a chip effect say what they do to a voice, frame by frame. This is the **Modifiers system** of [ROADMAP.md](../ROADMAP.md). It builds on [midi-ay-pipeline.md](midi-ay-pipeline.md), where a stage's logic takes a frame and gives a frame. It gives `ChipPatch` of [module-import.md](module-import.md) its shape, and a patch is what a palette slot of [midi-editor.md](midi-editor.md) holds. Code it touches: `src/chip/`, `src/plugins/uZX/instrument/`, `src/plugins/uZX/midi_effects/`.

## Why lines

Everything asked of the instrument so far is the same thing, a modifier on one field of a voice:

| Feature | Modifier | Field |
| --- | --- | --- |
| Amp envelope (exists) | ADSR | Level |
| Pitch envelope (exists) | ADSR | Pitch |
| Vibrato | LFO | Pitch |
| Tremolo | LFO | Level |
| Noise sweep | LFO or ADSR | Noise period |
| A tracker's ornament, its arpeggio | Steps, looped | Pitch |
| A tracker's sample | Steps | Level, the three switches, period offset, noise period |
| A drum's timbre | Constant | The switches, noise period |
| Velocity sensitivity | Velocity | Level |
| Keyfollow | Key | Any |

Wired by hand, each row is its own parameters, its own code in the voice and its own controls. `ChipInstrumentVoice` has two envelopes and ten parameters for the first two rows, the roadmap's LFO alone is four more pairings, and `module-import.md` plans a second voice implementation beside the first for steps. As lines, every row is data for one player, and a new pairing needs no code.

## The model

```
played note, its age ─► PatchPlayer ─► NoteVoice
                        each line: its modifier's value, times its amount, applied to its target
```

A sketch of the types, not their final form:

```cpp
struct Constant { float value; };
struct Adsr     { float attack, decay, sustain, release; };  // seconds; sustain 0..1
struct Lfo      { float rate, delay; };                      // Hz, seconds
struct Steps    { StepTable values; int loopFrom = -1; int framesPerStep = 1; };

struct PatchLine
{
    PatchTarget target;
    std::variant<Constant, Adsr, Lfo, Steps> modifier;
    float amount = 1.0f;  // in the target's unit
};

struct ChipPatch
{
    std::array<PatchLine, maxLines> lines;
    int numLines = 0;
    int priority = 0;
};
```

- **A line reads only the played note and its age**, never another line's result. The order of lines then matters only where two set the same switch.
- **A field no line names keeps what the note came with**: its played pitch, its level, and the timbre, pan and priority its channel's controllers give. An empty patch is a plain note.
- **A patch is plain data of a fixed size**, with no JUCE types. A player allocates nothing while it plays, a patch is swapped by copying it, and a test feeds notes and compares frames.

### Modifiers

| Modifier | Reads | Gives | First version |
| --- | --- | --- | --- |
| Constant | Nothing | Its value | Yes |
| ADSR | Age, and when the gate closed | 0 to 1 | Yes: it exists |
| LFO | Age | −1 to 1: a sine that starts at 0 after its delay | Yes |
| Steps | Age | The step's value, in the target's unit. After the last step it returns to its loop step, or holds the last value | Yes, with module import |
| Velocity, Pressure, Timbre, Controller | The played note and its channel | 0 to 1 | Later, same shape |
| Key (keyfollow) | The played key | Semitones from a centre key | Later, same shape |
| Random | Age | −1 to 1: a new value for each note or each step | Later, same shape |
| Sidechain | Another voice | | Does not fit: see [What lines do not express](#what-lines-do-not-express) |

An ADSR's times and an LFO's rate are in seconds and Hz, as the knobs show them. Steps count frames.

### Targets

Each target has a unit and one rule for combining its lines.

| Target | Unit | How its lines combine |
| --- | --- | --- |
| Pitch | Semitones | Added to the played pitch |
| Period offset | The chip's tone period | Added. The field is planned in `module-import.md`; the mixer adds it after the tuning |
| Level | 0 to 1 | Each line leaves a share of the level, `1 − amount × (1 − value)`, with an LFO's value taken as 0 to 1. At amount 1 an ADSR is the level's envelope. At 0.5 an LFO is a tremolo that takes half away at its lowest |
| Noise period | 0 to 31 | Added to the note's |
| Pan | 0 to 1 | Added to the note's pan, or to the centre when it asks for no place |
| Tone, Noise, Envelope, Drives envelope | Switch | The last line sets it; on from 0.5 |
| Envelope shape | The eight of `EnvelopeShape` | The last line sets it |
| Envelope restart | Event | Fires in the frame its line turns on |

Pitch and period offset are the same sound in two units: semitones for what a musician sets, chip periods for what a tracker's sample states exactly.

### When a note ends

Today a note ends when its amp envelope is idle. With lines, a note ends when its gate has closed and no ADSR on Level is still in its release. It ends at once when steps on Level without a loop reach a last value of 0. A patch with no line on Level ends with its gate.

## Examples

**Today's instrument** is already a patch of three lines, their numbers its ten parameters:

```cpp
{ PatchTarget::Level, Constant { ampLevel } },
{ PatchTarget::Level, Adsr { ampAttack, ampDecay, ampSustain, ampRelease } },
{ PatchTarget::Pitch, Adsr { pitchAttack, pitchDecay, pitchSustain, pitchRelease }, pitchDepth },
```

**A lead with a late vibrato and a soft tremolo** is two more lines and no new code:

```cpp
{ PatchTarget::Pitch, Lfo { .rate = 6.0f, .delay = 0.2f }, 0.3f },  // 0.3 semitones each way
{ PatchTarget::Level, Lfo { .rate = 4.0f }, 0.25f },                // takes a quarter away at its lowest
```

**A kick as a tracker's sample**, line by line. `volumes` makes steps from chip volumes, 15 being a level of 1:

```cpp
{ PatchTarget::PeriodOffset, Steps { { 0, 256, 512, 640, 640, 768, 896, 1024, 1152 } } },  // falls from the note
{ PatchTarget::Level,        Steps { volumes({ 15, 14, 12, 10, 8, 6, 4, 2, 1, 0 }) } },
{ PatchTarget::Noise,        Steps { { 1, 0 } } },  // the first frame only
{ PatchTarget::NoisePeriod,  Constant { 8 } },
```

Played at full velocity on a note whose tone period is 512, it comes out as:

| Frame | Tone period | Volume | Noise |
| --- | --- | --- | --- |
| 0 | 512 | 15 | On, period 8 |
| 1 | 768 | 14 | Off |
| 2 | 1024 | 12 | Off |
| 8 | 1664 | 1 | Off |
| 9 | 1664, held | 0: the note ends | Off |

## Instruments and effects

One player serves both. What differs is what the played note is.

| | In μZX Instrument | In a chip effect |
| --- | --- | --- |
| The played note | The MPE note: key, velocity, pressure, bend, timbre | A voice of the incoming frame, as the instrument or the effect before left it |
| Age | Frames since the note on | Frames since the voice had `attack` set |
| Gate | Closes at the note off, and the release follows | None: the chip-note stream has no gates, so an ADSR never reaches its release, and a voice ends when it leaves the stream |
| Bookkeeping | `VoiceManager`, as today | The age of each voice, written once for all effects |

- **The instrument** applies its channel's controllers first and the patch after. A line then overrides a controller, and a field without a line keeps the controller's value. This is a recommended answer to the open question of `midi-editor.md` about the timbre controllers on the instrument's input: they stay the defaults under any patch.
- **A chip effect** is a decoder, the player run on each voice of the frame, and an encoder. A vibrato effect is a patch of one LFO line whose rate, delay and amount are the plugin's three parameters. The age of each voice is the one piece of state an effect needs beside the player's: a small table keyed by channel and key, reset when a voice has `attack` set and dropped when the voice is gone from the frame.
- **Inside the instrument or after it** is then only a matter of which plugin holds the line, as `midi-ay-pipeline.md` says of packaging. A vibrato line in a patch belongs to that instrument; a vibrato effect bends every voice on the track.

### What lines do not express

Each of these needs something that a function of one note and its age does not have, so each stays a frame function of its own:

- **Portamento and legato** need the pitch of the note before: a playing mode of the instrument.
- **Echo** adds voices from earlier frames.
- **An arpeggiator that restarts the envelope** works on performance MIDI, before the instrument.
- **Sidechain** needs another voice's value.

## Where a patch lives

- **Code.** `ChipPatch`, `PatchLine` and `PatchPlayer` in `src/chip/`, beside `NoteFrame`: no JUCE, tested frame in and frame out, and they go wherever the mixer goes ([Where the stages run](midi-ay-pipeline.md#where-the-stages-run)). The player's state for a voice is its age, the frame its gate closed, and a running sum for each steps line that accumulates.
- **Slot 0**, the plugin's own patch, is today's ten parameters: its lines read them each time a note starts, as `updateParams` does now. Knobs and automation do not change.
- **A palette slot** holds a patch as a tree in the project, once step 3 of `midi-editor.md` builds the palette. The `.uzx` format version is decided there, as `module-import.md` says.
- **A PT3 sample with its ornament** is a patch of steps lines: the sample's lines share its loop, and the ornament's line has its own. This replaces the two voice implementations `module-import.md` plans, an ADSR patch and a step patch, with one patch type and one player. Steps need one thing more for it: a step can add its value to a running sum, as a sample's tone and noise offsets and its volume slide do.

## What the code has today

| Need | Today |
| --- | --- |
| The voice's logic | `ChipInstrumentVoice`: two `tracktion::LinEnvelope`s advanced once a frame, wired to level and pitch inside JUCE's MPE voice |
| Its parameters | `ChipInstrumentFx::OscParameters`: ten `ParameterValue`s, read at note start |
| Its controls | `ChipOscillatorControls`: a knob for each parameter |
| Timbre | None in the instrument: `NoteControllers` gives a voice its channel's |
| Frame rate | The constant `noteFrameRate`, 50 |
| Chip effects | None. `NoteDecoder` and `NoteEncoder` are what one is built on |
| A place without JUCE | `src/chip/`: `NoteFrame`, `ChipAllocator` and the register writer, which also build on their own |

## Order of work

Refactor first, then change behaviour.

1. **Voice logic out of the MPE template.** This is refactoring step 2 of `module-import.md`, done once for both. A plain function in `src/chip/` takes the note's state and age and gives the voice's pitch and level. `tracktion::LinEnvelope` cannot come along, so the function gets a linear ADSR of its own, tested frame by frame against `LinEnvelope` over a whole note. Nothing a user hears changes.
2. **`ChipPatch` and `PatchPlayer` with Constant and ADSR.** Slot 0 becomes the three lines above. A note's pressure keeps its place, added after the lines as today, until the roadmap's velocity and pressure module says otherwise.
3. **LFO**, with the first new controls: vibrato and tremolo in the instrument. This is the roadmap's LFO item.
4. **Steps**, together with behaviour step 3 of `module-import.md`, whose fidelity test checks them against zxtune.
5. **The first chip effect**: the player on the chip-note stream, with the age table. This is the one item left in `midi-ay-pipeline.md`'s order of work.
6. **Editing a patch's lines** in the device: adding a line, choosing its modifier and target, drawing an ADSR, steps and an LFO.

Steps 1 to 3 need nothing from the palette or the import.

## Open questions

- **A line's numbers as knobs and automation.** Slot 0 keeps its ten parameters. A plugin's parameter list is fixed, so the numbers of an added line, or of another slot's patch, are not in it. This is the automation question of `midi-editor.md`, and its likely shape, a fixed set of macro knobs that a patch maps to its lines' amounts, fits here.
- **One value scaling a line.** A mod wheel on vibrato depth, or a note's timbre (controller 74) as its instrument's one designated knob, is a performance value scaling a line's amount. Recommended: a line may name one such value to scale its amount by, and nothing deeper, so the player stays a single pass with no order to resolve.
- **PT3's level.** A sample's level and its volume slide add in chip volume steps, and the sum goes through the volume law's table with the note's volume. Whether that is an accumulating steps line or a second, added level target is left to the fidelity test.
- **An LFO's phase.** Each voice's LFO starts with its note, so the vibratos of a chord are apart by their note starts. One phase for the whole plugin is the other choice.
- **Rates that follow the tempo**: the TODO's play rate (a quarter, a dotted eighth, a count of frames) for LFOs and steps.
- **Sizes.** How many lines a patch has and how many steps a table has, set when PT3 modules show what their samples need.
- **A written form.** None is planned: a patch is edited in the device. Presets as text would be these same lines written out, not a second model.
