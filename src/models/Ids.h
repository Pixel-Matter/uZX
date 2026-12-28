#pragma once

#include <JuceHeader.h>

namespace MoTool {

/*
    VolumeA,
    VolumeB,
    VolumeC,
    TonePitchA,
    TonePitchB,
    TonePitchC,
    ToneIsOnA,
    ToneIsOnB,
    ToneIsOnC,
    NoiseIsOnA,
    NoiseIsOnB,
    NoiseIsOnC,
    EnvelopeIsOnA,
    EnvelopeIsOnB,
    EnvelopeIsOnC,
    RetriggerA,
    RetriggerB,
    RetriggerC,
    NoisePitch,
    EnvelopePitch,
    EnvelopeShape,
*/

namespace IDs {
    #define DECLARE_ID(name)  const juce::Identifier name(#name);

    DECLARE_ID(PSGTRACK)
    DECLARE_ID(PSGCLIP)
    DECLARE_ID(PSG)
    DECLARE_ID(frameRate)  // PSG list machine frame rate (Hz), anchors frame indices
    DECLARE_ID(framesPerBeat) // PSG frames per beat at the current project tempo
    DECLARE_ID(FRAME)
    DECLARE_ID(i)          // integer machine-frame index — the canonical frame timestamp
    DECLARE_ID(va)
    DECLARE_ID(vb)
    DECLARE_ID(vc)
    DECLARE_ID(pa)
    DECLARE_ID(pb)
    DECLARE_ID(pc)
    DECLARE_ID(ta)
    DECLARE_ID(tb)
    DECLARE_ID(tc)
    DECLARE_ID(na)
    DECLARE_ID(nb)
    DECLARE_ID(nc)
    DECLARE_ID(ea)
    DECLARE_ID(eb)
    DECLARE_ID(ec)
    DECLARE_ID(ra)
    DECLARE_ID(rb)
    DECLARE_ID(rc)
    DECLARE_ID(re)
    DECLARE_ID(n)
    DECLARE_ID(e)
    DECLARE_ID(s)
    DECLARE_ID(paintMode)       // a track's VIEWSTATE: its PSG clips show notes (0, absent) or registers (1)
    DECLARE_ID(clipTuningTable) // user-chosen BuiltinTuningType name for a PSG clip; absent = detected
    DECLARE_ID(clipTuningA4)    // user-chosen fitted tuning's A4 (Hz at clipTuningClock) for a PSG clip
    DECLARE_ID(clipTuningClock) // chip clock (Hz) of clipTuningA4; absent = the ZX clock
    DECLARE_ID(clipTuningSystem) // TuningSystemType name of clipTuningA4; absent = equal temperament
    DECLARE_ID(clipTuningTonic) // just-intonation tonic (0 = C .. 11 = B) of clipTuningA4; absent = C
    DECLARE_ID(clipKeyTonic)    // user-chosen key tonic (0 = C .. 11 = B) for a PSG clip; absent = detected
    DECLARE_ID(clipKeyScale)    // user-chosen key scale for a PSG clip, a Scale::ScaleType's name; absent = clipKeyMinor's
    DECLARE_ID(clipKeyMinor)    // before clipKeyScale: true = minor, else major. Read, never written
    DECLARE_ID(psgLeadIn)       // empty frames before a PSG clip's first frame, inside the clip; absent = none
    DECLARE_ID(psgTune)         // id shared by PSG clips imported as one tune (Turbo Sound chips); absent = alone
    DECLARE_ID(TIMERS)          // a PSG clip's timers (ClipTimers): the bank, and a TIMER for each command
    DECLARE_ID(TIMER)
    DECLARE_ID(bank)            // TIMERS: the bank's bytes, a TAYM
    DECLARE_ID(chip)            // TIMERS: the chip in the bank whose timers these are
    DECLARE_ID(timer)           // TIMER: the chip's timer the command is for; its frame is `i`
    DECLARE_ID(cmd)             // TIMER: TAYM's command: 1 start, 2 modulate, 3 stop
    DECLARE_ID(base)            // TIMER: base timer value
    DECLARE_ID(lane)            // TIMER: timer lane index; -1 none, -2 unchanged. STEPS: which parameter they move
    DECLARE_ID(first)           // TIMER: first action
    DECLARE_ID(count)           // TIMER: number of actions
    DECLARE_ID(PALETTE)         // the project's instruments (InstrumentPalette), an INSTRUMENT each
    DECLARE_ID(INSTRUMENT)
    DECLARE_ID(LAYER)           // in an INSTRUMENT, or in the plugin's state: a layer after the first
    DECLARE_ID(STEPS)           // in either, or in a LAYER: the steps of a layer's lane (uZX::InstrumentSteps)
    DECLARE_ID(values)          // STEPS: whole numbers with spaces between
    DECLARE_ID(loopStart)       // STEPS: the first step that repeats
    DECLARE_ID(loopEnd)         // STEPS: the step after the last that repeats; no loop where they are equal
    DECLARE_ID(framesPerStep)
    DECLARE_ID(addUp)           // STEPS: each is added to the sum of those before it
    DECLARE_ID(MODIFIER)        // in an INSTRUMENT, or in the plugin's state (uZX::InstrumentModifiers)
    DECLARE_ID(number)          // MODIFIER: what its routes name it by. Not "id", which the engine gives anew in a copy
    DECLARE_ID(kind)            // MODIFIER: a uZX::ModifierKind's id
    DECLARE_ID(ROUTE)           // in what has the parameter it leads to: either, a LAYER or a MODIFIER
    DECLARE_ID(modifier)        // ROUTE: the number of the modifier it is from
    DECLARE_ID(target)          // ROUTE: a uZX::RouteTarget's id
    DECLARE_ID(amount)          // ROUTE: in the target's unit
    DECLARE_ID(scaledBy)        // ROUTE: the number of a modifier; absent = none
    DECLARE_ID(slot)            // INSTRUMENT: its number, 1 to 127, which a note has as its colour
    DECLARE_ID(instrument)      // a MIDI clip's slot, for its notes without a colour; absent = 0, the plugin's own
    DECLARE_ID(projectFps)
    DECLARE_ID(timecodeDisplayMode) // TimecodeDisplayMode of the timeline ruler/grid
    DECLARE_ID(gridSubdivision) // space-separated frame counts per subdivision group within a beat
    DECLARE_ID(projectTuningTable) // the project's BuiltinTuningType name (ProjectTuning); absent = equal temperament
    DECLARE_ID(projectTuningA4)    // A4 (Hz) of the project's tuning when it is a computed one; absent = 440
    DECLARE_ID(projectKeyTonic)    // the project's key tonic (0 = C .. 11 = B), a just intonation's too; absent = C major
    DECLARE_ID(projectKeyScale)    // the project's key scale, a Scale::ScaleType's name; absent = projectKeyMinor's
    DECLARE_ID(projectKeyMinor)    // before projectKeyScale: true = minor, else major. Read, never written

    #undef DECLARE_ID
}  // namespace IDs



}  // namespace MoTool
