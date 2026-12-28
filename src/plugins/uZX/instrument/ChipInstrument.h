#pragma once

#include <JuceHeader.h>
#include <memory>

#include "ChipInstrumentVoice.h"
#include "../midi_effects/MPEInstrumentFx.h"
#include "../../../controllers/Parameters.h"

namespace MoTool::uZX {

namespace IDs {
    #define DECLARE_ID(name)  inline const Identifier name(#name);
    DECLARE_ID(ampAttack)
    DECLARE_ID(ampDecay)
    DECLARE_ID(ampSustain)
    DECLARE_ID(ampRelease)
    DECLARE_ID(ampVelocity)
    DECLARE_ID(ampLevel)
    DECLARE_ID(pitchAttack)
    DECLARE_ID(pitchDecay)
    DECLARE_ID(pitchSustain)
    DECLARE_ID(pitchRelease)
    DECLARE_ID(pitchDepth)
    DECLARE_ID(vibratoRate)
    DECLARE_ID(vibratoDepth)
    DECLARE_ID(vibratoDelay)
    DECLARE_ID(tremoloRate)
    DECLARE_ID(tremoloDepth)
    DECLARE_ID(mpe)
    #undef DECLARE_ID
}

//==============================================================================
/**
    Represents a chiptune-style instrument that uses MPE.
    Used by ChipInstrumentPlugin
*/
class ChipInstrumentFx : public MPEInstrumentFx<ChipInstrumentVoice<ChipInstrumentFx>, ChipInstrumentFx>,
                         public ValueTree::Listener
{
public:
    ChipInstrumentFx(const ValueTree& vt, UndoManager* um = nullptr);
    ~ChipInstrumentFx() override;

    class OscParameters : public ParamsBase<OscParameters> {
    public:
        OscParameters(ChipInstrumentFx& inst, int oscNum);

        //==============================================================================
        /**
         * TODO: Parameters to implement
         * - shape (square, saw, triangle, noise)
         */
        // shape (square, saw, triangle, noise)
        // [x] amp adsr
        // [x] amp lfo: tremolo
        // amp steps, etc
        // amp level
        // pan, adsr, lfo, steps
        // coarse and fine tune
        // snap to envelope period
        // [x] pitch envelope
        // [x] pitch lfo: vibrato
        // AY env shape, retrigger
        // unison voices, detune

        ParameterValue<float> ampAttack    {{"ampAttack",   IDs::ampAttack,   "A", "Amp Attack Time",   0.0f,   {0.0f, 6.0f, 0.02f, 0.5f}, "s"}};
        ParameterValue<float> ampDecay     {{"ampDecay",    IDs::ampDecay,    "D", "Amp Decay Time",    0.0f,   {0.0f, 6.0f, 0.02f, 0.5f}, "s"}};
        ParameterValue<float> ampSustain   {{"ampSustain",  IDs::ampSustain,  "S", "Amp Sustain Level", 100.0f, {0.0f, 100.0f}, "%"}};
        ParameterValue<float> ampRelease   {{"ampRelease",  IDs::ampRelease,  "R", "Amp Release Time",  0.0f,   {0.0f, 6.0f, 0.02f, 0.5f}, "s"}};
     // ParameterValue<float> ampVelocity  {{"ampVelocity", IDs::ampVelocity, "V", "Amp Velocity Sensitivity", 100.0f, {0.0f, 100.0f}, "%"}};
        ParameterValue<float> ampLevel     {{"ampLevel",    IDs::ampLevel,    "Level", "Amp Level",      100.0f, {0.0f, 100.0f}, "%"}};
        ParameterValue<float> pitchAttack  {{"pitchAttack", IDs::pitchAttack, "A", "Pitch Attack Time",  0.0f,  {0.0f, 6.0f, 0.02f, 0.5f}, "s"}};
        ParameterValue<float> pitchDecay   {{"pitchDecay",  IDs::pitchDecay,  "D", "Pitch Decay Time",   0.0f,  {0.0f, 6.0f, 0.02f, 0.5f}, "s"}};
        ParameterValue<float> pitchSustain {{"pitchSustain",IDs::pitchSustain,"S", "Pitch Sustain Level",0.0f,  {0.0f, 100.0f}, "%"}};
        ParameterValue<float> pitchRelease {{"pitchRelease",IDs::pitchRelease,"R", "Pitch Release Time", 0.0f,  {0.0f, 6.0f, 0.02f, 0.5f}, "s"}};
        ParameterValue<float> pitchDepth   {{"pitchDepth",  IDs::pitchDepth,  "Depth", "Pitch Depth",    0.0f,  {-48.0f, 48.0f}, "st"}};
        // A depth of zero is no vibrato and no tremolo, which is what a project saved before them has
        ParameterValue<float> vibratoRate  {{"vibratoRate", IDs::vibratoRate, "Rate",  "Vibrato Rate",   6.0f,  {0.1f, 20.0f, 0.1f, 0.5f}, "Hz"}};
        ParameterValue<float> vibratoDepth {{"vibratoDepth",IDs::vibratoDepth,"Depth", "Vibrato Depth",  0.0f,  {0.0f, 12.0f, 0.01f, 0.5f}, "st"}};
        ParameterValue<float> vibratoDelay {{"vibratoDelay",IDs::vibratoDelay,"Delay", "Vibrato Delay",  0.0f,  {0.0f, 2.0f, 0.02f}, "s"}};
        ParameterValue<float> tremoloRate  {{"tremoloRate", IDs::tremoloRate, "Rate",  "Tremolo Rate",   4.0f,  {0.1f, 20.0f, 0.1f, 0.5f}, "Hz"}};
        ParameterValue<float> tremoloDepth {{"tremoloDepth",IDs::tremoloDepth,"Depth", "Tremolo Depth",  0.0f,  {0.0f, 100.0f}, "%"}};

        /** The instrument's own patch, from the parameters as they are now. */
        ChipPatch patch() const {
            ChipPatch result;
            const auto amp = result.addModifier(Adsr {ampAttack.getLiveValue(), ampDecay.getLiveValue(),
                                                      ampSustain.getLiveValue() / 100.0f, ampRelease.getLiveValue()});
            const auto pitch = result.addModifier(Adsr {pitchAttack.getLiveValue(), pitchDecay.getLiveValue(),
                                                        pitchSustain.getLiveValue() / 100.0f,
                                                        pitchRelease.getLiveValue()});
            const auto vibrato = result.addModifier(Lfo {.rate = vibratoRate.getLiveValue(),
                                                         .delay = vibratoDelay.getLiveValue()});
            const auto tremolo = result.addModifier(Lfo {.rate = tremoloRate.getLiveValue()});

            result.addRoute({.source = amp, .target = PatchTarget::LayerLevel});
            result.addRoute({.source = pitch, .target = PatchTarget::TonePitch, .amount = pitchDepth.getLiveValue()});
            result.addRoute({.source = vibrato, .target = PatchTarget::TonePitch,
                             .amount = vibratoDepth.getLiveValue()});
            result.addRoute({.source = tremolo, .target = PatchTarget::LayerLevel,
                             .amount = tremoloDepth.getLiveValue() / 100.0f});
            return result;
        }

        template<typename Visitor>
        void visit(Visitor&& visitor) {
            visitor(ampAttack);
            visitor(ampDecay);
            visitor(ampSustain);
            visitor(ampRelease);
            // visitor(ampVelocity);
            visitor(ampLevel);
            visitor(pitchAttack);
            visitor(pitchDecay);
            visitor(pitchSustain);
            visitor(pitchRelease);
            visitor(pitchDepth);
            visitor(vibratoRate);
            visitor(vibratoDepth);
            visitor(vibratoDelay);
            visitor(tremoloRate);
            visitor(tremoloDepth);
        }

    private:
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OscParameters)
    };

    /** What the instrument keeps in its state and has no automation for. */
    class StaticParams : public ParamsBase<StaticParams>
    {
    public:
        /** Whether the channels of the MIDI it is played are read as MPE, or each as an ordinary channel: see
            PerformanceBends. A state without it, as of a project saved before it, reads as MPE. A write is an
            undo step where the state has an undo manager, and ends the notes that sound. Its label and its
            description are the MPE button's text and tooltip in the device's title bar (ChipInstrumentUI). */
        ParameterValue<bool> mpe {{"mpe", IDs::mpe, "MPE",
                                   "Read MIDI as MPE: a note each on channels 2 to 16, with its own pitch bend. "
                                   "Off: every channel is an ordinary one",
                                   true}};

        template<typename Visitor>
        void visit(Visitor&& visitor) {
            visitor(mpe);
        }
    };

    // void updateParams();
    void restoreStateFromValueTree(const ValueTree& v);

public:
    ValueTree state;
    UndoManager* undoManager = nullptr;
    OscParameters oscParams;
    StaticParams staticParams;

    // TODO multi-oscillator support
    // OwnedArray<OscParameters> oscParams; // Parameter sets for all four oscillators, indexed 0-3

private:
    void valueTreePropertyChanged(ValueTree&, const Identifier&) override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChipInstrumentFx)
};

}  // namespace MoTool::uZX