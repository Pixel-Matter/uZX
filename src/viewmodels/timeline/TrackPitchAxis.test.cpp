#include <JuceHeader.h>

#include "TrackPitchAxis.h"

#include "../../models/PsgClip.h"
#include "../../models/tuning/ProjectTuning.h"
#include "../../plugins/uZX/aychip/AYPlugin.h"
#include "../../util/Helpers.h"
#include "../../util/TestHelpers.h"

namespace MoTool::Tests {

/** A track row's pitch axis: the range and lanes its clips and keys column share. */
class TrackPitchAxisTests : public juce::UnitTest
{
public:
    TrackPitchAxisTests() : juce::UnitTest("TrackPitchAxis", "MoTool") {}

    /** A clip playing these PT #1 notes on channel A, ten frames each. */
    static PsgClip::Ptr insertNotes(te::AudioTrack& track, std::initializer_list<int> notes, double startSec = 0.0) {
        const auto& grid = getBuiltinPeriodGrid(BuiltinTuningType::CustomPT_1_ST);
        uZX::PsgData data {{}, {50.0, 1}};
        for (const int note : notes) {
            const int period = std::find_if(grid.begin(), grid.end(), [=](auto& e) { return e.second == note; })->first;
            data.frames.push_back({{uZX::PsgRegType::VolumeA, 12},
                                   {uZX::PsgRegType::TonePeriodFineA, static_cast<uint8_t>(period & 0xff)},
                                   {uZX::PsgRegType::TonePeriodCoarseA, static_cast<uint8_t>(period >> 8)}});
            for (int i = 0; i < 9; ++i)
                data.frames.push_back({});
        }
        const auto length = te::TimeDuration::fromSeconds(data.getLengthSeconds());
        return PsgClip::insertTo(track, data, {{te::TimePosition::fromSeconds(startSec), length}, {}}, "notes");
    }

    static bool sameRange(Range<float> a, Range<float> b) {
        return exactlyEqual(a.getStart(), b.getStart()) && exactlyEqual(a.getEnd(), b.getEnd());
    }

    static std::vector<int> notesOf(const std::vector<NoteLane>& lanes) {
        std::vector<int> notes;
        for (const auto& lane : lanes)
            notes.push_back(lane.note);
        return notes;
    }

    void runTest() override {
        auto& engine = *te::Engine::getEngines()[0];
        const std::initializer_list<int> aMinor {57, 59, 60, 62, 64, 65, 67, 69}, high {81, 83, 84, 86, 88, 89, 91, 93};

        beginTest("A track without PSG clips has no lanes");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            TrackPitchAxis axis(*te::getAudioTracks(*edit)[0]);
            expect(axis.getLanes().empty());
            expect(sameRange(axis.getPitchRange(), {0.0f, 1.0f}));
        }

        beginTest("One clip: its range, and the lanes of its tuning");
        auto edit = te::Edit::createSingleTrackEdit(engine);
        auto& track = *te::getAudioTracks(*edit)[0];
        auto low = insertNotes(track, aMinor);
        TrackPitchAxis axis(track);
        int changes = 0;
        axis.onChange = [&changes] { ++changes; };
        expect(sameRange(axis.getPitchRange(), low->getPitchRange()));
        expect(notesOf(axis.getLanes()) == notesOf(makeNoteLanes(low->getTuning().grid)));

        // Each step changes one thing the axis is read from, and says whether the axis must differ after it
        int revision = axis.getRevision();
        const auto expectAdvances = [&](const String& what) {
            expectGreaterThan(axis.getRevision(), revision, what);
            revision = axis.getRevision();
        };

        beginTest("Two clips: the union of their ranges");
        auto second = insertNotes(track, high, 10.0);
        expectAdvances("a clip was added");
        expect(sameRange(axis.getPitchRange(), low->getPitchRange().getUnionWith(second->getPitchRange())));

        beginTest("A clip that draws no note leaves the range alone");
        uZX::PsgData silence {{}, {50.0, 1}};
        silence.frames.resize(20);
        const te::ClipPosition later {{te::TimePosition::fromSeconds(20.0), te::TimeDuration::fromSeconds(0.4)}, {}};
        auto silent = PsgClip::insertTo(track, silence, later, "silent");
        expect(! silent->hasPitches());
        expect(sameRange(axis.getPitchRange(), low->getPitchRange().getUnionWith(second->getPitchRange())));
        silent->removeFromParent();

        beginTest("Clips with the same table: theirs, whatever their keys");
        low->chooseTuningTable(BuiltinTuningType::CustomPT_1_ST);
        second->chooseTuningTable(BuiltinTuningType::CustomPT_1_ST);
        low->chooseKey({Scale::Tonic(9), Scale::ScaleType::AeolianOrMinor});
        second->chooseKey({Scale::Tonic(4), Scale::ScaleType::AeolianOrMinor});
        const auto pt1Lanes = notesOf(makeNoteLanes(getBuiltinPeriodGrid(BuiltinTuningType::CustomPT_1_ST)));
        expect(notesOf(axis.getLanes()) == pt1Lanes, "A minor and E minor agree on PT #1");
        revision = axis.getRevision();

        beginTest("Keys that differ: the row has none, however they change");
        expect(! axis.getKey().has_value(), "A minor and E minor");
        second->chooseKey({Scale::Tonic(7), Scale::ScaleType::IonianOrMajor});
        expectEquals(axis.getRevision(), revision);
        expect(notesOf(axis.getLanes()) == pt1Lanes);
        expect(! axis.getKey().has_value(), "A minor and G major");

        beginTest("Keys that agree: the row's");
        second->chooseKey({Scale::Tonic(9), Scale::ScaleType::AeolianOrMinor});
        expectAdvances("both in A minor");
        expect(axis.getKey() && axis.getKey()->tonic == Scale::Tonic(9) && axis.getKey()->scale == Scale::ScaleType::AeolianOrMinor);
        expect(notesOf(axis.getLanes()) == pt1Lanes, "the lanes as they were");
        second->chooseKey({Scale::Tonic(9), Scale::ScaleType::Dorian});
        expectAdvances("one tonic, two scales");
        expect(! axis.getKey().has_value(), "A minor and A Dorian are two keys");
        low->chooseKey({Scale::Tonic(9), Scale::ScaleType::Dorian});
        expectAdvances("both in A Dorian");
        expect(axis.getKey() && axis.getKey()->scale == Scale::ScaleType::Dorian);
        low->chooseKey({Scale::Tonic(9), Scale::ScaleType::AeolianOrMinor});
        second->chooseKey({Scale::Tonic(7), Scale::ScaleType::IonianOrMajor});
        expectAdvances("apart again");
        expect(! axis.getKey().has_value());

        beginTest("Clips that disagree: the project's tuning, at the clock of the track's chip");
        Helpers::setProjectTuning(*edit, {BuiltinTuningType::EqualTemperament, 440.0, Scale::Tonic::D, Scale::ScaleType::IonianOrMajor});
        auto& chip = Helpers::ensureAYPluginOnTrack(track);
        chip.staticParams.chipClock.setStoredValue(1.75);
        revision = axis.getRevision();
        second->chooseTuningTable(BuiltinTuningType::CustomPT_2_ASM);
        expectAdvances("a clip's table changed");
        const auto project = Helpers::getProjectTuning(*edit);
        const auto lanesAt = [&](double clock) { return makeNoteLanes(project.makePeriodGrid(clock)); };
        expectWithinAbsoluteError(axis.getLanes()[40].lo, lanesAt(1.75e6)[40].lo, 1.0e-6f);
        Helpers::setProjectTuning(*edit, {BuiltinTuningType::EqualTemperament, 440.0, Scale::Tonic::E, Scale::ScaleType::AeolianOrMinor});
        expectEquals(axis.getRevision(), revision, "the project's key alone moves no equal-tempered lane");

        beginTest("The revision advances when the project's tuning or the chip's clock changes");
        chip.staticParams.chipClock.setStoredValue(2.0);
        expectAdvances("the chip's clock changed");
        expectWithinAbsoluteError(axis.getLanes()[40].lo, lanesAt(2.0e6)[40].lo, 1.0e-6f);
        edit->getUndoManager().beginNewTransaction();
        Helpers::setProjectTuning(*edit, {BuiltinTuningType::EqualTemperament, 432.0, Scale::Tonic::E, Scale::ScaleType::AeolianOrMinor});
        expectAdvances("the project's tuning changed");
        edit->getUndoManager().undo();
        expectAdvances("and was undone");
        expectWithinAbsoluteError(axis.getLanes()[40].lo, lanesAt(2.0e6)[40].lo, 1.0e-6f);

        beginTest("The revision advances when a clip's data changes, or a clip leaves the track");
        second->getPsg().getFrames().getFirst()->state.setProperty(IDs::pa, 4000, nullptr);  // a far lower note
        expectAdvances("a clip's data changed");
        expectLessThan(axis.getPitchRange().getStart(), low->getPitchRange().getStart());
        second->removeFromParent();
        expectAdvances("a clip was removed");
        expect(sameRange(axis.getPitchRange(), low->getPitchRange()));
        expect(notesOf(axis.getLanes()) == pt1Lanes, "the clip left is alone: its own tuning again");
        const int settled = axis.getRevision();
        edit->getTransport().setPosition(te::TimePosition::fromSeconds(1.0));
        expectEquals(axis.getRevision(), settled, "moving the playhead changes nothing");

        beginTest("Listeners hear of any number of changes once");
        TestHelpers::flushMessageQueue();
        changes = 0;
        low->chooseKey({Scale::Tonic(0), Scale::ScaleType::IonianOrMajor});
        low->chooseTuningTable(BuiltinTuningType::CustomPT_2_ASM);
        TestHelpers::flushMessageQueue();
        expectEquals(changes, 1);
        edit->getTransport().setPosition(te::TimePosition::fromSeconds(2.0));
        TestHelpers::flushMessageQueue();
        expectEquals(changes, 1, "and not of what leaves the axis as it was");

        beginTest("A clip moved to another track takes its notes to that track's axis");
        auto* other = edit->insertNewAudioTrack(te::TrackInsertPoint::getEndOfTracks(*edit), nullptr).get();
        TrackPitchAxis otherAxis(*other);
        expect(otherAxis.getLanes().empty());
        revision = axis.getRevision();
        low->moveTo(*other);
        expectAdvances("its clip left");
        expect(axis.getLanes().empty() && ! otherAxis.getLanes().empty());
        expect(! axis.getKey().has_value(), "no clips, no key");

        beginTest("A clip without a key counts as in the project's");
        {
            auto keyEdit = te::Edit::createSingleTrackEdit(engine);
            auto& keyTrack = *te::getAudioTracks(*keyEdit)[0];
            uZX::PsgData quiet {{}, {50.0, 1}};
            quiet.frames.resize(20);
            auto quietClip = PsgClip::insertTo(keyTrack, quiet, {{te::TimePosition(), te::TimeDuration::fromSeconds(0.4)}, {}}, "quiet");
            expect(! quietClip->getTuning().hasKey);
            TrackPitchAxis keyAxis(keyTrack);
            Helpers::setProjectTuning(*keyEdit, {BuiltinTuningType::EqualTemperament, 440.0, Scale::Tonic::D, Scale::ScaleType::AeolianOrMinor});
            expect(keyAxis.getKey() && keyAxis.getKey()->tonic == Scale::Tonic::D && keyAxis.getKey()->scale == Scale::ScaleType::AeolianOrMinor,
                   "the project's D minor");
            auto tune = insertNotes(keyTrack, aMinor, 1.0);
            tune->chooseKey({Scale::Tonic::D, Scale::ScaleType::AeolianOrMinor});
            expect(keyAxis.getKey() && keyAxis.getKey()->tonic == Scale::Tonic::D, "and a clip in D minor agrees");
            tune->chooseKey({Scale::Tonic(9), Scale::ScaleType::AeolianOrMinor});
            expect(! keyAxis.getKey().has_value(), "one in A minor does not");
        }
    }
};

static TrackPitchAxisTests trackPitchAxisTests;

}  // namespace MoTool::Tests
