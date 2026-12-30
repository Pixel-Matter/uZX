# Instruments: layers, oscillators and modifiers

> **Status: implemented.** All the steps of the [order of work](#order-of-work) are built: the refactoring, the engine's fix for the selector, the noise and envelope oscillators, the palette with its selector, the layers, the steps with the frames view, the modifiers that go to any parameter, the LFO's shapes with hold and one-shot, and Mono, Legato and glide. What each left out is said there. One plugin for every kind of chip instrument, made of layers of oscillators, with modifiers routed to anything. The owner asked for oscillators as the unit and for modifiers that combine as in Bitwig Studio; how both are done here is a recommendation. [What stands in the way](#what-stands-in-the-way) was read in the code and in the engine, not run.

How a note of an MPE clip finds its instrument, what an instrument is, and what of it reaches MIDI to PSG. [midi-ay-pipeline.md](midi-ay-pipeline.md) has the stages and the wires, [chip-patch.md](chip-patch.md) the patch player that exists, [midi-editor.md](midi-editor.md) the palette and the note editor, [module-import.md](module-import.md) the import of PT3, [chipnomad-import.md](chipnomad-import.md) how ChipNomad works and what of it becomes what.

## The answer

**One plugin, one kind of instrument.** A layer sounds on one channel of the chip. In it are oscillators: tone, noise, envelope. Modifiers belong to the instrument, and a route takes one to any parameter.

```
Instrument      name, colour, Poly / Mono / Legato, glide, Pitch, Level
 ├ Layer ×1–4           one chip channel: Level, Pan, Priority
 │  └ Oscillator ×1–3   Tone, Noise or Envelope: On, Pitch, Period, Shape
 ├ Modifier ×n          ADSR, LFO, Steps; velocity, key, pressure, timbre, a controller
 └ Route ×n             modifier ─► parameter: an amount, and a second modifier that scales it
```

| Wanted | Is |
| --- | --- |
| Synth | One layer, ADSRs and LFOs |
| Stack, such as a double kick | Two or more layers |
| Tracker instrument | One layer, Steps |
| A synth lead with a tracker's arpeggio | One layer, an ADSR on Level and Steps on Pitch |

No instrument stores its kind, and no code asks for it.

### Why not a plugin for each kind

With one instrument plugin on a track, several kinds of plugin over one palette do work. What they cost:

- **A track plays only its plugin's kind.** A slot of another kind could be chosen for a note and could not sound. In ChipNomad one track plays all its kinds.
- **The kinds do not mix**: no ADSR over a drawn arpeggio.
- **Mono, glide, priority, the palette's editing and the frames view** are made once for each kind.

A second plugin is right where the wires differ: an arpeggiator before the instrument, a chip effect after it.

## From a clip to MIDI to PSG

```
MIDI clip, MPE            note: key, velocity, colour, bend, pressure, timbre
   │  which instrument    note's colour, else the clip's instrument, else 0
   ▼
playback sequence         channel 3:  CC 103 = 5, then note on
   │
   ▼  μZX Instrument
selector                  channel 3 plays slot 5; the note keeps the slot it started with
voice mode                a new voice, or the one that sounds takes the note (Mono, Legato)
modifiers, routes         every frame: each modifier's value, then each parameter
layers                    each layer with an oscillator on: one voice, or two
   │
   ▼
note wire                 a channel for each voice: pitch, level, timbre, priority. No slot, no layer
   │
   ▼  MIDI to PSG         three voices to A, B, C; envelope; noise; tuning ─► registers
```

**After the instrument nothing knows of instruments.** MIDI to PSG and the chip effects get voices.

### Which instrument a note plays

The first that is set:

1. **The note's colour**, 1 to 127: a slot of the project's palette. As decided in `midi-editor.md`.
2. **The clip's instrument**: a slot number on the clip. New here: until now only the note had one. A bass clip then needs no colour on its notes, a copy of it with another slot is one change, and a recorded take keeps the instrument it was played with.
3. **0: the plugin's own instrument**, whose knobs are the plugin's parameters.

The playback sequence resolves 1 to 3, so the wire carries one number and the plugin knows nothing of clips.

**Live notes** have no colour. A channel that was sent no selector plays the slot the device shows, a value in the plugin's state. The device shows the selected note's slot, so a clicked note is heard with its own instrument. All notes off, as a stop or a jump sends, forgets the channels' selectors.

## Oscillators in a layer

On the AY a channel sounds its tone and its noise through one gate: both on, each chops the other. Its loudness is one, a volume or the envelope. So:

- **A layer is a list of oscillators that share a channel.** On the AY it holds at most one of each kind.
- **Level, Pan and Priority belong to the layer.** The chip has no volume for the noise alone.
- **None of them is the parent.** Noise under a tone and a tone under noise are the same registers. With a parent there would be two ways to write one sound.
- **An oscillator in a layer of its own is freestanding** and takes a channel of its own.

### Three ways to say it

| | N and E inside each tone | Oscillators nested in oscillators | A layer with a list (recommended) |
| --- | --- | --- | --- |
| A noise or an envelope alone | A tone layer with its tone off | Yes | Yes |
| The same sound written two ways | No | Yes: which one is the parent | No |
| A timer oscillator, as ChipNomad's software one | One more special section | Yes | One more kind |
| A chip whose noise has a channel of its own | The switches mean nothing | Yes | A layer with one oscillator |
| Work now | A noise and an envelope section, each with its parameters and routes | The same, and a tree to walk | The same |
| Changing later | Convert the files, raise the format version | | |

**The list costs what N and E cost**, because the noise and the envelope need the same parameters and routes either way. So there is no cheaper first version to start from.

**On screen it still reads as nesting**: noise added to a tone shows indented under it, and dragging it out makes a layer.

### Other chips

From general knowledge, except the SAA1099, which was looked up. Nothing is built for them.

| Chip | How its noise and tones meet | As layers |
| --- | --- | --- |
| YM2149, the SSG part of YM2203 and its family | As the AY | The same |
| SAA1099 | Tone and noise switches for each of six channels | The same, other counts |
| SN76489, NES, Game Boy | Noise is a channel of its own | One oscillator a layer |
| SID | One oscillator changes another **across** channels: sync, ring modulation | One a layer, and a link between layers |
| FM | One operator modulates another, in one direction | The list needs an order or a link |

The last two need a direction. It can be added as an attribute on an oscillator, whose absence means the gate of today. That does not break old files.

### An oscillator's parameters

| | Tone | Noise | Envelope |
| --- | --- | --- | --- |
| **On** | Yes | Yes | Yes |
| **Pitch**, semitones | Whole | Yes | Whole |
| **Detune**, cents | Added to its pitch | | Added to its pitch |
| **Period**, in the chip's steps | Added after the tuning | Added to its pitch's | Added after the tuning |
| **Shape**, **Restart** | | | The eight shapes; whether a note restarts it |

- **How far a pitch follows the keys is a route, not a parameter.** The tone and the envelope play the key, the noise its own pitch. The key counts octaves from C4 as a modifier, so key ─► Pitch by −12 semitones is a fixed pitch, C4 plus the knob, for a drum's tone and a tracker's absolute step. Key ─► the noise's Pitch by +12 follows the keys in full. Each oscillator had a Key follow of its own at first; it was a second way to say the same.
- **Pitch and Detune are two parameters, not two knobs of one.** With one value, a Detune past half a semitone would move the Pitch knob to the next. A modifier is sent to Pitch and moves it smoothly, so Detune is no target. The patch has their sum.
- **Noise has a pitch, and a period added to it.** The pitch counts semitones up from the lowest noise, 0 to 60: `period = 32 × 2^(−pitch / 12)`, rounded and held to 1 to 31. What is sent to its Pitch acts on it, and nothing else. Half a semitone is fine enough to reach each of the 31 periods, so the note wire carries the pitch alone, and the exact period gets through.
- **Bends and glide move the tone and the envelope**, one of a fixed pitch too: its route reads the key that was struck.
- **Instrument Pitch** moves all the layers: one vibrato for the tone and the envelope of each. A noise takes none of it.

**A timer oscillator is a fourth kind, for later**: pulse width, sync, wavetables and samples. The AY emulator plays timers already ([timer-fx.md](timer-fx.md)), from TAYM clips. What is missing is the way there: a voice that carries a timer on the note wire, and a mixer that writes its commands. Nothing in the layer has to change for it.

### What a layer sends

| The layer's oscillators that are on | On the wire |
| --- | --- |
| None | Nothing: the layer gives up its chip channel, and may take one again |
| Tone, noise, or both | One voice |
| Envelope, with or without noise | One voice whose pitch is the envelope's |
| Tone and envelope | One, whose pitch is the tone's, with the envelope's as an offset from it (`envelopeOffset`) |

The offset was two voices in an earlier draft, one of them only driving the envelope. When the sounding one lost its chip channel, the other moved the envelope on under other notes. As one voice they cannot part, and a note takes one of the wire's fifteen channels.

**The chip has one noise and one envelope.** Two layers may both use them, and the better one's period is heard in both. The device marks an oscillator that lost.

## The example

One note, four oscillators:

```
Layer 1   Tone       Pitch ◄ ADSR 1
          Noise      On ◄ Steps: 8 frames, then off    Pitch ◄ Steps and key, 4 semitones an octave
          Level ◄ ADSR 2
Layer 2   Tone       Pitch +7
          Level ◄ Steps
Layer 3   Envelope   On ◄ Steps: 4 frames, then off    Pitch ◄ Steps around +12    Shape ◄ Steps
```

| Frames | Layer 1 | Layer 2 | Layer 3 | Chip channels |
| --- | --- | --- | --- | --- |
| 0–3 | Tone and noise | Tone | Envelope | 3 |
| 4–7 | Tone and noise | Tone | | 2 |
| from 8 | Tone | Tone | | 2 |

**For four frames this note is the whole chip.** A bass held at the same priority loses its channel for those frames and has it back after. Layer 3 at a lower priority gives way to the bass instead.

## Modifiers and routes

A patch is modifiers and the routes from them, as in Bitwig Studio, whose [modulation system](https://www.bitwig.com/userguide/latest/the_unified_modulation_system/) gives the pattern.

`PatchRoute` in `src/chip/ChipPatch.h` has it whole:

```cpp
struct PatchRoute
{
    std::uint8_t source;           // which modifier
    PatchTarget target;            // which parameter: of the instrument, a layer, a modifier or a route
    float amount;                  // in the target's unit
    std::uint8_t owner;            // which layer, modifier or route has the parameter
    std::uint8_t scale = noScale;  // a modifier that scales the amount, or none
};
```

| In Bitwig | Here |
| --- | --- |
| One modulator moves many parameters | Yes: a route each |
| Many modulators move one parameter | Yes: the target's rule combines them |
| A second source scales a route | Yes, `scale` |
| A modulator moves another's settings | Yes: a modifier's settings are targets |
| Each note has its own | Always |
| Curves on a route; Math, Mix, Quantize, Sample and Hold | Later. Curves are a field of the route, the others are kinds of modifier that read other modifiers |
| Voice stacking | Layers |

**What combining gives, with nothing more than routes:**

| Wanted | Routes |
| --- | --- |
| Vibrato that grows in | LFO ─► Pitch, scaled by an ADSR |
| Vibrato on the mod wheel | LFO ─► Pitch, scaled by the mod wheel |
| A kick that falls further when hit harder | ADSR ─► Pitch, scaled by velocity |
| An LFO that speeds up | ADSR ─► the LFO's rate |
| Noise that is brighter on high keys | Key ─► its Pitch |
| An arpeggio over a slow pitch fall | Steps ─► Pitch and ADSR ─► Pitch: they add up |

### Why not Tracktion's own modifiers

The engine has the same idea: an LFO, a step or a random modifier assigned to parameters, each with an amount, an offset and a curve. A modifier's settings are parameters too, so one can move another. It does not fit inside an instrument:

| | Tracktion's | Needed here |
| --- | --- | --- |
| Whose | A track's: one value for all its notes. A note on restarts it for every note that sounds | Each note's own |
| When | Once a block of audio | Once a frame, on the frame |
| Moves | Automatable parameters of plugins | A slot's values, which are not parameters |
| Kinds | LFO, breakpoints, step, random, envelope follower, MIDI tracker | An ADSR with a release, steps with a release point |
| Scaling one by another | No | Yes |

It would also tie the player to the engine, and `src/chip/` is to run on hardware.

**They fit outside the instrument**: slow movement of a whole track, such as an LFO on the plugin's own knobs or on macros. Nothing here stands in the way of that. Studio has no interface for them yet.

### How routes to one parameter combine

| Parameter | Rule |
| --- | --- |
| Pitch, Period, a modifier's settings | Added to the parameter's own value |
| Pan | Added to it in whole places, but for steps, which take its place |
| Level | Each takes its share, and an amount below 0 takes it at the modifier's top in place of its bottom |
| On | The last route sets it: on where the modifier has the amount's share of its range or more, and with an amount below 0 where it has less. Without a route, the parameter's own value |
| Shape | The last route sets it, by its number |

The rule belongs to the parameter, so a route has no mode to choose.

### In which order

A modifier may read another, by a route to its settings and by that route's scale. `PatchPlayer` puts each after those it reads when a note starts, then goes once through the modifiers and once through the routes in every frame. **A circle is allowed**: two LFOs may move each other's rates. One of them then reads the other's value of the frame before, which is always there, so there is nothing to refuse and to explain in the device.

### The modifiers

| Modifier | Settings | Who needs it |
| --- | --- | --- |
| **ADSR** | Built, with hold, and one-shot, which runs to its end whatever the key does | ChipNomad's AHD |
| **LFO** | Built: rate, delay; one of eight shapes, Random among them, around zero or up from it; free, per note, once, hold | ChipNomad's ten shapes, four triggers |
| **Steps** | Built: values; loop; frames per step; add up or not. The steps after a loop play when the key is let go | PT3, Bitphase, ChipNomad |
| **Velocity, Key, Pressure, Timbre, Mod Wheel** | Built. None: they are how the note is played | Everyone |
| **Another controller** | Which controller | When someone asks |

**Steps** are one lane each, with a loop and a speed of its own. The editor shows lanes under each other on one ruler. A tracker's sample is several lanes with one loop.

**Velocity and pressure set the level without a route too**, as `chip-patch.md` has it, and as modifiers they come on top. An instrument that is as loud however it is struck needs a switch for that law, which is not built.

**Sizes**: 4 layers, 52 modifiers, 108 routes, 2304 step values: all that four layers can have, with 64 steps in each of nine lanes, and eight modifiers with 64 routes that are added to them. From the corpus: a sample has up to 64 steps and eight lanes, an ornament up to 244 steps, and 22 of 2841 have over 64.

## Mono, Legato, glide

Settings of the instrument, not of a layer. They are about two notes, so they are not modifiers.

| Mode | A new note of this instrument |
| --- | --- |
| Poly | Starts a voice beside the others, as today |
| Mono | Ends the one before it, and starts anew |
| Legato | While another key is held: takes over its voice. The pitch moves, and the envelopes run on. When its key goes up, the held key has the voice again |

**Glide** is a time. In Mono the pitch goes to the new note from where that of a sounding one was, in Legato only where the note is slurred. So a clip says which notes slide, by which overlap. The notes of other slots are not touched: a bass in Mono does not cut the lead on the same track.

**The ChipNomad import uses Legato** for a note without an instrument: the pitch changes and the sound runs on. PT3 has no such note, as every note there restarts its sample. Slides are bends, as `module-import.md` has them.

## Where it is kept

| | |
| --- | --- |
| **Palette** | A tree in the project: an `INSTRUMENT` for each slot. The first layer's values are its properties, and each other layer is a `LAYER` child with the same ones. A `MODIFIER` child has its number, its kind and its settings |
| **The plugin's own instrument** | The same properties and children in the plugin's state. Copying it to a slot is copying them |
| **A route** | A `ROUTE` child of the tree that has the parameter: the instrument, a `LAYER` or a `MODIFIER`. So a layer that is copied or removed takes its routes along, and nothing has to follow positions |
| **A route's source and scale** | The modifier's number, which stays when others go. It is not called an id, as the engine gives new ids to what it copies |
| **Automation** | The first layer of the plugin's own instrument keeps its parameters. The vibrato and the tremolo had some, which went with their knobs. That is why the first layer has no `LAYER`. Macros, a fixed set of knobs that are modifiers, give the rest when someone needs them |
| **On the audio thread** | The plugin compiles a changed slot to a `ChipPatch` of fixed size, with positions for ids. A note copies it when it starts, as now |

A state without children is one layer with a tone, two ADSRs and two routes.

**The format version** went up to 5 with the palette, and no release had it before the layers came, so they share it. An older app would play every note with the plugin's own first tone.

**The palette is large enough.** In 915 chips of the corpus, a tune plays 23 pairs of sample and ornament at the median and 99 at most.

## The device

300 px tall, as Track Devices is. The owner has seen a sketch of it and agreed to the concept; the details are open.

- **Left: the layers**, each a box with its oscillators and its Level. One oscillator is chosen.
- **Right: the chosen oscillator.** Its own values, then a lane for each parameter that something moves, a column a frame. Beside a lane is the name of its modifier.
- **A modifier's controls open under its lane**: click its name. An ADSR's four knobs, an LFO's shape and rate, a route's amount and scale are there.
- **+ on a parameter** adds a new ADSR, LFO or Steps, or one the instrument has already. So a simple sound needs no routing, and one ADSR can move two oscillators.
- **Vibrato and tremolo are not things of their own**: they are LFOs routed to pitch and to level.
- **The modifiers are a row of names**, and the one that is clicked opens beside the knobs with its settings and its targets. An earlier draft had no such row, as the lanes were to show the modifiers. But a modifier that moves another one or a knob has no lane, and one with many targets has no one place.
- **The lanes are drawn by playing the instrument** on a test note. ADSRs, LFOs and steps show as the chip gets them.
- **Steps are drawn in their lane** with the pointer. An ADSR's corners are dragged there.
- **Later: Turn into steps**, which writes what a lane shows as Steps.

## What stands in the way

| Found | Where | Means |
| --- | --- | --- |
| A selector added at a note's time comes behind the note | `MidiMessageSequence::addEvent` puts equal times in the order they were added | The sequence is written anew, with the selector in front. The instrument also reads the selectors of a moment before its notes |
| A full frame dropped the newest voice | `NoteFrame::add` | A note of four layers sends up to four voices, so a few notes fill it. Since step 5 it drops the worst |

## Order of work

Refactor first, then change behaviour. Each behaviour step leaves something to play.

1. **Refactoring**: done.
    - A patch is modifiers and routes; a target is named by its owner, `InstrumentPitch` and `LayerLevel`.
    - A voice's name has a `part`, which of its note's voices it is: the instrument is to number its layers' voices. Nothing after it knows of layers.
    - Controllers come before the patch. The instrument takes 70 before JUCE, which read it as pressure. The selector is 103, as JUCE reads 102 as the fine part of that pressure.
2. **The fork restates controller 103** and a channel's other controllers when playback starts inside a note: done. `StartInsideNote.test.cpp` has them before the note on, and a clip's noise from inside its note as from the top. `InstrumentPalette.test.cpp` has it with a slot.
3. **Noise and envelope oscillators** in the one layer: done.
    - On, Pitch, Shape and Restart, and the noise's Period. The controllers say which of them were sent, and replace those alone.
    - Not built, as nothing uses it yet: a Period of the tone and the envelope, which comes with a tracker's steps.
    - The device's pitch envelope and vibrato move the instrument's pitch: the tone and the envelope, a fixed one too, and not the noise. So a kick's fall does not sweep a fixed noise.
4. **Palette and selector**: slots, the clip's instrument, notes in their slot's colour: done. This is step 3 of `midi-editor.md`.
    - `InstrumentPalette` (`src/models/`) has the palette, the note's and the clip's instrument and the selector. An `INSTRUMENT` has the plugin's own properties as they are.
    - `PaletteSounds` makes a changed slot a patch on the message thread, and a note copies it when it starts.
    - The engine rebuilds no graph for a note's colour, so `EndEditedNotes` asks for it, on an undo too.
    - The slot the device shows is in the plugin's state, and no undo step. A note played by hand plays it, and a new note gets it.
    - Without a colour a note plays its clip's instrument, so in a clip that has one no note can play slot 0.
    - Not built: a colour somebody chooses for a slot, and a recorded take that keeps the instrument it was played with.
5. **Layers**: the example above: done.
    - `ChipPatch` has layers, and a route the number of its layer. `PatchPlayer` steps the modifiers once a frame and plays each layer on a voice, whose `part` is the layer's number.
    - Each layer has its oscillators, its Level and two ADSRs, for its level and its pitch. The vibrato and the tremolo were the instrument's, one LFO each, until step 7.
    - `InstrumentLayers` has where they are stored: the first layer's values on the instrument's tree, the others each in a `LAYER`.
    - Of one note the first layer is the best to the mixer. Of two notes the newer goes first with all of its layers.
    - `NoteFrame` holds the fifteen voices the wire carries, and a full one drops the worst.
    - In the device the layers are numbers at its top, and the controls are those of the chosen one. The boxes come with the lanes, in step 6 or 7.
    - A layer's Pan is any, left, centre or right. Controller 10 on the note's channel does not move a layer that has one, so that two layers can keep two sides: it is for the first layer without.
    - Not built: a layer's Priority, and a mark on an oscillator that lost the chip's noise or envelope.
6. **Steps and the frames view**: done.
    - Each layer has a lane of steps for its level, its pitch, the three switches, the pitches of the noise and the envelope, the envelope's shape, and its pan. They are the layer's own: a step is routed to one target, at full amount.
    - `InstrumentSteps` has where they are stored: a `STEPS` child for each lane, in the tree that has the layer's values.
    - `FramesView` plays the shown layer on a test note with the instrument's own `PatchPlayer`, and draws what it gives. The steps are drawn over it by their number, so those after a loop are not where they are played.
    - A layer ends when steps on its level end at 0, whatever its ADSR does.
    - Not built, and left to the import of PT3, which can test it against zxtune: a period offset for the tone and the envelope with its controller, and the volume law. With them behaviour step 3 of `module-import.md` is done.
    - Not built: ornaments of over 64 steps, one loop for several lanes at once, dragging an ADSR's corners, and Turn into steps.
7. **Free routing**: done.
    - An ADSR, an LFO, or the velocity, key, pressure, timbre or mod wheel is added to the instrument and sent to any parameter, a modifier's settings and the pitch envelope's depth included. Another modifier can scale each route.
    - `InstrumentModifiers` has the kinds, the parameters with their units and ranges, and where they are stored. `PatchPlayer` reads the settings in every frame.
    - `ModifierList` and `ModifierEditor` are the device's controls. The fixed vibrato and tremolo are gone, with their knobs and their automation.
    - The mod wheel is that of the note's channel. As MPE it is also channel 1's, whichever is higher.
    - Not built: **+** on a knob and a mark on one that is moved, steps as a modifier with several targets, any controller but the mod wheel, and a route to an envelope's Restart.
8. **LFO shapes and triggers, hold and one-shot**: done.
    - Eight shapes and a **Bipolar** switch are ChipNomad's ten: its `uniTri`, `uniSin`, ramps and exponential shapes have the switch off. A sine and a triangle start at 0 on their way up in both ranges.
    - **Free** is counted from the song's own time, so it is one wave for all notes, and the same on each playback. With another modifier on its rate it is only roughly so: each note goes on from its start at the rate it has.
    - **Random** is worked out from the note's time and key and the cycle's number, not drawn, so a render is what was heard. With **Hold** it is one value for each note, which is why there is no modifier of its own for that.
    - A cycle of a whole number of frames stays that long, so an LFO at a fraction of 50 Hz can stand for a tracker's.
    - Hold and one-shot are in the layer's two envelopes and in an added ADSR. A one-shot note whose key is up still gives way to held ones on the chip.
    - Not built: a shape, a trigger, **Bipolar** and **One-Shot** as targets, a rate in beats, and a phase to start from.
9. **Mono, Legato, glide**: done.
    - The mode and the glide are in the patch, and `VoiceManager` reads them: one voice for each instrument that is not Poly, and the keys that are held of it. A player still has one note.
    - A slurred voice stays the same one on the note wire, so it keeps its chip channel and its phase: `NoteVoice::was` tells the encoder which it was. The mixer then counts it as old as its first note.
    - It has the new note's velocity, bend, pressure and channel. Its modifiers, its steps and the chip's envelope run on. An amp envelope at a sustain of 0 stays silent; a voice that has ended, by One-Shot or by steps on the level, leaves nothing to slur, and the note starts anew.
    - Of keys struck at one time the highest is the newest, as among the voices.
    - In Mono a key that was covered stays silent when the one over it goes up, as a tracker's channel has it.
    - Not built: a slur of over 48 semitones from the first note, which the wire's wheel does not reach, the glide as a target of modifiers, and a slur between two slots.

The import of PT3 follows step 6. ChipNomad's follows step 9, for its notes without an instrument.

## Open questions

- **A layer's priority.** Every layer has its note's priority unless it is set, so the example takes three channels from older notes. The other choice is that added layers give way by themselves.
- **An envelope locked to its tone.** ChipNomad can take the envelope's period from the tone's by a ratio, so the two never drift. Two pitches an interval apart are each rounded, and beat slowly. A ratio in place of Pitch would need the mixer to know the pair.
- **A knob turned while a note sounds** is heard at the next note, as today. A long pad may want it at once.
- **The clip's instrument and an explicit 0.** In a clip with an instrument, no note can ask for the plugin's own.
- **The library** of instruments that projects share: `midi-editor.md` has it as a design of its own.
