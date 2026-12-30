#include <JuceHeader.h>

#include "ChipInstrumentPlugin.h"
#include "InstrumentLayers.h"
#include "InstrumentModifiers.h"
#include "InstrumentSteps.h"

#include "../../../controllers/SoundingNotesTestHelpers.h"

namespace MoTool::Tests {

using namespace SoundingNotes;

/** μZX Instrument on a track: how it reads the channels of the MIDI it is played, by the tone the chip plays
    of a MIDI clip in MPE mode through the devices Add > MIDI Clip gives its track. Played as offline blocks,
    at 120 bpm: a beat is half a second. */
class ChipInstrumentPluginTests : public juce::UnitTest
{
public:
    ChipInstrumentPluginTests() : juce::UnitTest("ChipInstrumentPlugin", "MoTool") {}

    static constexpr int a4 = 69, c5 = 72;

    /** The state of the μZX Instrument in a project's file. */
    static juce::ValueTree findInstrumentState(const juce::ValueTree& tree) {
        if (tree.hasType(tracktion::IDs::PLUGIN)
            && tree[tracktion::IDs::type].toString() == uZX::ChipInstrumentPlugin::xmlTypeName)
            return tree;
        for (const auto& child : tree)
            if (const auto found = findInstrumentState(child); found.isValid())
                return found;
        return {};
    }

    static auto& mpeOf(const Song& song) { return song.instrument->instrument.staticParams.mpe; }

    void runTest() override {
        auto& engine = *tracktion::Engine::getEngines()[0];
        const String silence("-");
        // An ordinary channel's wheel bends two semitones where the clip's bends 48: a semitone comes out as this
        const double asOrdinary = 1.0 / 24.0;

        beginTest("A note of a clip in MPE mode sounds at the pitch its bend gives it, and a keyboard's wheel bends it on");
        {
            Song song(engine);
            expect(song.isWhole());
            if (! song.isWhole())
                return;
            expect(song.clip->getMPEMode());
            expect(mpeOf(song).getStoredValue(), "a new instrument reads its channels as MPE");
            song.put(a4, 0.0, 4.0, 1.0);
            song.play();
            expectEquals(song.playTo(0.26), song.toneOf(a4 + 1), "a semitone up");
            expect(song.toneOf(a4 + 1) != song.toneOf(a4 + asOrdinary), "which the chip can tell from next to none");

            song.send(juce::MidiMessage::pitchWheel(1, 16383));
            expectEquals(song.playTo(0.5), song.toneOf(a4 + 3), "the wheel of channel 1 at full throw: two more");
            song.send(juce::MidiMessage::pitchWheel(1, 8192));
            expectEquals(song.playTo(0.7), song.toneOf(a4 + 1));
            expectEquals(song.playTo(2.1), silence, "the note ends where the clip ends it");
        }

        beginTest("As MPE, a pitch bend sensitivity a keyboard sends on one of the channels 2 to 16 leaves a clip's bends as written");
        {
            const auto controller = [](int channel, int number, int value) {
                return juce::MidiMessage::controllerEvent(channel, number, value);
            };
            Song song(engine);
            song.put(a4, 0.0, 4.0, 1.0);
            song.put(c5, 4.0, 2.0, 1.0);
            song.play();
            expectEquals(song.playTo(0.1), song.toneOf(a4 + 1));
            // What a keyboard set to channel 3 says of its wheel of two semitones, and to channel 2, the clip note's own
            for (int channel : {3, 2})
                for (const auto& message : {controller(channel, 101, 0), controller(channel, 100, 0), controller(channel, 6, 2),
                                            controller(channel, 38, 0)})
                    song.send(message);
            expectEquals(song.playTo(0.26), song.toneOf(a4 + 1), "the note that sounds stays a semitone up");
            expectEquals(song.playTo(2.26), song.toneOf(c5 + 1), "and the next one starts a semitone up");
        }

        beginTest("With MPE off in the instrument's state, the channel of a clip's note is an ordinary one");
        {
            Song song(engine);
            song.put(a4, 0.0, 4.0, 1.0);
            mpeOf(song).setStoredValue(false);
            song.play();
            expectEquals(song.playTo(0.26), song.toneOf(a4 + asOrdinary), "its wheel is read as one of two semitones");
            song.send(juce::MidiMessage::pitchWheel(1, 16383));
            expectEquals(song.playTo(0.5), song.toneOf(a4 + asOrdinary), "and the wheel of channel 1 is another channel's");
        }

        beginTest("The way the channels are read is saved with the project, and a project saved without it reads as MPE");
        {
            String withMpeOff, savedBefore;
            {
                Song song(engine);
                song.put(a4, 0.0, 4.0, 1.0);
                mpeOf(song).setStoredValue(false);
                withMpeOff = song.edit->state.toXmlString();

                auto file = juce::ValueTree::fromXml(withMpeOff);
                auto instrument = findInstrumentState(file);
                expect(instrument.isValid() && instrument.hasProperty(uZX::IDs::mpe));
                instrument.removeProperty(uZX::IDs::mpe, nullptr);
                savedBefore = file.toXmlString();
            }
            {
                Song song(engine, withMpeOff);
                expect(song.isWhole());
                if (! song.isWhole())
                    return;
                expect(! mpeOf(song).getStoredValue());
                song.play();
                expectEquals(song.playTo(0.26), song.toneOf(a4 + asOrdinary), "played as it was saved");
            }
            {
                Song song(engine, savedBefore);
                expect(song.isWhole());
                if (! song.isWhole())
                    return;
                expect(mpeOf(song).getStoredValue());
                song.play();
                expectEquals(song.playTo(0.26), song.toneOf(a4 + 1), "the clip's note at the pitch its bend gives it");
            }
        }

        beginTest("Every value of an instrument comes back with the project: its own, its layers', steps, modifiers and palette");
        {
            // Every value to another than the one it starts with
            const auto changeAll = [](auto& params) {
                int n = 0;
                params.visit([&](auto& value) {
                    using Type = std::decay_t<decltype(value.getStoredValue())>;
                    ++n;
                    if constexpr (std::is_same_v<Type, bool>)
                        value.setStoredValue(! value.definition.defaultValue);
                    else if constexpr (Util::EnumChoiceConcept<Type>)
                        value.setStoredValue(Type((value.definition.defaultValue.asUnderlying() + 1) % (int) Type::size()));
                    else
                        value.setStoredValue(static_cast<Type>(value.definition.valueRange.end * static_cast<Type>(9 - n % 5)
                                                               / static_cast<Type>(10)));
                });
            };
            const auto textOf = [](auto& params) {
                juce::StringArray text;
                params.visit([&](auto& value) {
                    text.add(value.definition.identifier + "=" + value.definition.valueToText(value.getStoredValue())
                             + "/" + value.definition.valueToText(value.getLiveValue()));
                });
                return text;
            };

            Song song(engine);
            auto& undo = song.edit->getUndoManager();
            auto& own = song.instrument->instrument;
            const auto fresh = textOf(own.oscParams);
            changeAll(own.oscParams);
            own.staticParams.mpe.setStoredValue(false);
            uZX::InstrumentLayers::add(own.state, 0, undo);
            const auto number = [](const juce::ValueTree& modifier) { return uZX::InstrumentModifiers::getNumber(modifier); };
            const auto adsr = uZX::InstrumentModifiers::add(own.state, uZX::modifierKinds[0], undo);
            const auto lfo = uZX::InstrumentModifiers::add(own.state, uZX::modifierKinds[1], undo);
            uZX::AdsrValues adsrValues;
            uZX::LfoValues lfoValues;
            auto adsrTree = adsr, lfoTree = lfo;
            adsrValues.referTo(adsrTree, nullptr);
            lfoValues.referTo(lfoTree, nullptr);
            changeAll(adsrValues);
            changeAll(lfoValues);
            for (const auto& parameter : {"envelopePitch", "envelopeShape", "pitchDepth"})
                uZX::InstrumentModifiers::addRoute(own.state, *uZX::InstrumentModifiers::findTarget(own.state, parameter), number(lfo), undo)
                    .setProperty(MoTool::IDs::scaledBy, number(adsr), nullptr);
            for (const auto& lane : uZX::stepLanes)
                uZX::InstrumentSteps::set(uZX::InstrumentLayers::getLayer(own.state, 1), lane,
                                          {.values = {lane.max, 1, 0}, .loopStart = 1, .loopEnd = 2, .framesPerStep = 3, .addUp = true}, &undo);
            TestHelpers::flushMessageQueue();
            const auto before = textOf(own.oscParams);
            for (int i = 0; i < fresh.size(); ++i)
                expect(before[i] != fresh[i], "changed: " + fresh[i]);
            song.instrument->addInstrument();
            const int slot = song.instrument->getShownSlot();
            expect(slot != InstrumentPalette::ownSlot);
            changeAll(song.toPsg->staticParams);
            changeAll(song.ay->staticParams);
            changeAll(song.ay->dynamicParams);
            TestHelpers::flushMessageQueue();
            const auto chip = textOf(song.ay->staticParams).joinIntoString("; ") + textOf(song.ay->dynamicParams).joinIntoString("; ");
            const auto notes = textOf(song.toPsg->staticParams).joinIntoString("; ");

            song.edit->flushState();
            Song reopened(engine, song.edit->state.toXmlString());
            expect(reopened.isWhole());
            if (! reopened.isWhole())
                return;
            expectEquals(textOf(reopened.instrument->instrument.oscParams).joinIntoString("\n"), before.joinIntoString("\n"));
            expectEquals(reopened.instrument->state.toXmlString(), song.instrument->state.toXmlString(), "and nothing else of it is written anew");
            expectEquals(InstrumentPalette::find(*reopened.edit, slot).toXmlString(), InstrumentPalette::find(*song.edit, slot).toXmlString());
            expectEquals(textOf(reopened.ay->staticParams).joinIntoString("; ") + textOf(reopened.ay->dynamicParams).joinIntoString("; "), chip);
            expectEquals(textOf(reopened.toPsg->staticParams).joinIntoString("; "), notes);
            for (tracktion::Plugin* plugin : std::initializer_list<tracktion::Plugin*> {reopened.instrument, reopened.toPsg, reopened.ay})
                plugin->restorePluginStateFromValueTree(plugin->state.createCopy());
            expectEquals(reopened.instrument->state.toXmlString(), song.instrument->state.toXmlString(), "nor when a preset is loaded");
            expectEquals(textOf(reopened.ay->staticParams).joinIntoString("; ") + textOf(reopened.ay->dynamicParams).joinIntoString("; "), chip);
            expectEquals(textOf(reopened.toPsg->staticParams).joinIntoString("; "), notes);
        }

        beginTest("A knob that was turned just before a save is in the file");
        {
            Song song(engine);
            const auto parameter = song.instrument->getAutomatableParameterByID("envelopePitch");
            expect(parameter != nullptr);
            if (parameter == nullptr)
                return;
            parameter->setParameter(-24.0f, sendNotification);
            song.edit->flushState();
            expectEquals((int) findInstrumentState(song.edit->state)[uZX::IDs::envelopePitch], -24);
        }

        beginTest("Changing the way the channels are read in playback silences what sounds, and is an undo step");
        {
            Song song(engine);
            song.put(a4, 0.0, 4.0, 1.0);
            song.put(c5, 4.0, 2.0);
            song.play();
            expectEquals(song.playTo(0.26), song.toneOf(a4 + 1));

            auto& undo = song.edit->getUndoManager();
            TestHelpers::flushMessageQueue();
            undo.beginNewTransaction();
            mpeOf(song).setStoredValue(false);
            expectEquals(song.playTo(0.4), silence, "the note that sounded");
            expectEquals(song.playTo(1.9), silence, "and it stays so to the note's end");
            expectEquals(song.playTo(2.26), song.toneOf(c5), "the clip's next note plays");

            expect(undo.undo());
            expect(mpeOf(song).getStoredValue(), "undone, the instrument reads MPE again");
            expectEquals(song.playTo(2.4), silence, "which ends what sounds as well");
            expect(undo.redo());
            expect(! mpeOf(song).getStoredValue());
        }

        beginTest("In Legato the notes of a clip that overlap are slurred, and those that only meet are not, in one clip or two");
        {
            Song song(engine);
            auto& p = song.instrument->instrument.oscParams;
            p.voiceMode.setStoredValue(uZX::VoiceMode::Legato);
            p.pitchDepth.setStoredValue(12.0f);  // an attack is an octave up for 0.1 s
            p.pitchHold.setStoredValue(0.1f);
            p.pitchDecay.setStoredValue(0.02f);
            auto second = tracktion::insertMIDIClip(
                *song.track, {tracktion::TimePosition::fromSeconds(8.0), tracktion::TimePosition::fromSeconds(10.0)});
            second->setMPEMode(true);
            second->getSequence().addNote(a4, {}, tracktion::BeatDuration::fromBeats(1.0), 100, 0, nullptr);
            song.put(a4, 0.0, 1.0);
            song.put(c5, 1.0, 1.0);      // 0.5 s: meets the one before
            song.put(a4, 1.875, 1.125);  // 0.9375 s: overlaps it
            song.put(c5, 15.0, 1.0);     // to the clip's end at 8 s, where the next clip's first note is
            song.settle();
            song.play();
            expectEquals(song.playTo(0.05), song.toneOf(a4 + 12));
            expectEquals(song.playTo(0.4), song.toneOf(a4));
            expectEquals(song.playTo(0.55), song.toneOf(c5 + 12), "a start");
            expectEquals(song.playTo(0.9), song.toneOf(c5));
            expectEquals(song.playTo(1.0), song.toneOf(a4), "a slur");
            expectEquals(song.playTo(1.6), silence);
            expectEquals(song.playTo(7.9), song.toneOf(c5));
            expectEquals(song.playTo(8.05), song.toneOf(a4 + 12), "a start, in the next clip");
            song.stop();
            song.play(0.95);
            expectEquals(song.playTo(0.98), song.toneOf(c5 + 12), "from inside the slur, the higher of the two");
            expectEquals(song.playTo(1.3), song.toneOf(a4), "until its end");
        }

        beginTest("With MPE off, a keyboard on any channel plays, and its pitch bend sensitivity sets the depth of its wheel");
        {
            const auto controller = [](int channel, int number, int value) {
                return juce::MidiMessage::controllerEvent(channel, number, value);
            };
            Song song(engine);
            song.put(c5, 6.0, 1.0);  // past what is played here: the engine asserts on playing an MPE clip of no notes
            mpeOf(song).setStoredValue(false);
            song.play();
            song.send(juce::MidiMessage::noteOn(3, a4, (juce::uint8) 100));
            expectEquals(song.playTo(0.1), song.toneOf(a4));
            song.send(juce::MidiMessage::pitchWheel(3, 16383));
            expectEquals(song.playTo(0.2), song.toneOf(a4 + 2), "two semitones at full throw");

            // The registered parameter 0: twelve semitones and no cents
            for (const auto& message : {controller(3, 101, 0), controller(3, 100, 0), controller(3, 6, 12), controller(3, 38, 0)})
                song.send(message);
            expectEquals(song.playTo(0.3), song.toneOf(a4 + 12), "an octave, the note that is held too");

            song.send(juce::MidiMessage::noteOn(7, c5, (juce::uint8) 100));
            song.send(juce::MidiMessage::pitchWheel(7, 16383));
            expectEquals(song.playTo(0.4), song.toneOf(a4 + 12) + "+" + song.toneOf(c5 + 2),
                         "the wheel of another channel bends its own note, by its own two semitones");
        }
    }
};

static ChipInstrumentPluginTests chipInstrumentPluginTests;

}  // namespace MoTool::Tests
