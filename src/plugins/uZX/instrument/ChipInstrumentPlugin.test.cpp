#include <JuceHeader.h>

#include "ChipInstrumentPlugin.h"

#include "../aychip/AYPlugin.h"
#include "../notes_to_psg/NotesToPsgPlugin.h"
#include "../../../util/Helpers.h"
#include "../../../util/TestHelpers.h"

namespace MoTool::Tests {

/** μZX Instrument on a track: how it reads the channels of the MIDI it is played, by the tone the chip plays
    of a MIDI clip in MPE mode through the devices Add > MIDI Clip gives its track. Played as offline blocks,
    at 120 bpm: a beat is half a second. */
class ChipInstrumentPluginTests : public juce::UnitTest
{
public:
    ChipInstrumentPluginTests() : juce::UnitTest("ChipInstrumentPlugin", "MoTool") {}

    static tracktion::BeatPosition at(double beat) { return tracktion::BeatPosition::fromBeats(beat); }
    static tracktion::BeatDuration beats(double count) { return tracktion::BeatDuration::fromBeats(count); }
    static constexpr int a4 = 69, c5 = 72;

    /** A track with a MIDI clip in MPE mode and the devices that play it: new, or opened from a project's file. */
    struct Song
    {
        explicit Song(tracktion::Engine& e) : engine(e), edit(tracktion::Edit::createSingleTrackEdit(e)) {
            track = Helpers::addAndSelectAudioTrack(*edit, selection);
            clip = Helpers::addMidiClip(*edit, selection);
            TestHelpers::flushMessageQueue();
            findDevices();
        }
        Song(tracktion::Engine& e, const String& fileXml)
            : engine(e),
              edit(tracktion::Edit::createEdit({e, juce::ValueTree::fromXml(fileXml),
                                                tracktion::ProjectItemID::createNewID(tracktion::ProjectID(0))})) {
            for (auto* candidate : tracktion::getAudioTracks(*edit))
                if (candidate->pluginList.findFirstPluginOfType<uZX::ChipInstrumentPlugin>() != nullptr)
                    track = candidate;
            if (track != nullptr)
                for (auto* candidate : track->getClips())
                    if (auto* midi = dynamic_cast<tracktion::MidiClip*>(candidate))
                        clip = midi;
            TestHelpers::flushMessageQueue();
            findDevices();
        }
        ~Song() {
            edit->getTransport().stop(false, false);
            TestHelpers::processBlocks(engine, 4);
        }

        void findDevices() {
            if (track == nullptr)
                return;
            instrument = track->pluginList.findFirstPluginOfType<uZX::ChipInstrumentPlugin>();
            toPsg = track->pluginList.findFirstPluginOfType<uZX::NotesToPsgPlugin>();
            ay = track->pluginList.findFirstPluginOfType<uZX::AYChipPlugin>();
        }
        bool isWhole() const { return clip != nullptr && instrument != nullptr && toPsg != nullptr && ay != nullptr; }

        /** The project as its file would hold it. */
        String toFileXml() const { return edit->state.toXmlString(); }
        /** The state of its μZX Instrument in such a file. */
        static juce::ValueTree findInstrumentState(const juce::ValueTree& tree) {
            if (tree.hasType(tracktion::IDs::PLUGIN)
                && tree[tracktion::IDs::type].toString() == uZX::ChipInstrumentPlugin::xmlTypeName)
                return tree;
            for (const auto& child : tree)
                if (const auto found = findInstrumentState(child); found.isValid())
                    return found;
            return {};
        }

        auto& mpe() const { return instrument->instrument.staticParams.mpe; }

        /** A note of the clip, bent by semitones from its key as the clip holds a note's bend. */
        void put(int key, double start, double length, double bend = 0.0) {
            auto* note = clip->getSequence().addNote(key, at(start), beats(length), 100, 0, nullptr);
            if (! exactlyEqual(bend, 0.0))
                note->state.setProperty(tracktion::IDs::bend, bend, nullptr);
        }
        /** The tone periods the chip plays now, lowest channel first: "252", "252+212", "-" for silence. */
        String sounding() const {
            const auto registers = ay->getChipRegisters();
            StringArray periods;
            for (size_t channel = 0; channel < 3; ++channel)
                if (registers.getVolume(channel) > 0 && registers.getToneOn(channel))
                    periods.add(String(static_cast<int>(registers.getTonePeriod(channel))));
            return periods.isEmpty() ? String("-") : periods.joinIntoString("+");
        }
        /** The tone period of a pitch in keys, which need not be a whole one. */
        String periodOf(double pitch) const {
            return String(toPsg->getTuningSystem().midiNoteToPeriod(pitch, TuningSystem::PeriodMode::Tone));
        }
        double position() const { return edit->getTransport().getCurrentPlaybackContext()->getPosition().inSeconds(); }
        /** Plays on to a time, and says what sounds there. */
        String playTo(double seconds) {
            while (position() < seconds)
                TestHelpers::processBlocks(engine, 1);
            return sounding();
        }
        /** Starts playback from the top. */
        void play() {
            TestHelpers::flushMessageQueue();
            engine.getDeviceManager().dispatchPendingUpdates();
            edit->dispatchPendingUpdatesSynchronously();
            auto& transport = edit->getTransport();
            transport.setPosition(tracktion::TimePosition());
            transport.play(false);
        }
        /** What a keyboard on the track's input sends. */
        void send(const juce::MidiMessage& message) { track->injectLiveMidiMessage(message, {}); }

        tracktion::Engine& engine;
        std::unique_ptr<tracktion::Edit> edit;
        tracktion::SelectionManager selection {engine};
        tracktion::AudioTrack* track = nullptr;
        tracktion::MidiClip::Ptr clip;
        uZX::ChipInstrumentPlugin* instrument = nullptr;
        uZX::NotesToPsgPlugin* toPsg = nullptr;
        uZX::AYChipPlugin* ay = nullptr;
    };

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
            expect(song.mpe().getStoredValue(), "a new instrument reads its channels as MPE");
            song.put(a4, 0.0, 4.0, 1.0);
            song.play();
            expectEquals(song.playTo(0.26), song.periodOf(a4 + 1), "a semitone up");
            expect(song.periodOf(a4 + 1) != song.periodOf(a4 + asOrdinary), "which the chip can tell from next to none");

            song.send(juce::MidiMessage::pitchWheel(1, 16383));
            expectEquals(song.playTo(0.5), song.periodOf(a4 + 3), "the wheel of channel 1 at full throw: two more");
            song.send(juce::MidiMessage::pitchWheel(1, 8192));
            expectEquals(song.playTo(0.7), song.periodOf(a4 + 1));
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
            expectEquals(song.playTo(0.1), song.periodOf(a4 + 1));
            // What a keyboard set to channel 3 says of its wheel of two semitones, and to channel 2, the clip note's own
            for (int channel : {3, 2})
                for (const auto& message : {controller(channel, 101, 0), controller(channel, 100, 0), controller(channel, 6, 2),
                                            controller(channel, 38, 0)})
                    song.send(message);
            expectEquals(song.playTo(0.26), song.periodOf(a4 + 1), "the note that sounds stays a semitone up");
            expectEquals(song.playTo(2.26), song.periodOf(c5 + 1), "and the next one starts a semitone up");
        }

        beginTest("With MPE off in the instrument's state, the channel of a clip's note is an ordinary one");
        {
            Song song(engine);
            song.put(a4, 0.0, 4.0, 1.0);
            song.mpe().setStoredValue(false);
            song.play();
            expectEquals(song.playTo(0.26), song.periodOf(a4 + asOrdinary), "its wheel is read as one of two semitones");
            song.send(juce::MidiMessage::pitchWheel(1, 16383));
            expectEquals(song.playTo(0.5), song.periodOf(a4 + asOrdinary), "and the wheel of channel 1 is another channel's");
        }

        beginTest("The way the channels are read is saved with the project, and a project saved without it reads as MPE");
        {
            String withMpeOff, savedBefore;
            {
                Song song(engine);
                song.put(a4, 0.0, 4.0, 1.0);
                song.mpe().setStoredValue(false);
                withMpeOff = song.toFileXml();

                auto file = juce::ValueTree::fromXml(withMpeOff);
                auto instrument = Song::findInstrumentState(file);
                expect(instrument.isValid() && instrument.hasProperty(uZX::IDs::mpe));
                instrument.removeProperty(uZX::IDs::mpe, nullptr);
                savedBefore = file.toXmlString();
            }
            {
                Song song(engine, withMpeOff);
                expect(song.isWhole());
                if (! song.isWhole())
                    return;
                expect(! song.mpe().getStoredValue());
                song.play();
                expectEquals(song.playTo(0.26), song.periodOf(a4 + asOrdinary), "played as it was saved");
            }
            {
                Song song(engine, savedBefore);
                expect(song.isWhole());
                if (! song.isWhole())
                    return;
                expect(song.mpe().getStoredValue());
                song.play();
                expectEquals(song.playTo(0.26), song.periodOf(a4 + 1), "the clip's note at the pitch its bend gives it");
            }
        }

        beginTest("Changing the way the channels are read in playback silences what sounds, and is an undo step");
        {
            Song song(engine);
            song.put(a4, 0.0, 4.0, 1.0);
            song.put(c5, 4.0, 2.0);
            song.play();
            expectEquals(song.playTo(0.26), song.periodOf(a4 + 1));

            auto& undo = song.edit->getUndoManager();
            TestHelpers::flushMessageQueue();
            undo.beginNewTransaction();
            song.mpe().setStoredValue(false);
            expectEquals(song.playTo(0.4), silence, "the note that sounded");
            expectEquals(song.playTo(1.9), silence, "and it stays so to the note's end");
            expectEquals(song.playTo(2.26), song.periodOf(c5), "the clip's next note plays");

            expect(undo.undo());
            expect(song.mpe().getStoredValue(), "undone, the instrument reads MPE again");
            expectEquals(song.playTo(2.4), silence, "which ends what sounds as well");
            expect(undo.redo());
            expect(! song.mpe().getStoredValue());
        }

        beginTest("With MPE off, a keyboard on any channel plays, and its pitch bend sensitivity sets the depth of its wheel");
        {
            const auto controller = [](int channel, int number, int value) {
                return juce::MidiMessage::controllerEvent(channel, number, value);
            };
            Song song(engine);
            song.put(c5, 6.0, 1.0);  // past what is played here: the engine asserts on playing an MPE clip of no notes
            song.mpe().setStoredValue(false);
            song.play();
            song.send(juce::MidiMessage::noteOn(3, a4, (juce::uint8) 100));
            expectEquals(song.playTo(0.1), song.periodOf(a4));
            song.send(juce::MidiMessage::pitchWheel(3, 16383));
            expectEquals(song.playTo(0.2), song.periodOf(a4 + 2), "two semitones at full throw");

            // The registered parameter 0: twelve semitones and no cents
            for (const auto& message : {controller(3, 101, 0), controller(3, 100, 0), controller(3, 6, 12), controller(3, 38, 0)})
                song.send(message);
            expectEquals(song.playTo(0.3), song.periodOf(a4 + 12), "an octave, the note that is held too");

            song.send(juce::MidiMessage::noteOn(7, c5, (juce::uint8) 100));
            song.send(juce::MidiMessage::pitchWheel(7, 16383));
            expectEquals(song.playTo(0.4), song.periodOf(a4 + 12) + "+" + song.periodOf(c5 + 2),
                         "the wheel of another channel bends its own note, by its own two semitones");
        }
    }
};

static ChipInstrumentPluginTests chipInstrumentPluginTests;

}  // namespace MoTool::Tests
