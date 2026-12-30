#include "InstrumentModifiers.h"

#include <JuceHeader.h>

#include "../../../chip/PatchPlayer.h"
#include "../../../models/Ids.h"
#include "InstrumentLayers.h"
#include "InstrumentSteps.h"

namespace MoTool::Tests {

namespace Modifiers = uZX::InstrumentModifiers;

/** The modifiers in an instrument's tree, and the patch that is made of them. */
class InstrumentModifiersTests : public juce::UnitTest
{
public:
    InstrumentModifiersTests() : juce::UnitTest("InstrumentModifiers", "MoTool") {}

    static const uZX::ModifierKind& kindOf(const String& id) {
        for (const auto& kind : uZX::modifierKinds)
            if (id == kind.id)
                return kind;
        jassertfalse;
        return uZX::modifierKinds[0];
    }

    static const uZX::RouteTarget& targetOf(const String& id) {
        for (const auto& target : uZX::routeTargets)
            if (id == target.id)
                return target;
        jassertfalse;
        return uZX::routeTargets[0];
    }

    void runTest() override {
        juce::UndoManager undo;
        const auto addTo = [&](juce::ValueTree owner, const String& target, const juce::ValueTree& modifier) {
            return Modifiers::addRoute(owner, targetOf(target), Modifiers::getNumber(modifier), undo);
        };

        beginTest(
            "Modifiers are added with a number and a name each, eight at most, and one of each thing that is played");
        {
            juce::ValueTree instrument("INSTRUMENT");
            const auto lfo = Modifiers::add(instrument, kindOf("lfo"), undo);
            const auto adsr = Modifiers::add(instrument, kindOf("adsr"), undo);
            const auto second = Modifiers::add(instrument, kindOf("lfo"), undo);
            const auto velocity = Modifiers::add(instrument, kindOf("velocity"), undo);
            expectEquals(Modifiers::getName(lfo) + ", " + Modifiers::getName(adsr) + ", " + Modifiers::getName(second)
                             + ", " + Modifiers::getName(velocity),
                         String("LFO 1, ADSR 1, LFO 2, Velocity"));
            expect(!Modifiers::canAdd(instrument, kindOf("velocity")) && Modifiers::canAdd(instrument, kindOf("key")));
            Modifiers::remove(lfo, undo);
            expectEquals(Modifiers::getName(second), String("LFO 1"));
            expectEquals(
                Modifiers::getNumber(Modifiers::add(instrument, kindOf("key"), undo)), 1, "a number that is free");
            for (int i = 0; i < 10; ++i)
                Modifiers::add(instrument, kindOf("adsr"), undo);
            expectEquals((int) Modifiers::get(instrument).size(), 8);
        }

        beginTest("Every parameter is one of some owner's, by an id of its own there, and gets to the patch");
        {
            juce::ValueTree instrument("INSTRUMENT");
            uZX::InstrumentLayers::add(instrument, 0, undo);
            const auto velocity = Modifiers::add(instrument, kindOf("velocity"), undo);
            Modifiers::add(instrument, kindOf("lfo"), undo);
            Modifiers::add(instrument, kindOf("adsr"), undo);
            const auto before = uZX::InstrumentLayers::compilePatch(instrument).numRoutes;
            size_t added = 0;
            StringArray names;
            for (auto& owner : Modifiers::getOwners(instrument))
                for (const auto& target : uZX::routeTargets)
                    if (Modifiers::has(owner, target)) {
                        const auto route = addTo(owner, target.id, velocity);
                        expect(Modifiers::getTarget(route) == &target, target.id);
                        names.addIfNotAlreadyThere(Modifiers::getTargetName(owner, target));
                        ++added;
                    }
            expectEquals((int) added, 2 + 2 * 22 + 7);
            expectEquals(names.size(), (int) added);
            expect(names.contains("All Layers: Pitch") && names.contains("1: Pitch") && names.contains("2: Tone Pitch")
                       && names.contains("2: Pitch Env Depth") && names.contains("LFO 1: Rate"),
                   names.joinIntoString(", "));
            const auto patch = uZX::InstrumentLayers::compilePatch(instrument);
            expectEquals((int) (patch.numRoutes - before), (int) added);
            expectEquals((int) Modifiers::getRoutes(instrument, Modifiers::getNumber(velocity)).size(), (int) added);
        }

        beginTest("Removing a modifier removes its routes, leaves those it scaled, and is one undo step; a layer takes "
                  "its routes with it");
        {
            juce::ValueTree instrument("INSTRUMENT");
            const auto lfo = Modifiers::add(instrument, kindOf("lfo"), undo);
            const auto wheel = Modifiers::add(instrument, kindOf("modWheel"), undo);
            addTo(instrument, "instrumentLevel", wheel);
            auto vibrato = addTo(instrument, "pitch", lfo);
            vibrato.setProperty(IDs::scaledBy, Modifiers::getNumber(wheel), &undo);
            addTo(lfo, "rate", wheel);

            // A layer that is added is moved as the one it copies, the instrument's own parameters no more than before
            uZX::InstrumentLayers::add(instrument, 0, undo);
            const auto layer = uZX::InstrumentLayers::getLayer(instrument, 1);
            expectEquals((int) Modifiers::getRoutes(instrument, Modifiers::getNumber(lfo)).size(), 2);
            expectEquals((int) Modifiers::getRoutes(instrument, Modifiers::getNumber(wheel)).size(), 2);

            const auto before = instrument.createCopy();
            Modifiers::remove(wheel, undo);
            expect(Modifiers::getRoutes(instrument, 2).empty() && !vibrato.hasProperty(IDs::scaledBy));
            expectEquals((int) uZX::InstrumentLayers::compilePatch(instrument).routes[4].scale,
                         (int) uZX::PatchRoute::noScale);
            undo.undo();
            expect(instrument.isEquivalentTo(before));
            uZX::InstrumentLayers::remove(layer, undo);
            expectEquals((int) Modifiers::getRoutes(instrument, Modifiers::getNumber(lfo)).size(), 1);
        }

        beginTest("The patch has an LFO's shape, trigger and range, and an ADSR's hold and one-shot, plain ones as "
                  "they start");
        {
            juce::ValueTree instrument("INSTRUMENT");
            auto lfo = Modifiers::add(instrument, kindOf("lfo"), undo);
            auto adsr = Modifiers::add(instrument, kindOf("adsr"), undo);
            const auto read = [&] {
                const auto patch =
                    uZX::InstrumentLayers::compilePatch(juce::ValueTree::fromXml(instrument.toXmlString()));
                return std::pair(std::get<uZX::Lfo>(patch.modifiers[2]), std::get<uZX::Adsr>(patch.modifiers[3]));
            };
            const auto [wave, envelope] = read();
            expect(wave.shape == uZX::LfoShape::Sine && wave.trigger == uZX::LfoTrigger::Note && wave.bipolar);
            expect(exactlyEqual(envelope.hold, 0.0f) && !envelope.oneShot);
            lfo.setProperty(uZX::IDs::shape, "ExpDown", nullptr);
            lfo.setProperty(uZX::IDs::trigger, "Free", nullptr);
            lfo.setProperty(uZX::IDs::bipolar, false, nullptr);
            adsr.setProperty(uZX::IDs::hold, 0.5f, nullptr);
            adsr.setProperty(uZX::IDs::oneShot, true, nullptr);
            const auto [set, held] = read();
            expect(set.shape == uZX::LfoShape::ExpDown && set.trigger == uZX::LfoTrigger::Free && !set.bipolar);
            expect(exactlyEqual(held.hold, 0.5f) && held.oneShot);
        }

        beginTest("A route that is sent elsewhere keeps what scales it, and its amount in the same unit");
        {
            juce::ValueTree instrument("INSTRUMENT");
            const auto lfo = Modifiers::add(instrument, kindOf("lfo"), undo);
            auto route = addTo(instrument, "noisePitch", lfo);
            route.setProperty(IDs::amount, 60.0f, nullptr);
            route.setProperty(IDs::scaledBy, 1, nullptr);
            const auto moveTo = [&](const String& target) {
                Modifiers::moveRoute(Modifiers::getRoutes(instrument, 1)[0], instrument, targetOf(target), undo);
                const auto moved = Modifiers::getRoutes(instrument, 1);
                expect(moved.size() == 1 && Modifiers::getTarget(moved[0]) == &targetOf(target));
                expectEquals((int) moved[0][IDs::scaledBy], 1);
                return (float) moved[0][IDs::amount];
            };
            expectWithinAbsoluteError(moveTo("tonePitch"), 48.0f, 1.0e-6f, "as far as the new one can go");
            expectWithinAbsoluteError(moveTo("toneOn"), 50.0f, 1.0e-6f, "a new amount in a new unit");
        }

        beginTest("The patch has the settings and the amounts in its own units, and leaves out a route it can't make "
                  "sense of");
        {
            juce::ValueTree instrument("INSTRUMENT");
            auto adsr = Modifiers::add(instrument, kindOf("adsr"), undo);
            adsr.setProperty(uZX::IDs::attack, 1.0f, nullptr);
            adsr.setProperty(uZX::IDs::sustain, 40.0f, nullptr);
            addTo(instrument, "level", adsr).setProperty(IDs::amount, -25.0f, nullptr);
            addTo(instrument, "pitchDepth", adsr);
            addTo(instrument, "ampSustain", adsr).setProperty(IDs::amount, 1000.0f, nullptr);
            const auto patch = uZX::InstrumentLayers::compilePatch(
                juce::ValueTree::fromXml(instrument.toXmlString()));  // as from a file
            expectEquals((int) patch.numModifiers, 3);
            const auto& settings = std::get<uZX::Adsr>(patch.modifiers[2]);
            expectWithinAbsoluteError(settings.attack, 1.0f, 1.0e-6f);
            expectWithinAbsoluteError(settings.sustain, 0.4f, 1.0e-6f);
            expectEquals((int) patch.numRoutes, 5);
            expectWithinAbsoluteError(patch.routes[2].amount, -0.25f, 1.0e-6f);
            expect(patch.routes[3].target == uZX::PatchTarget::RouteAmount && patch.routes[3].owner == 1,
                   "the pitch envelope's");
            expect(patch.routes[4].target == uZX::PatchTarget::AdsrSustain && patch.routes[4].owner == 0,
                   "the amp envelope's");
            expectWithinAbsoluteError(patch.routes[4].amount, 1.0f, 1.0e-6f, "held to what the target can take");

            const auto routes = Modifiers::getRoutes(instrument, 1);
            juce::ValueTree(routes[0]).setProperty(IDs::target, "wobble", nullptr);
            juce::ValueTree(routes[1]).setProperty(IDs::modifier, 7, nullptr);
            juce::ValueTree(routes[2]).setProperty(IDs::scaledBy, 9, nullptr);
            expectEquals((int) uZX::InstrumentLayers::compilePatch(instrument).numRoutes, 2);
        }

        beginTest("A parameter is driven by what is sent to it, to its layer or to the instrument, and by steps");
        {
            juce::ValueTree instrument("INSTRUMENT");
            uZX::InstrumentLayers::add(instrument, 0, undo);
            const auto layer = uZX::InstrumentLayers::getLayer(instrument, 1);
            const auto lfo = Modifiers::add(instrument, kindOf("lfo"), undo);
            const auto wheel = Modifiers::add(instrument, kindOf("modWheel"), undo);
            const auto key = Modifiers::add(instrument, kindOf("key"), undo);
            const auto draw = [&](const String& id, std::vector<int> values, bool addUp = false) {
                for (const auto& lane : uZX::stepLanes)
                    if (id == lane.id)
                        uZX::InstrumentSteps::set(layer, lane, {.values = std::move(values), .addUp = addUp}, &undo);
            };
            /** What drives it, and how it moves a value of 100. */
            const auto drive = [&](const juce::ValueTree& owner, const String& parameter) {
                const auto driver = Modifiers::getDriver(instrument, owner, parameter);
                if (driver.names.isEmpty())
                    return String("-");
                const auto names = driver.names.joinIntoString("+");
                if (driver.takenOverBy.isNotEmpty())
                    return driver.takenOverBy + ": " + names;
                return names + " " + String(100.0f * driver.factor.getStart() + driver.added.getStart(), 1) + ".."
                       + String(100.0f * driver.factor.getEnd() + driver.added.getEnd(), 1);
            };
            expectEquals(drive(instrument, "tonePitch"), String("-"));

            addTo(instrument, "instrumentPitch", lfo).setProperty(IDs::amount, -2.0f, nullptr);
            expectEquals(drive(instrument, "tonePitch"), String("LFO 1 98.0..102.0"));
            expectEquals(drive(layer, "envelopePitch"), String("LFO 1 98.0..102.0"), "of all the layers");
            expectEquals(drive(layer, "noisePitch"), String("-"), "which a noise does not follow");
            addTo(layer, "pitch", wheel).setProperty(IDs::amount, 3.0f, nullptr);
            draw("pitch", {-5, 4});
            expectEquals(drive(layer, "tonePitch"), String("the steps in Frames+LFO 1+Mod Wheel 93.0..109.0"));
            expectEquals(drive(instrument, "tonePitch"), String("LFO 1 98.0..102.0"), "the other layer's is its own");
            draw("pitch", {-5, 4, -3}, true);
            expectEquals(drive(layer, "envelopePitch"), String("the steps in Frames+LFO 1+Mod Wheel 93.0..104.0"));
            lfo.getParent().getChildWithProperty(IDs::number, 1).setProperty(uZX::IDs::bipolar, false, nullptr);
            expectEquals(drive(instrument, "tonePitch"), String("LFO 1 98.0..100.0"), "an LFO from 0 to 1");
            auto scaled = addTo(instrument, "noisePitch", key);
            scaled.setProperty(IDs::amount, 12.0f, nullptr);
            expect(drive(instrument, "noisePitch").startsWith("Key 40.0.."));

            addTo(instrument, "instrumentLevel", wheel).setProperty(IDs::amount, -50.0f, nullptr);
            expectEquals(drive(layer, "ampLevel"), String("Mod Wheel 50.0..100.0"), "a level only goes down");
            draw("level", {15, 3});
            expectEquals(drive(layer, "ampLevel"), String("the steps in Frames+Mod Wheel 10.0..100.0"));

            draw("toneOn", {1, 0});
            expectEquals(drive(layer, "toneOn"), String("Steps: the steps in Frames"));
            addTo(layer, "toneOn", wheel);
            expectEquals(drive(layer, "toneOn"), String("Mod: Mod Wheel"), "as in the patch, where it is after the steps");
            addTo(lfo, "rate", wheel);
            expectEquals(drive(lfo, "rate"), String("Mod Wheel 100.0..104.0"));

            addTo(layer, "pan", key);
            expectEquals(drive(layer, "pan"), String("Key 95.0..105.6"), "a pan is moved");
            draw("pan", {1, 3});
            expectEquals(drive(layer, "pan"), String("Steps: the steps in Frames+Key"), "and only steps take its place");
            expect(Modifiers::findTarget(layer, "ampLevel") == &targetOf("level")
                   && Modifiers::findTarget(lfo, "rate") == &targetOf("rate")
                   && Modifiers::findTarget(layer, "ampOneShot") == nullptr);
        }
    }
};

static InstrumentModifiersTests instrumentModifiersTests;

}  // namespace MoTool::Tests
