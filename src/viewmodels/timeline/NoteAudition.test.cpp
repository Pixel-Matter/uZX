#include <JuceHeader.h>

#include "NoteAudition.h"

#include "../../plugins/uZX/aychip/AYPlugin.h"
#include "../../plugins/uZX/notes_to_psg/NotesToPsgPlugin.h"
#include "../../util/Helpers.h"
#include "../../util/TestHelpers.h"

namespace MoTool::Tests {

/** A note tried by hand: what a track is sent for it, and what the chip plays of it. */
class NoteAuditionTests : public juce::UnitTest
{
public:
    NoteAuditionTests() : juce::UnitTest("NoteAudition", "MoTool") {}

    void runTest() override {
        using namespace tracktion::literals;
        auto& engine = *tracktion::Engine::getEngines()[0];
        const tracktion::MidiChannel one(1), five(5);

        beginTest("A note is struck on its track and channel, and ended on the same");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            auto* track = tracktion::getAudioTracks(*edit)[0];
            TestHelpers::LiveNotes live(*track);
            NoteAudition audition;
            expect(! audition.isPlaying());
            audition.stop();
            audition.stopSoon();
            expectEquals(live.take(), String(), "nothing sounds: nothing to end");

            audition.play(*track, five, 64, 90);
            expectEquals(live.take(), String("on 64 ch5 v90"));
            expect(audition.isPlaying());
            audition.stop();
            expectEquals(live.take(), String("off 64 ch5"), "ended on the channel it was struck on");
            expect(! audition.isPlaying());
            audition.stop();
            expectEquals(live.take(), String(), "and only once");

            // Channel 1 is where a clip's note is tried
            expect(NoteAudition::getLiveChannel() == one);
            audition.play(*track, NoteAudition::getLiveChannel(), 60, 100);
            expectEquals(live.take(), String("on 60 ch1 v100"));
            audition.stop();
            expectEquals(live.take(), String("off 60 ch1"));

            // What is no key or no channel is not struck
            audition.play(*track, one, 128, 100);
            audition.play(*track, one, -1, 100);
            audition.play(*track, {}, 60, 100);
            expect(! audition.isPlaying());
            expectEquals(live.take(), String());
            audition.play(*track, one, 127, 300);
            expectEquals(live.take(), String("on 127 ch1 v127"), "a velocity is at most 127");
            audition.play(*track, one, 0, 0);
            expectEquals(live.take(), String("off 127 ch1, on 0 ch1 v1"), "and at least 1: at 0 it would be a note's end");
            audition.stop();
            live.take();
        }

        beginTest("One note at a time: another key ends the one that sounds, and the same key sounds on");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            auto* track = tracktion::getAudioTracks(*edit)[0];
            auto* other = edit->insertNewAudioTrack(tracktion::TrackInsertPoint::getEndOfTracks(*edit), nullptr).get();
            TestHelpers::LiveNotes live(*track), liveOther(*other);
            NoteAudition audition;
            audition.play(*track, one, 60, 100);
            live.take();
            audition.play(*track, one, 60, 100);
            audition.play(*track, one, 60, 40);
            expectEquals(live.take(), String(), "the key that sounds is not struck again");
            audition.play(*track, one, 62, 100);
            expectEquals(live.take(), String("off 60 ch1, on 62 ch1 v100"), "the old key ends before the new one starts");
            audition.play(*track, five, 62, 100);
            expectEquals(live.take(), String("off 62 ch1, on 62 ch5 v100"), "another channel is another note");
            audition.play(*other, five, 62, 100);
            expectEquals(live.take(), String("off 62 ch5"), "ended on the track it sounded on");
            expectEquals(liveOther.take(), String("on 62 ch5 v100"), "and struck on the other");
            audition.stop();
            expectEquals(liveOther.take(), String("off 62 ch5"));
            expectEquals(live.take(), String());
        }

        beginTest("A note ends when its audition goes, and a track that is gone is left alone");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            auto* track = tracktion::getAudioTracks(*edit)[0];
            {
                TestHelpers::LiveNotes live(*track);
                {
                    NoteAudition audition;
                    audition.play(*track, one, 60, 100);
                    live.take();
                }
                expectEquals(live.take(), String("off 60 ch1"), "ended by the destructor");
            }
            auto* doomed = edit->insertNewAudioTrack(tracktion::TrackInsertPoint::getEndOfTracks(*edit), nullptr).get();
            TestHelpers::LiveNotes live(*track);
            NoteAudition audition;
            audition.play(*doomed, one, 60, 100);
            edit->deleteTrack(doomed);
            TestHelpers::flushMessageQueue();
            audition.stopSoon();
            audition.stop();
            audition.play(*track, one, 62, 100);
            expectEquals(live.take(), String("on 62 ch1 v100"), "the next note sounds");
            audition.stop();
            live.take();
        }

        beginTest("A note that is to stop soon stops a moment later, unless it is struck or stopped before");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            auto* track = tracktion::getAudioTracks(*edit)[0];
            TestHelpers::LiveNotes live(*track);
            NoteAudition audition;
            const auto waitFor = [](int ms) { MessageManager::getInstance()->runDispatchLoopUntil(ms); };
            const auto untilSilent = [&] {
                for (int i = 0; i < 100 && audition.isPlaying(); ++i)
                    waitFor(NoteAudition::moment / 5);
                return ! audition.isPlaying();
            };
            expect(NoteAudition::moment >= 100 && NoteAudition::moment <= 1000, "a moment a note can be heard in");

            // A timer of the test's own marks a time before the stop that is to come, and says whether the note
            // was heard then. No clock is read: JUCE counts its timers down together and calls them in the order
            // they come to their ends, so a timer started before a longer one is called first on any machine,
            // also one that stands still for a while. A timer may come up to 100 ms early, and they all do
            struct Mark final : private Timer
            {
                explicit Mark(const NoteAudition& tried) : audition(tried) {}

                void startIn(int ms) {
                    came = heard = false;
                    startTimer(ms);
                }

                void timerCallback() override {
                    stopTimer();
                    came = true;
                    heard = audition.isPlaying();
                }

                const NoteAudition& audition;
                bool came = false, heard = false;
            };
            Mark mark(audition);

            audition.play(*track, one, 60, 100);
            mark.startIn(NoteAudition::moment / 2);
            audition.stopSoon();
            expectEquals(live.take(), String("on 60 ch1 v100"), "not at once");
            expect(untilSilent(), "it stops by itself");
            expect(mark.came && mark.heard, "a moment later, and no sooner: half a moment on it was heard still");
            expectEquals(live.take(), String("off 60 ch1"));

            // Struck again within the moment, the key is held: the stop that was to come does not
            audition.play(*track, one, 60, 100);
            audition.stopSoon();
            audition.play(*track, one, 60, 100);
            waitFor(NoteAudition::moment * 2);
            expect(audition.isPlaying(), "the same key, held now");
            expectEquals(live.take(), String("on 60 ch1 v100"));
            audition.stopSoon();
            audition.play(*track, one, 62, 100);
            waitFor(NoteAudition::moment * 2);
            expect(audition.isPlaying(), "another key, held too");
            expectEquals(live.take(), String("off 60 ch1, on 62 ch1 v100"));

            // Stopped within the moment, nothing more comes
            audition.stopSoon();
            audition.stop();
            expectEquals(live.take(), String("off 62 ch1"));
            waitFor(NoteAudition::moment * 2);
            expectEquals(live.take(), String());

            // A moment starts again with each call: the stop comes a whole moment after the last
            audition.play(*track, one, 64, 100);
            audition.stopSoon();
            waitFor(NoteAudition::moment * 3 / 5);
            if (audition.isPlaying()) {
                // Most of the first moment is over: a mark nearly a whole one off is past its stop
                mark.startIn(NoteAudition::moment * 9 / 10);
                audition.stopSoon();
                expect(untilSilent());
                expect(mark.came && mark.heard, "the second call put the stop off");
            } else {
                logMessage("the first moment was over before the second call: not checked");
            }
            expect(untilSilent());
            expectEquals(live.take(), String("on 64 ch1 v100, off 64 ch1"));
        }

        beginTest("With the transport stopped the chip plays a tried note, and in playback the clip's notes go on beside it");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selection(engine);
            auto* track = Helpers::addAndSelectAudioTrack(*edit, selection);
            const auto clip = Helpers::addMidiClip(*edit, selection);  // in MPE mode, with the devices that play it
            TestHelpers::flushMessageQueue();
            auto* ay = track->pluginList.findFirstPluginOfType<uZX::AYChipPlugin>();
            auto* toPsg = track->pluginList.findFirstPluginOfType<uZX::NotesToPsgPlugin>();
            expect(clip != nullptr && ay != nullptr && toPsg != nullptr);
            if (clip == nullptr || ay == nullptr || toPsg == nullptr)
                return;
            // The tone periods the chip plays now, lowest channel first: "252", "252+212", "-" for silence
            const auto sounding = [&] {
                const auto registers = ay->getChipRegisters();
                StringArray periods;
                for (size_t channel = 0; channel < 3; ++channel)
                    if (registers.getVolume(channel) > 0 && registers.getToneOn(channel))
                        periods.add(String(static_cast<int>(registers.getTonePeriod(channel))));
                return periods.isEmpty() ? String("-") : periods.joinIntoString("+");
            };
            const auto periodOf = [&](int key) {
                return String(toPsg->getTuningSystem().midiNoteToPeriod(key, TuningSystem::PeriodMode::Tone));
            };
            const auto after = [&](int blocks) {
                TestHelpers::processBlocks(engine, blocks);
                return sounding();
            };
            const int a4 = 69, c5 = 72;
            const auto live = NoteAudition::getLiveChannel();

            // As the app has its edits: a playback context while stopped
            auto& transport = edit->getTransport();
            edit->playInStopEnabled = true;
            transport.ensureContextAllocated();
            engine.getDeviceManager().dispatchPendingUpdates();
            edit->dispatchPendingUpdatesSynchronously();
            NoteAudition audition;
            expectEquals(after(8), String("-"));
            audition.play(*track, live, a4, 100);
            expectEquals(after(8), periodOf(a4), "stopped, the note is heard at its key's pitch");
            audition.play(*track, live, c5, 100);
            expectEquals(after(8), periodOf(c5), "another key: only that one");
            audition.stop();
            expectEquals(after(8), String("-"), "and its end is silence");

            // A note written while a tried one sounds has the playback graph built again: the tried note sounds
            // on, and its end is still its end
            audition.play(*track, live, c5, 100);
            expectEquals(after(8), periodOf(c5));
            clip->getSequence().addNote(a4, tracktion::BeatPosition(), tracktion::BeatDuration::fromBeats(4.0), 100, 0,
                                        &edit->getUndoManager());
            TestHelpers::flushMessageQueue();
            engine.getDeviceManager().dispatchPendingUpdates();
            edit->dispatchPendingUpdatesSynchronously();
            expectEquals(after(8), periodOf(c5), "through a note write");
            audition.stop();
            expectEquals(after(8), String("-"), "and ended after it");

            // In playback the clip plays that A4 for four beats, to 2 s at 120 bpm
            const auto position = [&] { return transport.getCurrentPlaybackContext()->getPosition().inSeconds(); };
            const auto playTo = [&](double seconds) {
                while (position() < seconds)
                    TestHelpers::processBlocks(engine, 1);
                return sounding();
            };
            for (const int tried : {c5, a4}) {
                transport.setPosition(0_tp);
                transport.play(false);
                expectEquals(playTo(0.25), periodOf(a4), "the clip's note");
                audition.play(*track, live, tried, 100);
                expectEquals(playTo(0.5), periodOf(a4) + "+" + periodOf(tried), "and the tried one beside it");
                audition.stop();
                expectEquals(playTo(0.75), periodOf(a4), "the clip's note sounds on when the tried one ends: key " + String(tried));
                expectEquals(playTo(1.9), periodOf(a4), "to its end");
                expectEquals(playTo(2.1), String("-"), "where it ends, as it would have");
                transport.stop(false, false);
                TestHelpers::processBlocks(engine, 8);
            }
        }
    }
};

static NoteAuditionTests noteAuditionTests;

}  // namespace MoTool::Tests
