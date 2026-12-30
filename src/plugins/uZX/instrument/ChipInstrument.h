#pragma once

#include <JuceHeader.h>
#include <algorithm>
#include <atomic>
#include <memory>

#include "ChipInstrumentVoice.h"
#include "InstrumentModifiers.h"
#include "PaletteSounds.h"
#include "../midi_effects/MPEInstrumentFx.h"
#include "../../../controllers/Parameters.h"

namespace MoTool::uZX {

using VoiceMode = Util::EnumChoice<VoiceModeEnum>;
using LayerPan = Util::EnumChoice<LayerPanEnum>;

}  // namespace MoTool::uZX

namespace juce {

template <>
struct VariantConverter<MoTool::uZX::VoiceMode> : public MoTool::Util::EnumVariantConverter<MoTool::uZX::VoiceMode>
{
};
template <>
struct VariantConverter<MoTool::uZX::LayerPan> : public MoTool::Util::EnumVariantConverter<MoTool::uZX::LayerPan>
{
};

}  // namespace juce

namespace MoTool::uZX {

namespace IDs {
    #define DECLARE_ID(name)  inline const Identifier name(#name);
    DECLARE_ID(voiceMode)
    DECLARE_ID(glide)
    DECLARE_ID(toneOn)
    DECLARE_ID(tonePitch)
    DECLARE_ID(toneDetune)
    DECLARE_ID(noiseOn)
    DECLARE_ID(noisePitch)
    DECLARE_ID(noisePeriod)
    DECLARE_ID(envelopeOn)
    DECLARE_ID(envelopePitch)
    DECLARE_ID(envelopeDetune)
    DECLARE_ID(envelopeShape)
    DECLARE_ID(envelopeRestart)
    DECLARE_ID(ampAttack)
    DECLARE_ID(ampHold)
    DECLARE_ID(ampDecay)
    DECLARE_ID(ampSustain)
    DECLARE_ID(ampRelease)
    DECLARE_ID(ampOneShot)
    DECLARE_ID(ampVelocity)
    DECLARE_ID(ampLevel)
    DECLARE_ID(pitchAttack)
    DECLARE_ID(pitchHold)
    DECLARE_ID(pitchDecay)
    DECLARE_ID(pitchSustain)
    DECLARE_ID(pitchRelease)
    DECLARE_ID(pitchOneShot)
    DECLARE_ID(pitchDepth)
    DECLARE_ID(pan)
    DECLARE_ID(mpe)
    DECLARE_ID(shownInstrument)
    DECLARE_ID(framesShown)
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
    /** With the palette's instruments, when it is given them, beside its own. */
    ChipInstrumentFx(const ValueTree& vt, UndoManager* um = nullptr, const PaletteSounds* palette = nullptr);
    ~ChipInstrumentFx() override;

    static void copyStoredValue(auto& value, ValueTree& tree) {
        tree.setProperty(value.definition.propertyID, value.getPropertyAsValue().getValue(), nullptr);
    }

    /** The values each layer of an instrument has. */
    struct LayerValues
    {
        //==============================================================================
        /**
         * TODO: Parameters to implement
         */
        // amp steps, etc
        // snap to envelope period
        // unison voices

        // As they start, a tone that plays the notes as they are: what a project saved before them has
        ParameterValue<bool>  toneOn            {{"toneOn",            IDs::toneOn,            "On",     "Tone On/Off", true}};
        // An oscillator's pitch is two parameters, added up: whole semitones, and cents
        ParameterValue<int>   tonePitch         {{"tonePitch",         IDs::tonePitch,         "Pitch",  "Tone Pitch",  0, {-48, 48}, "st"}};
        ParameterValue<int>   toneDetune        {{"toneDetune",        IDs::toneDetune,        "Detune", "Tone Detune", 0, {-100, 100}, "ct"}};
        ParameterValue<bool>  noiseOn           {{"noiseOn",           IDs::noiseOn,           "On",     "Noise On/Off", false}};
        // From the lowest noise up: the chip has five octaves of it
        ParameterValue<float> noisePitch        {{"noisePitch",        IDs::noisePitch,        "Pitch",  "Noise Pitch", NoteTimbre{}.noisePitch, {0.0f, 60.0f}, "st"}};
        // Added to the pitch's period, for sounds made in the chip's steps, as a tracker's are
        ParameterValue<int>   noisePeriod       {{"noisePeriod",       IDs::noisePeriod,       "Period", "Noise Period", 0, {-31, 31}}};
        ParameterValue<bool>  envelopeOn        {{"envelopeOn",        IDs::envelopeOn,        "On",     "Envelope On/Off", false}};
        ParameterValue<int>   envelopePitch     {{"envelopePitch",     IDs::envelopePitch,     "Pitch",  "Envelope Pitch", 0, {-48, 48}, "st"}};
        ParameterValue<int>   envelopeDetune    {{"envelopeDetune",    IDs::envelopeDetune,    "Detune", "Envelope Detune", 0, {-100, 100}, "ct"}};
        ParameterValue<EnvelopeShape> envelopeShape {{"envelopeShape", IDs::envelopeShape,     "Shape",  "Envelope Shape", EnvelopeShape::Triangle,
                                                      EnvelopeShape::getLongLabels()}};
        ParameterValue<bool>  envelopeRestart   {{"envelopeRestart",   IDs::envelopeRestart,   "Restart", "Envelope Restart on Note", true}};

        ParameterValue<float> ampAttack    {{"ampAttack",   IDs::ampAttack,   "A", "Amp Attack Time",   0.0f,   {0.0f, 6.0f, 0.02f, 0.5f}, "s"}};
        ParameterValue<float> ampHold      {{"ampHold",     IDs::ampHold,     "H", "Amp Hold Time",     0.0f,   {0.0f, 6.0f, 0.02f, 0.5f}, "s"}};
        ParameterValue<float> ampDecay     {{"ampDecay",    IDs::ampDecay,    "D", "Amp Decay Time",    0.0f,   {0.0f, 6.0f, 0.02f, 0.5f}, "s"}};
        ParameterValue<float> ampSustain   {{"ampSustain",  IDs::ampSustain,  "S", "Amp Sustain Level", 100.0f, {0.0f, 100.0f}, "%"}};
        ParameterValue<float> ampRelease   {{"ampRelease",  IDs::ampRelease,  "R", "Amp Release Time",  0.0f,   {0.0f, 6.0f, 0.02f, 0.5f}, "s"}};
        ParameterValue<bool>  ampOneShot   {{"ampOneShot",  IDs::ampOneShot,  "One-Shot", "Amp One-Shot", false}};
     // ParameterValue<float> ampVelocity  {{"ampVelocity", IDs::ampVelocity, "V", "Amp Velocity Sensitivity", 100.0f, {0.0f, 100.0f}, "%"}};
        ParameterValue<float> ampLevel     {{"ampLevel",    IDs::ampLevel,    "Level", "Amp Level",      100.0f, {0.0f, 100.0f}, "%"}};
        ParameterValue<float> pitchAttack  {{"pitchAttack", IDs::pitchAttack, "A", "Pitch Attack Time",  0.0f,  {0.0f, 6.0f, 0.02f, 0.5f}, "s"}};
        ParameterValue<float> pitchHold    {{"pitchHold",   IDs::pitchHold,   "H", "Pitch Hold Time",    0.0f,  {0.0f, 6.0f, 0.02f, 0.5f}, "s"}};
        ParameterValue<float> pitchDecay   {{"pitchDecay",  IDs::pitchDecay,  "D", "Pitch Decay Time",   0.0f,  {0.0f, 6.0f, 0.02f, 0.5f}, "s"}};
        ParameterValue<float> pitchSustain {{"pitchSustain",IDs::pitchSustain,"S", "Pitch Sustain Level",0.0f,  {0.0f, 100.0f}, "%"}};
        ParameterValue<float> pitchRelease {{"pitchRelease",IDs::pitchRelease,"R", "Pitch Release Time", 0.0f,  {0.0f, 6.0f, 0.02f, 0.5f}, "s"}};
        ParameterValue<bool>  pitchOneShot {{"pitchOneShot",IDs::pitchOneShot,"One-Shot", "Pitch One-Shot", false}};
        ParameterValue<float> pitchDepth   {{"pitchDepth",  IDs::pitchDepth,  "Depth", "Pitch Depth",    0.0f,  {-48.0f, 48.0f}, "st"}};
        ParameterValue<LayerPan> pan       {{"pan",         IDs::pan,         "Pan", "Chip channel of the layer", LayerPan::Any,
                                             LayerPan::getLabels()}};

        /** Adds the layer to a patch, with the envelopes of its level and its pitch, from the values as they are.
            Returns where the patch has them. */
        InstrumentModifiers::LayerParts addTo(ChipPatch& patch) const {
            const auto inSemitones = [](const ParameterValue<int>& pitch, const ParameterValue<int>& detune) {
                return static_cast<float>(pitch.getLiveValue()) + static_cast<float>(detune.getLiveValue()) / 100.0f;
            };
            const auto layer = patch.addLayer({
                .tone = {.on = toneOn.getLiveValue(),
                         .pitch = inSemitones(tonePitch, toneDetune)},
                .noise = {.on = noiseOn.getLiveValue(),
                          .pitch = noisePitch.getLiveValue(),
                          .period = noisePeriod.getLiveValue()},
                .envelope = {.on = envelopeOn.getLiveValue(),
                             .pitch = inSemitones(envelopePitch, envelopeDetune),
                             .shape = envelopeShape.getLiveValue(),
                             .restart = envelopeRestart.getLiveValue()},
                .level = ampLevel.getLiveValue() / 100.0f,
                .pan = pan.getLiveValue()});
            const auto amp = patch.addModifier(Adsr {ampAttack.getLiveValue(), ampDecay.getLiveValue(),
                                                     ampSustain.getLiveValue() / 100.0f, ampRelease.getLiveValue(),
                                                     ampHold.getLiveValue(), ampOneShot.getLiveValue()});
            const auto pitchEnvelope = patch.addModifier(Adsr {pitchAttack.getLiveValue(), pitchDecay.getLiveValue(),
                                                               pitchSustain.getLiveValue() / 100.0f, pitchRelease.getLiveValue(),
                                                               pitchHold.getLiveValue(), pitchOneShot.getLiveValue()});
            patch.addRoute({.source = amp, .target = PatchTarget::LayerLevel, .owner = layer});
            patch.addRoute({.source = pitchEnvelope, .target = PatchTarget::LayerPitch, .amount = pitchDepth.getLiveValue(),
                            .owner = layer});
            return {layer, amp, pitchEnvelope, static_cast<std::uint8_t>(patch.numRoutes - 1)};
        }

        /** Writes the values, as they are stored, to a tree. */
        void copyTo(ValueTree& tree) {
            visit([&](auto& value) { copyStoredValue(value, tree); });
        }

        template<typename Visitor>
        void visit(Visitor&& visitor) {
            visitor(toneOn);
            visitor(tonePitch);
            visitor(toneDetune);
            visitor(noiseOn);
            visitor(noisePitch);
            visitor(noisePeriod);
            visitor(envelopeOn);
            visitor(envelopePitch);
            visitor(envelopeDetune);
            visitor(envelopeShape);
            visitor(envelopeRestart);
            visitor(ampAttack);
            visitor(ampHold);
            visitor(ampDecay);
            visitor(ampSustain);
            visitor(ampRelease);
            visitor(ampOneShot);
            // visitor(ampVelocity);
            visitor(ampLevel);
            visitor(pitchAttack);
            visitor(pitchHold);
            visitor(pitchDecay);
            visitor(pitchSustain);
            visitor(pitchRelease);
            visitor(pitchOneShot);
            visitor(pitchDepth);
            visitor(pan);
        }
    };

    /** The values of a layer after an instrument's first, in its tree (InstrumentLayers). */
    class LayerParameters : public ParamsBase<LayerParameters>, public LayerValues {};

    /** The values on an instrument's own tree: those of the whole instrument and of its first layer. For the plugin's
        own instrument the tree is its state, where they are automated. */
    class OscParameters : public ParamsBase<OscParameters>, public LayerValues {
    public:
        OscParameters() = default;

        ParameterValue<VoiceMode> voiceMode {{"voiceMode", IDs::voiceMode, "Voices", "Voice Mode", VoiceMode::Poly,
                                              VoiceMode::getLabels()}};
        ParameterValue<float> glide {{"glide", IDs::glide, "Glide", "Glide Time", 0.0f, {0.0f, 2.0f, 0.02f, 0.5f}, "s"}};

        template<typename Visitor>
        void visit(Visitor&& visitor) {
            visitor(voiceMode);
            visitor(glide);
            LayerValues::visit(visitor);
        }

        /** The values as they are stored, and nothing else of the tree: an instrument of one layer for the palette. */
        ValueTree copyValues() {
            ValueTree values("VALUES");
            visit([&](auto& value) { copyStoredValue(value, values); });
            return values;
        }

        /** What a note that starts now plays: the instrument as it was compiled from its tree
            (InstrumentLayers::compile), with these values, as they are now, in place of the stored ones. */
        ChipPatch patch(ChipPatch result) const {
            ChipPatch first;
            addTo(first);  // which is what the compiled patch begins with
            result.voiceMode = voiceMode.getLiveValue();
            result.glide = glide.getLiveValue();
            result.layers[0] = first.layers[0];
            std::copy_n(first.modifiers.begin(), first.numModifiers, result.modifiers.begin());
            std::copy_n(first.routes.begin(), first.numRoutes, result.routes.begin());
            return result;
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
                                   "Read MIDI as MPE: a pitch bend for each note",
                                   true}};

        template<typename Visitor>
        void visit(Visitor&& visitor) {
            visitor(mpe);
        }
    };

    /** What a note that starts now on a MIDI channel plays: the slot selected on the channel, and where none
        was, as for a note played by hand, the one that is shown. Its own instrument for a slot that is empty. */
    InstrumentSound soundFor(int channel) const;

    /** The palette's slot whose instrument the device shows, kept in the state. No undo step. */
    int getShownSlot() const { return state[IDs::shownInstrument]; }
    void showSlot(int slot) { state.setProperty(IDs::shownInstrument, slot, nullptr); }

    /** The instrument of its own, with its layers and nothing else of the state, for the palette. */
    ValueTree copyInstrument();

    void restoreStateFromValueTree(const ValueTree& v);

public:
    ValueTree state;
    UndoManager* undoManager = nullptr;
    OscParameters oscParams;
    StaticParams staticParams;

private:
    void valueTreePropertyChanged(ValueTree&, const Identifier&) override;
    void valueTreeChildAdded(ValueTree& parent, ValueTree& child) override;
    void valueTreeChildRemoved(ValueTree& parent, ValueTree& child, int) override;
    void compileLayers();

    const PaletteSounds* palette_ = nullptr;
    std::atomic<int> shownSlot_ {0};  // the state's, for the audio thread
    mutable SpinLock layersLock_;  // held for a copy
    ChipPatch layers_;  // of its own instrument, compiled on the message thread for the audio thread

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChipInstrumentFx)
};

}  // namespace MoTool::uZX