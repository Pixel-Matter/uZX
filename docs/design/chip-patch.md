# Chip patches: modifiers on a voice

> **Status: partly implemented.** `ChipPatch` and `PatchPlayer` are in `src/chip/`: ADSRs, LFOs, steps and what is played, such as the velocity, routed to any parameter of up to four layers of tone, noise and envelope oscillators, and of each other. μZX Instrument plays its notes through them, and its device edits the routes. The period offset and chip effects are not built; [What the code has today](#what-the-code-has-today) and [Order of work](#order-of-work) say which is which. Settled: a patch is modifiers and the routes that take them to a voice's parameters, and one player evaluates it for instruments and chip effects alike. Below, a **line** is a modifier with one route. The rest is a recommendation, and [Open questions](#open-questions) lists what still needs an answer.

How a chip instrument and a chip effect say what they do to a voice, frame by frame. This is the **Modifiers system** of [ROADMAP.md](../ROADMAP.md). It builds on [midi-ay-pipeline.md](midi-ay-pipeline.md), where a stage's logic takes a frame and gives a frame. It gives `ChipPatch` of [module-import.md](module-import.md) its shape, and a patch is what a palette slot of [midi-editor.md](midi-editor.md) holds. Code it touches: `src/chip/`, `src/plugins/uZX/instrument/`, `src/plugins/uZX/midi_effects/`.

## Why lines

Everything asked of the instrument so far is the same thing, a modifier on one field of a voice:

| Feature | Modifier | Field |
| --- | --- | --- |
| Amp envelope (built) | ADSR | Level |
| Pitch envelope (built) | ADSR | Pitch |
| Vibrato (built) | LFO | Pitch |
| Tremolo (built) | LFO | Level |
| Noise sweep | LFO or ADSR | Noise pitch |
| A tracker's ornament, its arpeggio | Steps, looped | Pitch |
| A tracker's sample | Steps | Level, the three switches, period offset, noise period |
| A drum's timbre | Constant | The switches, noise pitch |
| Velocity sensitivity | Velocity | Level |
| Keyfollow | Key (built) | Any |

Wired by hand, each row is its own code in the voice: the instrument had two envelopes wired to the level and the pitch, the roadmap's LFO alone is four more pairings, and a tracker's sample would be a second voice implementation beside the first. As lines, every row is data for one player, and a new pairing needs no code in the player.

## The model

[instruments.md](instruments.md) proposes the next model: layers of tone, noise and envelope oscillators with values of their own in place of the Constant modifier below, and modifiers that combine. Both are built. Where the two differ, that note is the newer.

```
played note, its age ─► PatchPlayer ─► NoteVoice
                        each modifier gives a value; each route takes one, times its amount, to its target
```

The types as they are in `src/chip/ChipPatch.h`, `LinearAdsr.h` and `Lfo.h`:

```cpp
struct Adsr { float attack, decay, sustain, release, hold; bool oneShot; };  // seconds; sustain 0..1
struct Lfo  { float rate, delay; Shape shape; Trigger trigger; bool bipolar; };  // Hz, seconds

using PatchModifier = std::variant<Adsr, Lfo>;

struct PatchRoute
{
    std::uint8_t source;   // which of the patch's modifiers
    PatchTarget target;    // InstrumentPitch, LayerPitch or LayerLevel
    float amount = 1.0f;   // in the target's unit
    std::uint8_t layer;    // whose, for a layer's target
};

struct ChipLayer           // sounds as a voice of its own
{
    ToneOscillator tone; NoiseOscillator noise; EnvelopeOscillator envelope;
    float level;
};

struct ChipPatch
{
    std::array<ChipLayer, maxLayers> layers;            // four, and numLayers
    std::array<PatchModifier, maxModifiers> modifiers;  // 48, and numModifiers
    std::array<PatchRoute, maxRoutes> routes;           // 104, and numRoutes
    std::array<std::int8_t, maxStepValues> stepValues;  // 2048, which each Steps has its part of
};
```

Planned beside them: `Constant { float value; }` in the variant, the other targets, and a patch's `priority`.

- **One modifier can have several routes.** The player steps it once a frame, whatever reads it.
- **A route reads its own modifier and the one that scales it**, never another route's result. The order of routes then matters only where two set the same switch.
- **An ADSR keeps a running value**; it is not computed from the note's age. It is `LinearAdsr`, with the arithmetic of `tracktion::LinEnvelope`, which the instrument used before, and a test holds the two equal in every frame. A note that starts on a voice whose envelope still has a level attacks from that level. An LFO keeps its phase, so when its rate changes it goes on from where it is.
- **A field no line names keeps what the note came with**: its played pitch, its level, and the timbre, pan and priority its channel's controllers give. A layer without routes is a plain note.
- **A patch is plain data of a fixed size**, with no JUCE types. A player allocates nothing while it plays, a patch is swapped by copying it, and a test feeds notes and compares frames.

### Modifiers

| Modifier | Reads | Gives | Built |
| --- | --- | --- | --- |
| ADSR | The gate, unless it is one-shot, and its own running value | 0 to 1 | Yes |
| LFO | Age; a free one the number of the frame in the song | −1 to 1, or 0 to 1: one of eight waves after its delay, or a random value for each cycle | Yes |
| Constant | Nothing | Its value | No: with the first patch that needs it |
| Steps | Age and the gate | The step's value, in the target's unit, or the sum of the steps so far. They repeat their loop while the gate is open, then go on after it. The last value stays | Yes |
| Velocity, Pressure, Mod Wheel | The played note and its channel | 0 to 1 | Yes |
| Timbre | Controller 74 of the note | −1 to 1 | Yes |
| Key | The played key | Octaves from C4 | Yes |
| Another controller | The note's channel | 0 to 1 | Later, same shape |
| Sidechain | Another voice | | Does not fit: see [What lines do not express](#what-lines-do-not-express) |

An ADSR's times and an LFO's rate are in seconds and Hz, as the knobs show them. An ADSR's hold and an LFO's delay are rounded to whole frames, so a sine starts at zero in the frame the delay ends. Steps count frames.

### Targets

Each target has a unit and one rule for combining its lines. Period offset is planned; the others are built, and so are a modifier's own settings, which are added to.

| Target | Unit | How its lines combine |
| --- | --- | --- |
| Pitch | Semitones | Added to the played pitch |
| Period offset | The chip's tone period | Added. The field is planned in `module-import.md`; the mixer adds it after the tuning |
| Level | 0 to 1 | Each line leaves a share of the level, `1 − amount × (1 − value)`, with an LFO's value taken as 0 to 1. At amount 1 an ADSR is the level's envelope. At 0.5 an LFO is a tremolo that takes half away at its lowest |
| Noise pitch | Semitones, 0 to 60 from the lowest noise | Added to the note's |
| Envelope pitch | Semitones | Added to the envelope's own |
| Noise period | The chip's steps | Added to the pitch's period |
| Pan | Places: any, left, centre, right | Steps set it, and may set it to any. The others are added to it in places, from the centre where it is any, and the sum is rounded to one of the three. A layer's own pan is before the note's, which only the first layer on any has: two layers can keep two sides |
| Tone, Noise, Envelope | Switch | The last line sets it; on from the amount's share of the modifier's range. The envelope's drives the chip's envelope too, and restarts it when it comes on |
| Envelope shape | The eight of `EnvelopeShape` | The last line sets it |

Pitch and period offset are the same sound in two units: semitones for what a musician sets, chip periods for what a tracker's sample states exactly.

### When a note ends

A note ends when an ADSR on Level at full amount has ended, which is after its release; the instrument ended a note the same way before, when its amp envelope was idle. A layer with no such ADSR ends with its gate, and a note ends with the last of its layers. A layer ends at once when steps on its Level come to their end at 0, though its ADSR goes on.

## Examples

**The instrument's own patch** has two lines for each layer, from the parameters, then those that were added:

```cpp
{ PatchTarget::LayerLevel, Adsr { ampAttack, ampDecay, ampSustain, ampRelease } },
{ PatchTarget::LayerPitch, Adsr { pitchAttack, pitchDecay, pitchSustain, pitchRelease }, pitchDepth },
{ PatchTarget::InstrumentPitch, Lfo { 6.0f, 0.2f }, 0.3f },  // a late vibrato
{ PatchTarget::InstrumentLevel, Lfo { 4.0f }, 0.25f },       // a soft tremolo
```

The LFO is written once in the player, for both.

**A kick as a tracker's sample**, line by line, once Period offset and Constant are built. `volumes` makes steps from chip volumes, 15 being a level of 1:

```cpp
{ PatchTarget::PeriodOffset, Steps { { 0, 256, 512, 640, 640, 768, 896, 1024, 1152 } } },  // falls from the note
{ PatchTarget::LayerLevel,   Steps { volumes({ 15, 14, 12, 10, 8, 6, 4, 2, 1, 0 }) } },
{ PatchTarget::Noise,        Steps { { 1, 0 } } },  // the first frame only
{ PatchTarget::NoisePitch,   Constant { 24 } },    // period 8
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

- **Velocity, pressure and the Level knob need no lines.** A note comes to the player with its velocity as its level, the lines take their shares of it, the note's pressure is added beside that, and the layer's Level scales the sum: `level × (velocity × shares + pressure)`, the instrument's law from before the patch. `ChipInstrumentVoice` adds the pressure. A line of velocity or pressure comes on top.
- **Once a patch has timbre targets**, it is played on what its channel's controllers say, which `MPEInstrumentFx` applies before the patch. A line then overrides a controller, and a field without a line keeps the controller's value. This is a recommended answer to the open question of `midi-editor.md` about the timbre controllers on the instrument's input: they stay the defaults under any patch. Steps on a switch, the noise pitch or the shape do so.
- **A chip effect** is a decoder, the player run on each voice of the frame, and an encoder. A vibrato effect is a patch of one LFO line whose rate, delay and amount are the plugin's three parameters. The age of each voice is the one piece of state an effect needs beside the player's: a small table keyed by channel and key, reset when a voice has `attack` set and dropped when the voice is gone from the frame.
- **Inside the instrument or after it** is then only a matter of which plugin holds the line, as `midi-ay-pipeline.md` says of packaging. A vibrato line in a patch belongs to that instrument; a vibrato effect bends every voice on the track.

### What lines do not express

Each of these needs something that a function of one note and its age does not have, so each stays a frame function of its own:

- **Portamento and legato** need the pitch of the note before: a playing mode of the instrument. They are built. The patch carries the mode and the glide, and `VoiceManager` acts on them, not the player.
- **Echo** adds voices from earlier frames.
- **An arpeggiator that restarts the envelope** works on performance MIDI, before the instrument.
- **Sidechain** needs another voice's value.

## Where a patch lives

- **Code.** `ChipPatch`, `PatchPlayer`, `LinearAdsr` and `Lfo` in `src/chip/`, beside `NoteFrame`: no JUCE, tested frame in and frame out, and they go wherever the mixer goes ([Where the stages run](midi-ay-pipeline.md#where-the-stages-run)). The player's state for a voice is its age, its gate, the running value of each ADSR and the phase of each LFO; steps keep where they are and their sum the same way.
- **Slot 0**, the plugin's own patch, is the instrument's parameters: `OscParameters::patch` makes its lines from them each time a note starts. Knobs and automation are parameters, as before.
- **A palette slot** holds a patch as a tree in the project, once step 3 of `midi-editor.md` builds the palette. The `.uzx` format version is decided there, as `module-import.md` says.
- **A PT3 sample with its ornament** is a patch of steps lines: the sample's lines share its loop, and the ornament's line has its own. One patch type and one player then serve the ADSR instrument and an imported module, as `module-import.md` plans. A step can add its value to a running sum, as a sample's tone and noise offsets and its volume slide do.

## What the code has today

| Need | Today |
| --- | --- |
| The voice's logic | `PatchPlayer` in `src/chip/`: layers of three oscillators, and modifiers routed to any parameter. `ChipInstrumentVoice` is the MPE side: it gives the player what is played, and a note's pitch and velocity for each layer, then adds the pressure |
| Its parameters | `ChipInstrumentFx::OscParameters`: the `LayerValues` of the first layer. The other layers are in `InstrumentLayers`, the steps in `InstrumentSteps`, the modifiers and their routes in `InstrumentModifiers` |
| Its controls | `ChipOscillatorControls`: a control for each parameter, in the groups Tone, Noise, Envelope, Amp and Pitch. `ModifierList` and `ModifierEditor`: the modifiers. `FramesView`: the steps |
| Tests | `tests/chip/PatchPlayerTest.cpp`, without JUCE; `LinearAdsr` and `ChipInstrumentFx` in `ChipInstrument.test.cpp` |
| Timbre | The oscillators' (`PatchPlayer::timbre`); `NoteControllers` replaces what its channel was sent |
| Frame rate | The constant `noteFrameRate`, 50 |
| Chip effects | None. `NoteDecoder` and `NoteEncoder` are what one is built on |
| A place without JUCE | `src/chip/`: `NoteFrame`, `ChipAllocator` and the register writer, which also build on their own |

## Order of work

The voice's logic is out of the MPE template, and the player has ADSR, LFO and steps lines. What is left:

1. **Period offset and the volume law**, the rest of behaviour step 3 of `module-import.md`, whose fidelity test checks them against zxtune.
2. **The first chip effect**: the player on the chip-note stream, with the age table. This is the one item left in `midi-ay-pipeline.md`'s order of work.
3. **Drawing an ADSR and an LFO** in the frames view, as steps are.

The other targets come with the first line that needs them.

## Open questions

- **A line's numbers as knobs and automation.** Slot 0 keeps its parameters. A plugin's parameter list is fixed, so the numbers of an added line, or of another slot's patch, are not in it. This is the automation question of `midi-editor.md`, and its likely shape, a fixed set of macro knobs that a patch maps to its lines' amounts, fits here.
- **PT3's level.** A sample's level and its volume slide add in chip volume steps, and the sum goes through the volume law's table with the note's volume. Whether that is an accumulating steps line or a second, added level target is left to the fidelity test.
- **Rates that follow the tempo**: the TODO's play rate (a quarter, a dotted eighth, a count of frames) for LFOs and steps.
- **Sizes.** How many lines a patch has and how many steps a table has, set when PT3 modules show what their samples need.
- **A written form.** None is planned: a patch is edited in the device. Presets as text would be these same lines written out, not a second model.
