#include <JuceHeader.h>

#include "InstrumentPalette.h"

#include "Behavior.h"
#include "../controllers/EndEditedNotes.h"
#include "../controllers/SoundingNotesTestHelpers.h"
#include "../plugins/uZX/instrument/ChipInstrumentPlugin.h"
#include "../plugins/uZX/instrument/InstrumentLayers.h"

namespace MoTool::Tests {

using namespace SoundingNotes;
namespace Palette = InstrumentPalette;

/** The project's instruments: in the project, in what a clip's notes send, and in what the chip plays. At 120
    bpm: a beat is half a second. */
class InstrumentPaletteTests : public juce::UnitTest
{
public:
    InstrumentPaletteTests() : juce::UnitTest("InstrumentPalette", "MoTool") {}

    static constexpr int c4 = 60, e4 = 64, a4 = 69;

    static String slotsOf(const tracktion::Edit& edit) {
        StringArray slots;
        for (const auto& instrument : Palette::getInstruments(edit))
            slots.add(String(Palette::getSlot(instrument)) + " " + Palette::getName(instrument));
        return slots.joinIntoString(", ");
    }

    static tracktion::MidiNote& noteOf(Song& song, const juce::ValueTree& state) {
        return *song.clip->getSequence().getNoteFor(state);
    }
    static void give(Song& song, const juce::ValueTree& state, int slot) {
        Palette::setInstrument(*song.clip, noteOf(song, state), slot, song.undo());
    }

    /** An instrument that plays its notes some semitones up. */
    static int addShifted(Song& song, double semitones) {
        const int slot = Palette::add(*song.edit, song.instrument->instrument.oscParams.copyValues());
        Palette::find(*song.edit, slot).setProperty("tonePitch", semitones, nullptr);
        return slot;
    }

    /** A clip's sequence as "slot>key", note by note, each slot from the message in front of its note on. */
    static String selected(const Song& song, bool mpe, tracktion::MidiList::TimeBase base = tracktion::MidiList::TimeBase::seconds) {
        ExtEngineBehaviour behaviour;
        const auto sequence = behaviour.createPlaybackMidiSequence(song.clip->getSequence(), *song.clip, base, mpe);
        StringArray notes;
        for (int i = 0; i < sequence.getNumEvents(); ++i)
            if (const auto& on = sequence.getEventPointer(i)->message; on.isNoteOn()) {
                const auto& before = sequence.getEventPointer(jmax(0, i - 1))->message;
                const bool isSelector = before.isControllerOfType(Palette::selectorController)
                                        && before.getChannel() == on.getChannel();
                notes.add((isSelector ? String(before.getControllerValue()) : String("?")) + ">" + String(on.getNoteNumber()));
            }
        return notes.joinIntoString(" ");
    }

    void runTest() override {
        auto& engine = *tracktion::Engine::getEngines()[0];

        beginTest("Instruments take the lowest empty slot, and each change is one undo step");
        {
            Song song(engine);
            auto& edit = *song.edit;
            const auto sound = song.instrument->instrument.oscParams.copyValues();
            for (int expected : {1, 2, 3})
                expectEquals(Palette::add(edit, sound), expected);
            Palette::rename(edit, 2, " Bass ");
            Palette::rename(edit, 3, "  ");
            expectEquals(slotsOf(edit), String("1 Instrument 1, 2 Bass, 3 Instrument 3"));

            const auto note = song.put(a4, 0.0, 1.0), other = song.put(c4, 1.0, 1.0);
            song.undo().beginNewTransaction();
            give(song, note, 2);
            give(song, other, 3);
            Palette::setClipInstrument(*song.clip, 2);
            Palette::remove(edit, 2);
            expectEquals(slotsOf(edit), String("1 Instrument 1, 3 Instrument 3"));
            expectEquals(Palette::getClipInstrument(*song.clip), 0, "the clip that played it is off it");
            expectEquals(Palette::getInstrument(*song.clip, noteOf(song, note)), 0);
            expectEquals(Palette::getInstrument(*song.clip, noteOf(song, other)), 3);
            song.undo().undo();
            expectEquals(slotsOf(edit), String("1 Instrument 1, 2 Bass, 3 Instrument 3"));
            expectEquals(Palette::getClipInstrument(*song.clip), 2);
            expectEquals(Palette::getInstrument(*song.clip, noteOf(song, note)), 2);

            Palette::remove(edit, 1);
            expectEquals(Palette::add(edit, sound), 1);
            while (Palette::add(edit, sound) != Palette::ownSlot) {}
            expectEquals((int) Palette::getInstruments(edit).size(), 127, "and no more than there are slots");
        }

        beginTest("Every note on has its note's slot in front, on its channel");
        for (const bool mpe : {true, false}) {
            Song song(engine);
            // Added out of order: a chord of three slots, the same key again with another, and two that send nothing
            const auto later = song.put(c4, 2.0, 1.0);
            const auto low = song.put(c4, 0.0, 1.0), mid = song.put(e4, 0.0, 1.0), top = song.put(a4, 0.0, 1.0);
            if (mpe) {  // else it would end the other on its key, as any note does
                const auto muted = song.put(e4, 0.0, 1.0);
                noteOf(song, muted).setMute(true, nullptr);
                give(song, muted, 9);
            }
            give(song, later, 5);
            give(song, low, 1);
            give(song, top, 127);
            const auto notes = StringArray::fromTokens(selected(song, mpe), " ", {});
            expectEquals(notes[3], String("5>60"));
            for (const auto* expected : {"1>60", "0>64", "127>69"})
                expect(notes.contains(expected), String(expected) + " in " + notes.joinIntoString(" "));
            expectEquals(notes.size(), 4);

            Palette::setClipInstrument(*song.clip, 7);
            expect(selected(song, mpe).contains("7>64"), "a note without one plays the clip's");
            expect(selected(song, mpe).contains("1>60"), "a note's own goes before the clip's");
            give(song, mid, 7);
            expectEquals(noteOf(song, mid).getColour(), 0, "given the clip's, it has none of its own");
        }

        beginTest("A note keeps its slot where a groove, a quantisation or the clip's offset moves it, on any time base");
        {
            using TimeBase = tracktion::MidiList::TimeBase;
            Song song(engine);
            const auto grooves = engine.getGrooveTemplateManager().getTemplateNames();
            expect(! grooves.isEmpty());
            // Eighths on one key, a slot each
            for (int i = 0; i < 8; ++i)
                give(song, song.put(c4, 0.5 * i + 0.03, 0.4), i + 1);
            const String each("1>60 2>60 3>60 4>60 5>60 6>60 7>60 8>60");
            const auto check = [&](const String& what) {
                for (const auto base : {TimeBase::seconds, TimeBase::beats, TimeBase::beatsRaw})
                    for (const bool mpe : {true, false})
                        expectEquals(selected(song, mpe, base), each, what + (mpe ? ", MPE" : ""));
            };
            const auto secondStart = [&] {
                return ExtEngineBehaviour().createPlaybackMidiSequence(song.clip->getSequence(), *song.clip, TimeBase::beats, false)
                    .getEventTime(4);
            };
            check("as written");
            const double written = secondStart();
            bool moved = false;
            for (const auto& groove : grooves) {
                song.clip->setGrooveTemplate(groove);
                song.clip->setGrooveStrength(1.0f);
                moved = moved || std::abs(secondStart() - written) > 0.01;
                check(groove);
            }
            expect(moved, "a groove moves them");
            song.clip->setGrooveTemplate({});
            song.clip->getQuantisation().setType("1/2 beat");
            check("quantised");
            song.clip->setStart(tracktion::TimePosition::fromSeconds(1.0), false, true);
            check("the clip moved");
        }

        beginTest("A note plays its slot's instrument, whatever changes: the note's, the clip's, the instrument, and an undo");
        {
            Song song(engine);
            const EndEditedNotes restarter(*song.edit);
            const auto note = song.put(a4, 0.0, 4.0);
            const int up = addShifted(song, 12.0), down = addShifted(song, -12.0);
            const auto heard = [&](double from = 0.0) {
                song.settle();
                song.play(from);
                const auto tone = song.playTo(from + 0.3);
                song.stop();
                return tone;
            };
            expectEquals(heard(), song.toneOf(a4), "the device's own");
            song.undo().beginNewTransaction();
            give(song, note, up);
            expectEquals(heard(), song.toneOf(a4 + 12));
            expectEquals(heard(1.0), song.toneOf(a4 + 12), "from inside the note too");
            song.undo().undo();
            expectEquals(heard(), song.toneOf(a4));
            Palette::setClipInstrument(*song.clip, down);
            expectEquals(heard(), song.toneOf(a4 - 12));
            Palette::find(*song.edit, down).setProperty("tonePitch", -5.0, nullptr);
            expectEquals(heard(), song.toneOf(a4 - 5));
            Palette::remove(*song.edit, down);
            expectEquals(heard(), song.toneOf(a4));
            song.undo().undo();
            expectEquals(heard(), song.toneOf(a4 - 5));
        }

        beginTest("Each layer of an instrument plays on a chip channel of its own, the device's own and in a slot");
        {
            namespace Layers = uZX::InstrumentLayers;
            Song song(engine);
            auto& own = song.instrument->instrument;
            const auto note = song.put(a4, 0.0, 4.0);
            const auto heard = [&] {
                song.settle();
                song.play();
                const auto tones = song.playTo(0.3);
                song.stop();
                return tones;
            };
            const auto has = [&](const String& tones, std::initializer_list<int> keys) {
                bool all = tones.retainCharacters("+").length() == (int) keys.size() - 1;
                for (int key : keys)
                    all = all && StringArray::fromTokens(tones, "+", {}).contains(song.toneOf(key));
                expect(all, tones);
            };
            Layers::add(own.state, 0, song.undo());
            Layers::getAdded(own.state)[0].setProperty("tonePitch", 7.0, nullptr);
            has(heard(), {a4, a4 + 7});

            const auto newer = song.put(c4, 2.0, 2.0);
            song.settle();
            song.play();
            has(song.playTo(1.3), {c4, c4 + 7, a4});  // all of the newer note, and the older one's first layer
            song.stop();
            song.clip->getSequence().removeNote(noteOf(song, newer), nullptr);

            song.instrument->addInstrument();
            const int slot = song.instrument->getShownSlot();
            expectEquals(slot, 1);
            give(song, note, slot);
            auto inSlot = Palette::find(*song.edit, slot);
            expectEquals((int) Layers::getAdded(inSlot).size(), 1, "a copy has the layers");
            Layers::getAdded(inSlot)[0].setProperty("tonePitch", 4.0, nullptr);
            has(heard(), {a4, a4 + 4});
            Layers::add(inSlot, 0, song.undo());
            Layers::getAdded(inSlot)[1].setProperty("tonePitch", 12.0, nullptr);
            has(heard(), {a4, a4 + 4, a4 + 12});
            song.undo().undo();
            has(heard(), {a4, a4 + 4});
            Layers::remove(Layers::getAdded(inSlot)[0], song.undo());
            has(heard(), {a4});
            expectEquals((int) Layers::getAdded(own.state).size(), 1, "the device's own keeps its own");

            const auto reopened = tracktion::Edit::createEdit({engine, juce::ValueTree::fromXml(song.edit->state.toXmlString()),
                                                               tracktion::ProjectItemID::createNewID(tracktion::ProjectID(0))});
            for (auto* track : tracktion::getAudioTracks(*reopened))
                if (auto* device = uZX::findInstrument(*track)) {
                    expectEquals((int) device->instrument.soundFor(1).patch.numLayers, 1, "the slot's, which it shows");
                    device->showSlot(Palette::ownSlot);
                    expectEquals((int) device->instrument.soundFor(1).patch.numLayers, 2, "and its own");
                }
        }

        beginTest("A note in Mono ends those of its own instrument and no other's; a copy has the mode and the glide");
        {
            Song song(engine);
            auto& own = song.instrument->instrument.oscParams;
            own.voiceMode.setStoredValue(uZX::VoiceMode::Mono);
            own.glide.setStoredValue(0.1f);
            const int mono = Palette::add(*song.edit, song.instrument->instrument.copyInstrument());
            expectEquals(Palette::find(*song.edit, mono)["voiceMode"].toString(), song.instrument->state["voiceMode"].toString());
            expectWithinAbsoluteError((double) Palette::find(*song.edit, mono)["glide"], 0.1, 1.0e-6);
            const auto under = song.put(a4, 0.0, 4.0), first = song.put(c4, 0.0, 4.0), then = song.put(e4, 1.0, 1.0);
            give(song, first, mono);
            give(song, then, mono);
            juce::ignoreUnused(under);
            song.settle();
            song.play();
            const auto both = [&](int key, int other) {
                const auto tones = StringArray::fromTokens(song.sounding(), "+", {});
                expect(tones.size() == 2 && tones.contains(song.toneOf(key)) && tones.contains(song.toneOf(other)), song.sounding());
            };
            song.playTo(0.3);
            both(a4, c4);
            song.playTo(0.8);
            both(a4, e4);
            expectEquals(song.playTo(1.3), song.toneOf(a4));
        }

        beginTest("In playback a note given another instrument plays it from its next start");
        {
            Song song(engine);
            const EndEditedNotes restarter(*song.edit);
            song.put(a4, 0.0, 1.0);
            const auto next = song.put(a4, 2.0, 1.0);
            const int up = addShifted(song, 12.0);
            song.settle();
            song.play();
            expectEquals(song.playTo(0.26), song.toneOf(a4));
            give(song, next, up);
            song.settle();
            expectEquals(song.playTo(1.26), song.toneOf(a4 + 12));
        }

        beginTest("A note played by hand plays the instrument that is shown, and after a clip not the clip's last");
        {
            Song song(engine);
            const EndEditedNotes restarter(*song.edit);
            const int up = addShifted(song, 12.0), down = addShifted(song, -12.0);
            song.clip->setMPEMode(false);  // on channel 1, as a keyboard
            Palette::setClipInstrument(*song.clip, down);
            song.put(a4, 0.0, 1.0);
            song.settle();
            song.play();
            expectEquals(song.playTo(0.26), song.toneOf(a4 - 12));
            song.stop();
            song.instrument->showSlot(up);
            song.send(MidiMessage::noteOn(1, c4, (uint8) 100));
            song.processBlocks(20);
            expectEquals(song.sounding(), song.toneOf(c4 + 12));
        }

        beginTest("The palette, and which instrument each note and clip plays, come back with the project");
        {
            Song song(engine);
            const auto note = song.put(a4, 0.0, 1.0);
            song.put(c4, 1.0, 1.0);
            const int up = addShifted(song, 12.0), down = addShifted(song, -12.0);
            give(song, note, up);
            Palette::setClipInstrument(*song.clip, down);
            song.edit->flushState();
            const auto reopened = tracktion::Edit::createEdit({engine, juce::ValueTree::fromXml(song.edit->state.toXmlString()),
                                                               tracktion::ProjectItemID::createNewID(tracktion::ProjectID(0))});
            expectEquals(slotsOf(*reopened), slotsOf(*song.edit));
            expectWithinAbsoluteError((double) Palette::find(*reopened, up)["tonePitch"], 12.0, 1.0e-6);
            const auto* clip = dynamic_cast<tracktion::MidiClip*>(tracktion::findClipForID(*reopened, song.clip->itemID));
            expect(clip != nullptr);
            if (clip != nullptr) {
                expectEquals(Palette::getInstrument(*clip, *clip->getSequence().getNotes()[0]), up);
                expectEquals(Palette::getInstrument(*clip, *clip->getSequence().getNotes()[1]), down);
            }
        }
    }
};

static InstrumentPaletteTests instrumentPaletteTests;

}  // namespace MoTool::Tests
