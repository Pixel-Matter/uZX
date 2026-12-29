#include "InstrumentModifiers.h"

#include <algorithm>
#include <map>

#include "../../../models/Ids.h"
#include "InstrumentLayers.h"
#include "InstrumentSteps.h"

namespace MoTool::uZX {

// clang-format off
const std::array<RouteTarget, 33> routeTargets {{
    {RouteOwner::Instrument, PatchTarget::InstrumentPitch, "instrumentPitch", "", "Pitch", "st", -48.0f, 48.0f, 0.01f, 1.0f},
    {RouteOwner::Instrument, PatchTarget::InstrumentLevel, "instrumentLevel", "", "Level", "%", -100.0f, 100.0f, 1.0f, 50.0f},

    {RouteOwner::Layer, PatchTarget::LayerPitch, "pitch", "", "Pitch", "st", -48.0f, 48.0f, 0.01f, 1.0f},
    {RouteOwner::Layer, PatchTarget::LayerLevel, "level", "", "Level", "%", -100.0f, 100.0f, 1.0f, 50.0f},
    {RouteOwner::Layer, PatchTarget::ToneOn, "toneOn", "Tone", "On", "%", -100.0f, 100.0f, 1.0f, 50.0f},
    {RouteOwner::Layer, PatchTarget::TonePitch, "tonePitch", "Tone", "Pitch", "st", -48.0f, 48.0f, 0.01f, 1.0f},
    {RouteOwner::Layer, PatchTarget::ToneKeyFollow, "toneKeyFollow", "Tone", "Key", "%", -100.0f, 100.0f, 1.0f, 50.0f},
    {RouteOwner::Layer, PatchTarget::NoiseOn, "noiseOn", "Noise", "On", "%", -100.0f, 100.0f, 1.0f, 50.0f},
    {RouteOwner::Layer, PatchTarget::NoisePitch, "noisePitch", "Noise", "Pitch", "st", -60.0f, 60.0f, 0.01f, 12.0f},
    {RouteOwner::Layer, PatchTarget::NoisePeriod, "noisePeriod", "Noise", "Period", "", -31.0f, 31.0f, 1.0f, 8.0f},
    {RouteOwner::Layer, PatchTarget::NoiseKeyFollow, "noiseKeyFollow", "Noise", "Key", "%", -100.0f, 100.0f, 1.0f, 50.0f},
    {RouteOwner::Layer, PatchTarget::EnvelopeOn, "envelopeOn", "Envelope", "On", "%", -100.0f, 100.0f, 1.0f, 50.0f},
    {RouteOwner::Layer, PatchTarget::EnvelopePitch, "envelopePitch", "Envelope", "Pitch", "st", -48.0f, 48.0f, 0.01f, 1.0f},
    {RouteOwner::Layer, PatchTarget::EnvelopeKeyFollow, "envelopeKeyFollow", "Envelope", "Key", "%", -100.0f, 100.0f, 1.0f, 50.0f},
    {RouteOwner::Layer, PatchTarget::EnvelopeShape, "envelopeShape", "Envelope", "Shape", "", 0.0f, 7.0f, 1.0f, 7.0f},

    {RouteOwner::LayerAmp, PatchTarget::AdsrAttack, "ampAttack", "Amp", "Attack", "s", -6.0f, 6.0f, 0.02f, 0.2f},
    {RouteOwner::LayerAmp, PatchTarget::AdsrHold, "ampHold", "Amp", "Hold", "s", -6.0f, 6.0f, 0.02f, 0.2f},
    {RouteOwner::LayerAmp, PatchTarget::AdsrDecay, "ampDecay", "Amp", "Decay", "s", -6.0f, 6.0f, 0.02f, 0.2f},
    {RouteOwner::LayerAmp, PatchTarget::AdsrSustain, "ampSustain", "Amp", "Sustain", "%", -100.0f, 100.0f, 1.0f, 50.0f},
    {RouteOwner::LayerAmp, PatchTarget::AdsrRelease, "ampRelease", "Amp", "Release", "s", -6.0f, 6.0f, 0.02f, 0.2f},
    {RouteOwner::LayerPitchDepth, PatchTarget::RouteAmount, "pitchDepth", "Pitch Env", "Depth", "st", -48.0f, 48.0f, 0.01f, 12.0f},
    {RouteOwner::LayerPitchEnvelope, PatchTarget::AdsrAttack, "pitchAttack", "Pitch Env", "Attack", "s", -6.0f, 6.0f, 0.02f, 0.2f},
    {RouteOwner::LayerPitchEnvelope, PatchTarget::AdsrHold, "pitchHold", "Pitch Env", "Hold", "s", -6.0f, 6.0f, 0.02f, 0.2f},
    {RouteOwner::LayerPitchEnvelope, PatchTarget::AdsrDecay, "pitchDecay", "Pitch Env", "Decay", "s", -6.0f, 6.0f, 0.02f, 0.2f},
    {RouteOwner::LayerPitchEnvelope, PatchTarget::AdsrSustain, "pitchSustain", "Pitch Env", "Sustain", "%", -100.0f, 100.0f, 1.0f, 50.0f},
    {RouteOwner::LayerPitchEnvelope, PatchTarget::AdsrRelease, "pitchRelease", "Pitch Env", "Release", "s", -6.0f, 6.0f, 0.02f, 0.2f},

    {RouteOwner::AdsrModifier, PatchTarget::AdsrAttack, "attack", "", "Attack", "s", -6.0f, 6.0f, 0.02f, 0.2f},
    {RouteOwner::AdsrModifier, PatchTarget::AdsrHold, "hold", "", "Hold", "s", -6.0f, 6.0f, 0.02f, 0.2f},
    {RouteOwner::AdsrModifier, PatchTarget::AdsrDecay, "decay", "", "Decay", "s", -6.0f, 6.0f, 0.02f, 0.2f},
    {RouteOwner::AdsrModifier, PatchTarget::AdsrSustain, "sustain", "", "Sustain", "%", -100.0f, 100.0f, 1.0f, 50.0f},
    {RouteOwner::AdsrModifier, PatchTarget::AdsrRelease, "release", "", "Release", "s", -6.0f, 6.0f, 0.02f, 0.2f},
    {RouteOwner::LfoModifier, PatchTarget::LfoRate, "rate", "", "Rate", "Hz", -50.0f, 50.0f, 0.1f, 4.0f},
    {RouteOwner::LfoModifier, PatchTarget::LfoDelay, "delay", "", "Delay", "s", -2.0f, 2.0f, 0.02f, 0.2f},
}};
// clang-format on

namespace InstrumentModifiers {

namespace {

namespace Ids = MoTool::IDs;

constexpr int maxRoutes = static_cast<int>(ChipPatch::maxAddedModifiers * ChipPatch::maxAddedRoutes);

bool isRoute(const juce::ValueTree& tree) {
    return tree.hasType(Ids::ROUTE);
}

/** The modifier with its settings, which a copy is read for: values it lacks are written as they are read. */
PatchModifier read(const juce::ValueTree& modifier) {
    const auto& kind = getKind(modifier);
    if (kind.is<PlayedValue>())
        return kind.modifier;
    auto copy = modifier.createCopy();
    if (kind.is<Lfo>()) {
        LfoValues values;
        values.referTo(copy, nullptr);
        return Lfo{.rate = values.rate.getStoredValue(),
                   .delay = values.delay.getStoredValue(),
                   .shape = values.shape.getStoredValue(),
                   .trigger = values.trigger.getStoredValue(),
                   .bipolar = values.bipolar.getStoredValue()};
    }
    AdsrValues values;
    values.referTo(copy, nullptr);
    return Adsr{values.attack.getStoredValue(),
                values.decay.getStoredValue(),
                values.sustain.getStoredValue() / 100.0f,
                values.release.getStoredValue(),
                values.hold.getStoredValue(),
                values.oneShot.getStoredValue()};
}

/** The id of a layer's level among the targets and the lanes, which name what all its oscillators share by itself. */
juce::String withoutAmp(const juce::String& parameter) {
    return parameter == "ampLevel" ? "level" : parameter;
}

/** Whether what is sent to a parameter takes the place of its value: a switch's or a choice's. */
bool isTakenOver(PatchTarget target) {
    return target == PatchTarget::ToneOn || target == PatchTarget::NoiseOn || target == PatchTarget::EnvelopeOn
           || target == PatchTarget::EnvelopeShape;
}

juce::Range<float> multiply(juce::Range<float> range, float by) {
    return juce::Range<float>::between(range.getStart() * by, range.getEnd() * by);
}

}  // namespace

//==============================================================================
std::vector<juce::ValueTree> get(const juce::ValueTree& instrument) {
    std::vector<juce::ValueTree> modifiers;
    for (const auto& child : instrument)
        if (child.hasType(Ids::MODIFIER) && modifiers.size() < ChipPatch::maxAddedModifiers)
            modifiers.push_back(child);
    return modifiers;
}

juce::ValueTree find(const juce::ValueTree& instrument, int number) {
    for (const auto& modifier : get(instrument))
        if (getNumber(modifier) == number)
            return modifier;
    return {};
}

int getNumber(const juce::ValueTree& modifier) {
    return modifier[Ids::number];
}

const ModifierKind& getKind(const juce::ValueTree& modifier) {
    const auto id = modifier[Ids::kind].toString();
    for (const auto& kind : modifierKinds)
        if (id == kind.id)
            return kind;
    return modifierKinds.front();
}

juce::String getName(const juce::ValueTree& modifier) {
    const auto& kind = getKind(modifier);
    if (kind.is<PlayedValue>())
        return kind.name;
    int which = 0;
    for (const auto& other : get(modifier.getParent())) {
        if (&getKind(other) == &kind)
            ++which;
        if (other == modifier)
            break;
    }
    return juce::String(kind.name) + " " + juce::String(which);
}

bool canAdd(const juce::ValueTree& instrument, const ModifierKind& kind) {
    const auto modifiers = get(instrument);
    return modifiers.size() < ChipPatch::maxAddedModifiers
           && (!kind.is<PlayedValue>()
               || std::none_of(
                   modifiers.begin(), modifiers.end(), [&](const auto& other) { return &getKind(other) == &kind; }));
}

juce::ValueTree add(juce::ValueTree instrument, const ModifierKind& kind, juce::UndoManager& undo) {
    if (!canAdd(instrument, kind))
        return {};
    int number = 1;
    while (find(instrument, number).isValid())
        ++number;
    juce::ValueTree modifier(Ids::MODIFIER, {{Ids::number, number}, {Ids::kind, kind.id}});
    // Its settings as they start
    if (kind.is<Lfo>())
        LfoValues().referTo(modifier, nullptr);
    else if (kind.is<Adsr>())
        AdsrValues().referTo(modifier, nullptr);
    undo.beginNewTransaction("Add Modifier");
    instrument.appendChild(modifier, &undo);
    return modifier;
}

void remove(const juce::ValueTree& modifier, juce::UndoManager& undo) {
    auto instrument = modifier.getParent();
    const int number = getNumber(modifier);
    undo.beginNewTransaction("Remove Modifier");
    for (auto& owner : getOwners(instrument))
        for (int i = owner.getNumChildren(); --i >= 0;) {
            auto route = owner.getChild(i);
            if (!isRoute(route))
                continue;
            if ((int) route[Ids::modifier] == number)
                owner.removeChild(i, &undo);
            else if ((int) route[Ids::scaledBy] == number)
                route.removeProperty(Ids::scaledBy, &undo);
        }
    instrument.removeChild(modifier, &undo);
}

//==============================================================================
std::vector<juce::ValueTree> getRoutes(const juce::ValueTree& instrument, int number) {
    std::vector<juce::ValueTree> routes;
    for (const auto& owner : getOwners(instrument))
        for (const auto& child : owner)
            if (isRoute(child) && (int) child[Ids::modifier] == number)
                routes.push_back(child);
    return routes;
}

std::vector<juce::ValueTree> getOwners(const juce::ValueTree& instrument) {
    auto owners = InstrumentLayers::getAdded(instrument);
    owners.insert(owners.begin(), instrument);
    const auto modifiers = get(instrument);
    owners.insert(owners.end(), modifiers.begin(), modifiers.end());
    return owners;
}

bool has(const juce::ValueTree& owner, const RouteTarget& target) {
    if (owner.hasType(Ids::MODIFIER)) {
        const auto& kind = getKind(owner);
        return (target.owner == RouteOwner::AdsrModifier && kind.is<Adsr>())
               || (target.owner == RouteOwner::LfoModifier && kind.is<Lfo>());
    }
    return target.owner == RouteOwner::Instrument ? !owner.hasType(Ids::LAYER)
                                                  : target.owner < RouteOwner::AdsrModifier;
}

const RouteTarget* getTarget(const juce::ValueTree& route) {
    const auto id = route[Ids::target].toString();
    for (const auto& target : routeTargets)
        if (id == target.id && has(route.getParent(), target))
            return &target;
    return nullptr;
}

const RouteTarget* findTarget(const juce::ValueTree& owner, const juce::String& parameter) {
    for (const auto& target : routeTargets)
        if (withoutAmp(parameter) == target.id && has(owner, target))
            return &target;
    return nullptr;
}

juce::String getTargetName(const juce::ValueTree& owner, const RouteTarget& target) {
    juce::String of = "All Layers";
    if (owner.hasType(Ids::MODIFIER)) {
        of = getName(owner);
    } else if (target.owner != RouteOwner::Instrument) {
        int number = 1;
        if (owner.hasType(Ids::LAYER))
            for (const auto& child : owner.getParent()) {
                number += child.hasType(Ids::LAYER) ? 1 : 0;
                if (child == owner)
                    break;
            }
        of = juce::String(number);
    }
    return (of + ": " + target.group).trim() + " " + target.name;
}

bool isUsed(const juce::ValueTree& modifier) {
    const int number = getNumber(modifier);
    for (const auto& owner : getOwners(modifier.getParent()))
        for (const auto& child : owner)
            if (isRoute(child) && ((int) child[Ids::modifier] == number || (int) child[Ids::scaledBy] == number))
                return true;
    return false;
}

bool canAddRoute(const juce::ValueTree& instrument) {
    int count = 0;
    for (const auto& owner : getOwners(instrument))
        for (const auto& child : owner)
            count += isRoute(child) ? 1 : 0;
    return count < maxRoutes;
}

juce::ValueTree addRoute(juce::ValueTree owner, const RouteTarget& target, int number, juce::UndoManager& undo) {
    juce::ValueTree route(Ids::ROUTE, {{Ids::modifier, number}, {Ids::target, target.id}, {Ids::amount, target.first}});
    owner.appendChild(route, &undo);
    return route;
}

void moveRoute(const juce::ValueTree& route,
               juce::ValueTree owner,
               const RouteTarget& target,
               juce::UndoManager& undo) {
    const auto* from = getTarget(route);
    auto moved = route.createCopy();
    moved.setProperty(Ids::target, target.id, nullptr);
    const bool sameUnit = from != nullptr && juce::StringRef(from->unit) == juce::StringRef(target.unit);
    moved.setProperty(Ids::amount,
                      sameUnit ? juce::jlimit(target.min, target.max, (float) route[Ids::amount]) : target.first,
                      nullptr);
    route.getParent().removeChild(route, &undo);
    owner.appendChild(moved, &undo);
}

ParameterDriver getDriver(const juce::ValueTree& instrument,
                          const juce::ValueTree& owner,
                          const juce::String& parameter) {
    const bool isLevel = parameter == "ampLevel", isPitch = parameter == "tonePitch" || parameter == "envelopePitch";
    const auto moves = [&](const juce::ValueTree& of, const juce::String& target) {
        return (of == owner && (target == withoutAmp(parameter) || (isPitch && target == "pitch")))
               || (of == instrument
                   && ((isLevel && target == "instrumentLevel") || (isPitch && target == "instrumentPitch")));
    };

    ParameterDriver driver;
    const auto add = [&](const juce::String& name, const juce::String& word, PatchTarget target, juce::Range<float> by) {
        if (isTakenOver(target)) {
            driver.names = juce::StringArray(name);  // the last one has the say
            driver.takenOverBy = word;
            return;
        }
        driver.names.addIfNotAlreadyThere(name);
        if (isLevel)
            driver.factor = {driver.factor.getStart() * by.getStart(), driver.factor.getEnd() * by.getEnd()};
        else
            driver.added = {driver.added.getStart() + by.getStart(), driver.added.getEnd() + by.getEnd()};
    };

    for (const auto& lane : stepLanes) {
        const auto steps = moves(owner, lane.id) ? InstrumentSteps::get(owner, lane) : LaneSteps();
        if (steps.values.empty())
            continue;
        // ponytail: steps that add up are followed once through, not as often as they repeat
        int sum = 0;
        std::vector<float> values;
        for (const int value : steps.values)
            values.push_back((float) (sum = steps.addUp ? sum + value : value));
        auto range = juce::Range<float>::findMinAndMax(values.data(), (int) values.size());
        if (isLevel)
            range = multiply(juce::Range<float>((float) lane.min, (float) lane.max).constrainRange(range), 1.0f / (float) lane.max);
        add("the steps in Frames", "Steps", lane.target, range);
    }
    for (const auto& of : getOwners(instrument))
        for (const auto& route : of) {
            const auto* target = isRoute(route) && moves(of, route[Ids::target].toString()) ? getTarget(route) : nullptr;
            const auto modifier = find(instrument, route[Ids::modifier]);
            const int scaledBy = route[Ids::scaledBy];
            if (target == nullptr || !modifier.isValid() || (scaledBy != 0 && !find(instrument, scaledBy).isValid()))
                continue;
            const auto& kind = getKind(modifier);
            const bool fromZero = kind.is<Lfo>() && !(bool) modifier.getProperty(IDs::bipolar, true);
            const float amount = juce::jlimit(target->min, target->max, (float) route[Ids::amount]);
            auto by = multiply({fromZero ? 0.0f : kind.min, kind.max}, amount);
            if (scaledBy != 0)
                by = by.getUnionWith(0.0f);
            if (isLevel)
                by = {1.0f - std::abs(amount) / 100.0f, 1.0f};
            add(getName(modifier), "Mod", target->target, by);
        }
    return driver;
}

bool isOfLayer(const juce::ValueTree& route) {
    const auto* target = isRoute(route) ? getTarget(route) : nullptr;
    return target != nullptr && target->owner != RouteOwner::Instrument && target->owner < RouteOwner::AdsrModifier;
}

//==============================================================================
void addTo(ChipPatch& patch, const juce::ValueTree& instrument, const std::vector<LayerParts>& layers) {
    std::map<int, std::uint8_t> numbers;  // where the patch has the modifiers
    for (const auto& modifier : get(instrument))
        numbers.try_emplace(getNumber(modifier), patch.addModifier(read(modifier)));

    size_t layer = 0;
    for (const auto& owner : getOwners(instrument)) {
        const bool isModifier = owner.hasType(Ids::MODIFIER);
        const auto parts = isModifier ? LayerParts{} : layers[layer++];
        for (const auto& route : owner) {
            const auto* target = isRoute(route) ? getTarget(route) : nullptr;
            const auto source = numbers.find((int) route[Ids::modifier]);
            const int scaledBy = route[Ids::scaledBy];
            const auto scale = numbers.find(scaledBy);
            if (target == nullptr || source == numbers.end() || (scaledBy != 0 && scale == numbers.end()))
                continue;
            std::uint8_t of = 0;
            switch (target->owner) {
                case RouteOwner::Instrument:
                    break;
                case RouteOwner::Layer:
                    of = parts.layer;
                    break;
                case RouteOwner::LayerAmp:
                    of = parts.amp;
                    break;
                case RouteOwner::LayerPitchEnvelope:
                    of = parts.pitchEnvelope;
                    break;
                case RouteOwner::LayerPitchDepth:
                    of = parts.pitchDepth;
                    break;
                case RouteOwner::AdsrModifier:
                case RouteOwner::LfoModifier:
                    of = numbers[getNumber(owner)];
                    break;
            }
            const float amount = juce::jlimit(target->min, target->max, (float) route[Ids::amount]);
            patch.addRoute({.source = source->second,
                            .target = target->target,
                            .amount = juce::StringRef(target->unit) == juce::StringRef("%") ? amount / 100.0f : amount,
                            .owner = of,
                            .scale = scaledBy != 0 ? scale->second : PatchRoute::noScale});
        }
    }
}

}  // namespace InstrumentModifiers

}  // namespace MoTool::uZX
