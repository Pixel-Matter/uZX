#pragma once

#include <JuceHeader.h>

#include <array>
#include <variant>
#include <vector>

#include "../../../chip/ChipPatch.h"
#include "../../../controllers/ParamEndpoint.h"
#include "../../../controllers/Parameters.h"
#include "../../../util/enumchoice.h"

namespace MoTool::uZX {

namespace IDs {
#define DECLARE_ID(name) inline const Identifier name(#name);
DECLARE_ID(attack)
DECLARE_ID(hold)
DECLARE_ID(decay)
DECLARE_ID(sustain)
DECLARE_ID(release)
DECLARE_ID(oneShot)
DECLARE_ID(rate)
DECLARE_ID(delay)
DECLARE_ID(shape)
DECLARE_ID(trigger)
DECLARE_ID(bipolar)
#undef DECLARE_ID
}  // namespace IDs

using LfoShape = Util::EnumChoice<LfoShapeEnum>;
using LfoTrigger = Util::EnumChoice<LfoTriggerEnum>;

}  // namespace MoTool::uZX

namespace juce {

template <>
struct VariantConverter<MoTool::uZX::LfoShape> : public MoTool::Util::EnumVariantConverter<MoTool::uZX::LfoShape>
{
};
template <>
struct VariantConverter<MoTool::uZX::LfoTrigger> : public MoTool::Util::EnumVariantConverter<MoTool::uZX::LfoTrigger>
{
};

}  // namespace juce

namespace MoTool::uZX {

//==============================================================================
/** The values of an ADSR that is added to an instrument, in its MODIFIER. */
struct AdsrValues : ParamsBase<AdsrValues>
{
    ParameterValue<float> attack{{"attack", IDs::attack, "A", "Attack Time", 0.0f, {0.0f, 6.0f, 0.02f, 0.5f}, "s"}};
    ParameterValue<float> hold{{"hold", IDs::hold, "H", "Hold Time", 0.0f, {0.0f, 6.0f, 0.02f, 0.5f}, "s"}};
    ParameterValue<float> decay{{"decay", IDs::decay, "D", "Decay Time", 0.5f, {0.0f, 6.0f, 0.02f, 0.5f}, "s"}};
    ParameterValue<float> sustain{{"sustain", IDs::sustain, "S", "Sustain Level", 0.0f, {0.0f, 100.0f}, "%"}};
    ParameterValue<float> release{{"release", IDs::release, "R", "Release Time", 0.0f, {0.0f, 6.0f, 0.02f, 0.5f}, "s"}};
    ParameterValue<bool> oneShot{
        {"oneShot", IDs::oneShot, "One-Shot", "Play the envelope to its end, however long the key is held", false}};

    template <typename Visitor>
    void visit(Visitor&& visitor) {
        visitor(attack);
        visitor(hold);
        visitor(decay);
        visitor(sustain);
        visitor(release);
        visitor(oneShot);
    }
};

/** The values of an LFO. */
struct LfoValues : ParamsBase<LfoValues>
{
    ParameterValue<float> rate{{"rate", IDs::rate, "Rate", "Rate", 6.0f, {0.1f, 50.0f, 0.1f, 0.5f}, "Hz"}};
    ParameterValue<float> delay{{"delay", IDs::delay, "Delay", "Delay", 0.0f, {0.0f, 2.0f, 0.02f}, "s"}};
    ParameterValue<LfoShape> shape{
        {"shape", IDs::shape, "Shape", "The wave in one cycle", LfoShape::Sine, LfoShape::getLabels()}};
    ParameterValue<LfoTrigger> trigger{
        {"trigger",
         IDs::trigger,
         "Trigger",
         "Note: each note starts the wave. Free: it runs on from note to note. Once: one cycle, then nothing. Hold: "
         "one cycle, then its last value",
         LfoTrigger::Note,
         LfoTrigger::getLabels()}};
    ParameterValue<bool> bipolar{{"bipolar",
                                  IDs::bipolar,
                                  "Bipolar",
                                  "The wave goes below 0 too, from -1 to 1. Unlit, it goes from 0 to 1",
                                  true}};

    template <typename Visitor>
    void visit(Visitor&& visitor) {
        visitor(rate);
        visitor(delay);
        visitor(shape);
        visitor(trigger);
        visitor(bipolar);
    }
};

/** A kind of modifier an instrument can be given: an ADSR, an LFO, or something of how the note is played, which has
    no settings, so an instrument needs no more than one of each. */
struct ModifierKind
{
    const char* id;          ///< in the project's file
    const char* name;        ///< on screen
    const char* about;       ///< on screen, of one without settings: what it is and between which values, in UTF-8
    PatchModifier modifier;  ///< what it is to the player, without its settings
    float min = 0.0f, max = 1.0f;  ///< of its value

    template <typename Type>
    bool is() const noexcept {
        return std::holds_alternative<Type>(modifier);
    }
};

inline constexpr std::array<ModifierKind, 7> modifierKinds{{
    {"adsr", "ADSR", "", Adsr{}},
    {"lfo", "LFO", "", Lfo{}, -1.0f},
    {"velocity", "Velocity", "How hard the note is struck, 0 to 1", PlayedValue::Velocity},
    {"key", "Key", "The octaves from C4 to the note's key, below it less than 0", PlayedValue::Key, -5.0f, 5.6f},
    {"pressure", "Pressure", "How hard the key is held down, 0 to 1", PlayedValue::Pressure},
    {"timbre", "Timbre", "Controller 74 of the note, −1 to 1", PlayedValue::Timbre, -1.0f},
    {"modWheel", "Mod Wheel", "Controller 1 of the note's channel, 0 to 1", PlayedValue::ModWheel},
}};

/** What has a parameter. A route is a child of the tree that has the parameter's own value, so it goes where that
    goes: the instrument's, a layer's, for its two envelopes too, or a modifier's. */
enum class RouteOwner
{
    Instrument,
    Layer,
    LayerAmp,
    LayerPitchEnvelope,
    LayerPitchDepth,
    AdsrModifier,
    LfoModifier
};

/** A parameter a modifier can be sent to. */
struct RouteTarget
{
    RouteOwner owner;
    PatchTarget target;
    const char* id;     ///< in the project's file
    const char* group;  ///< on screen, of the parameters of one layer; empty for what the owner has itself
    const char* name;
    const char* unit;
    float min, max;  ///< of a route's amount
    float interval;
    float first;  ///< the amount a new route has
};

extern const std::array<RouteTarget, 30> routeTargets;

//==============================================================================
/**
    The modifiers that are added to an instrument, in its tree: a MODIFIER child each, with its number, its kind and
    its settings, and a ROUTE for each parameter it is sent to. See docs/design/instruments.md.
*/
namespace InstrumentModifiers {

std::vector<juce::ValueTree> get(const juce::ValueTree& instrument);
juce::ValueTree find(const juce::ValueTree& instrument, int number);
/** What a route names it by: 1 or more, and not that of another modifier of its instrument. */
int getNumber(const juce::ValueTree& modifier);
const ModifierKind& getKind(const juce::ValueTree& modifier);
/** Its kind and, of those there can be several of, which it is. */
juce::String getName(const juce::ValueTree& modifier);

bool canAdd(const juce::ValueTree& instrument, const ModifierKind&);
/** Adds a modifier that is sent nowhere yet. One undo step. */
juce::ValueTree add(juce::ValueTree instrument, const ModifierKind&, juce::UndoManager&);
/** Removes a modifier with its routes. Those of others that it scaled stay, in full. One undo step. */
void remove(const juce::ValueTree& modifier, juce::UndoManager&);

//==============================================================================
/** The routes of one modifier, whatever they lead to. */
std::vector<juce::ValueTree> getRoutes(const juce::ValueTree& instrument, int number);
/** The trees that have parameters: the instrument's own, its layers' and its modifiers'. The first is the
    instrument's and its first layer's. */
std::vector<juce::ValueTree> getOwners(const juce::ValueTree& instrument);
/** Whether a parameter is one of a tree of getOwners. */
bool has(const juce::ValueTree& owner, const RouteTarget&);
/** What a route leads to; nullptr for one that this version does not know. */
const RouteTarget* getTarget(const juce::ValueTree& route);
/** What a route to a parameter of a tree leads to, by the parameter's own id; nullptr where it can't be moved. */
const RouteTarget* findTarget(const juce::ValueTree& owner, const juce::String& parameter);
/** What a parameter is called among all of the instrument's. */
juce::String getTargetName(const juce::ValueTree& owner, const RouteTarget&);

/** Whether it moves anything, or scales what another moves. */
bool isUsed(const juce::ValueTree& modifier);

bool canAddRoute(const juce::ValueTree& instrument);
/** Sends a modifier to a parameter, as part of the current undo step, by the amount a new route has. */
juce::ValueTree addRoute(juce::ValueTree owner, const RouteTarget&, int number, juce::UndoManager&);
/** Sends a route to another parameter, as part of the current undo step. What scales it stays, and its amount where
    the two parameters have one unit. */
void moveRoute(const juce::ValueTree& route, juce::ValueTree owner, const RouteTarget&, juce::UndoManager&);

/** What sets a parameter of a tree besides its own value, by the parameter's id: the modifiers sent to it, or to all of
    its layer or its instrument, and its layer's steps. */
ParameterDriver getDriver(const juce::ValueTree& instrument, const juce::ValueTree& owner, const juce::String& parameter);

/** Whether a child of the first layer's tree, which is the instrument's, is of the layer. */
bool isOfLayer(const juce::ValueTree& route);

/** Where a patch has the parts of a layer. */
struct LayerParts
{
    std::uint8_t layer, amp, pitchEnvelope, pitchDepth;
};

/** Adds the modifiers and their routes to a patch that has the instrument's layers. */
void addTo(ChipPatch&, const juce::ValueTree& instrument, const std::vector<LayerParts>& layers);

}  // namespace InstrumentModifiers

}  // namespace MoTool::uZX
