#include <JuceHeader.h>

#include "ProjectTuning.h"
#include "../Ids.h"

namespace MoTool::Tests {

class ProjectTuningTests : public juce::UnitTest
{
public:
    ProjectTuningTests() : juce::UnitTest("ProjectTuning", "MoTool") {}

    void runTest() override {
        auto& engine = *tracktion::Engine::getEngines()[0];
        constexpr double zx = tuningGridClock, pentagon = 1750000.0;
        constexpr int a4 = 69;

        beginTest("An edit with nothing stored is in equal temperament at 440 Hz, in C major");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            const auto tuning = Helpers::getProjectTuning(*edit);
            expect(tuning.table == BuiltinTuningType::EqualTemperament);
            expectEquals(tuning.a4Frequency, 440.0);
            expect(tuning.tonic == Scale::Tonic::C && tuning.scale == Scale::ScaleType::IonianOrMajor);
            expectEquals(tuning.getLabel(), String("12TET"));
            expectEquals(tuning.getKeyName(), String("C major"));
            expect(tuning.usesA4());
        }

        beginTest("A tuning set on the edit is read back, survives a reload, and is undone and redone");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            auto& undo = edit->getUndoManager();
            const auto isChosen = [this](const ProjectTuning& t) {
                expect(t.table == BuiltinTuningType::Just5Limit);
                expectEquals(t.a4Frequency, 432.0);
                expect(t.tonic == Scale::Tonic::E && t.scale == Scale::ScaleType::AeolianOrMinor);
                expectEquals(t.getLabel(), String("5L JI"));
                expectEquals(t.getKeyName(), String("E minor"));
            };

            undo.beginNewTransaction();
            Helpers::setProjectTuning(*edit, {BuiltinTuningType::Just5Limit, 432.0, Scale::Tonic::E, Scale::ScaleType::AeolianOrMinor});
            isChosen(Helpers::getProjectTuning(*edit));

            auto reloaded = tracktion::Edit::createEdit(
                {engine, edit->state.createCopy(), tracktion::ProjectItemID::createNewID(tracktion::ProjectID(0))});
            isChosen(Helpers::getProjectTuning(*reloaded));

            undo.undo();
            expect(Helpers::getProjectTuning(*edit).table == BuiltinTuningType::EqualTemperament);
            expectEquals(Helpers::getProjectTuning(*edit).a4Frequency, 440.0);
            expect(Helpers::getProjectTuning(*edit).scale == Scale::ScaleType::IonianOrMajor);
            undo.redo();
            isChosen(Helpers::getProjectTuning(*edit));
        }

        beginTest("A listener to the edit's state is told of the properties the tuning is read from");
        {
            struct Listener : juce::ValueTree::Listener
            {
                int changes = 0, others = 0;
                void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier& id) override {
                    ++(Helpers::isProjectTuningProperty(id) ? changes : others);
                }
            } listener;
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            edit->state.addListener(&listener);
            Helpers::setProjectTuning(*edit, {BuiltinTuningType::CustomPT_2_ASM, 440.0, Scale::Tonic::A, Scale::ScaleType::AeolianOrMinor});
            expect(listener.changes > 0);
            expectEquals(listener.others, 0);
            const int before = listener.changes;
            edit->getUndoManager().undo();
            expect(listener.changes > before, "an undo is a change as well");
            edit->state.removeListener(&listener);
        }

        beginTest("A stored value this build cannot read is ignored, and the readable ones are kept");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            auto& state = edit->state;
            state.setProperty(IDs::projectTuningTable, "TableFromTheFuture", nullptr);
            state.setProperty(IDs::projectTuningA4, 20.0, nullptr);
            state.setProperty(IDs::projectKeyTonic, 12, nullptr);
            state.setProperty(IDs::projectKeyMinor, true, nullptr);
            auto tuning = Helpers::getProjectTuning(*edit);
            expect(tuning.table == BuiltinTuningType::EqualTemperament);
            expectEquals(tuning.a4Frequency, 440.0);
            expect(tuning.tonic == Scale::Tonic::C && tuning.scale == Scale::ScaleType::IonianOrMajor, "a key without a tonic is no key");

            state.setProperty(IDs::projectTuningTable, "Pythagorean", nullptr);
            state.setProperty(IDs::projectKeyTonic, 9, nullptr);
            tuning = Helpers::getProjectTuning(*edit);
            expect(tuning.table == BuiltinTuningType::Pythagorean);
            expectEquals(tuning.a4Frequency, 440.0, "the A4 is still unreadable");
            expectEquals(tuning.getKeyName(), String("A minor"), "a file saved before keys had scales: its minor flag");
        }

        beginTest("A key in any of Scale's scales is kept by name, in place of the minor flag of earlier files");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            auto& state = edit->state;
            state.setProperty(IDs::projectKeyTonic, 2, nullptr);
            state.setProperty(IDs::projectKeyMinor, true, nullptr);
            auto tuning = Helpers::getProjectTuning(*edit);
            expectEquals(tuning.getKeyName(), String("D minor"));
            tuning.scale = Scale::ScaleType::Dorian;
            Helpers::setProjectTuning(*edit, tuning);
            expectEquals(state[IDs::projectKeyScale].toString(), String("Dorian"));
            expect(! state.hasProperty(IDs::projectKeyMinor), "one account of the scale");
            auto reloaded = tracktion::Edit::createEdit(
                {engine, state.createCopy(), tracktion::ProjectItemID::createNewID(tracktion::ProjectID(0))});
            expectEquals(Helpers::getProjectTuning(*reloaded).getKeyName(), String("D Dorian"));
            expect(Helpers::getProjectTuning(*reloaded).scale == Scale::ScaleType::Dorian);

            state.setProperty(IDs::projectKeyScale, "ScaleFromTheFuture", nullptr);
            expectEquals(Helpers::getProjectTuning(*edit).getKeyName(), String("D major"), "a scale this build has not");
            state.setProperty(IDs::projectKeyScale, "User", nullptr);
            expectEquals(Helpers::getProjectTuning(*edit).getKeyName(), String("D major"), "a scale without notes");
        }

        beginTest("A computed tuning is worked out for the chip's clock and the A4");
        {
            ProjectTuning tuning;
            expectEquals(tuning.makeTuningSystem(zx)->midiNoteToPeriod(a4), 252);        // 1773400 / 16 / 440
            expectEquals(tuning.makeTuningSystem(pentagon)->midiNoteToPeriod(a4), 249);  // 1750000 / 16 / 440
            expectEquals(tuning.makeTuningSystem(pentagon)->getClockFrequency(), pentagon);
            tuning.a4Frequency = 432.0;
            expectEquals(tuning.makeTuningSystem(zx)->midiNoteToPeriod(a4), 257);        // 1773400 / 16 / 432

            const auto grid = tuning.makePeriodGrid(zx);
            expect(grid.count(257) > 0 && grid.at(257) == a4);
            expect(grid != tuning.makePeriodGrid(pentagon));
        }

        beginTest("A just intonation is built on the key's tonic");
        {
            const ProjectTuning tuning {BuiltinTuningType::Just5Limit, 440.0, Scale::Tonic::E, Scale::ScaleType::AeolianOrMinor};
            const auto system = tuning.makeTuningSystem(zx);
            auto* reference = dynamic_cast<RationalTuning*>(system->getReferenceTuning());
            expect(reference != nullptr);
            if (reference != nullptr) {
                expect(reference->getTonic() == Scale::Tonic::E);
                expectEquals(reference->getA4Frequency(), 440.0);
            }
            // E4 to B4 is a pure fifth: 3/2, as near as whole periods come
            const double e4 = system->midiNoteToPeriod(64), b4 = system->midiNoteToPeriod(71);
            expectWithinAbsoluteError(e4 / b4, 1.5, 0.005);
        }

        beginTest("A picked just intonation has its envelopes in tune with its tones, as in the Tuning window");
        {
            ProjectTuning tuning;
            tuning.tonic = Scale::Tonic::D;
            tuning.scale = Scale::ScaleType::Phrygian;
            tuning.pickTable(BuiltinTuningType::Just5Limit);
            expectEquals(tuning.a4Frequency, 433.0);
            const auto system = tuning.makeTuningSystem(zx);
            expectEquals(system->midiNoteToPeriod(50), 768);  // D3
            for (int note : {38, 39, 41, 43, 45, 46, 48, 50, 51, 53, 55, 57, 58, 60})  // D Phrygian from D2 to C4
                expectEquals(system->midiNoteToPeriod(note),
                             16 * system->midiNoteToPeriod(note, TuningSystem::Envelope), "note " + String(note));

            tuning.pickTable(BuiltinTuningType::CustomPT_2_ASM);
            tuning.pickTable(BuiltinTuningType::EqualTemperament);
            expectEquals(tuning.a4Frequency, 440.0);
            expect(tuning.tonic == Scale::Tonic::D && tuning.scale == Scale::ScaleType::Phrygian, "the key stays");
        }

        beginTest("A tracker table is its own periods at any clock, whatever the A4");
        {
            const ProjectTuning tuning {BuiltinTuningType::CustomPT_2_ASM, 432.0, Scale::Tonic::C, Scale::ScaleType::IonianOrMajor};
            expect(! tuning.usesA4());
            expectEquals(tuning.getLabel(), String("PT #2"));
            expectEquals(tuning.makeTuningSystem(zx)->midiNoteToPeriod(a4), 249);
            expectEquals(tuning.makeTuningSystem(2000000.0)->midiNoteToPeriod(a4), 249);
            expect(tuning.makePeriodGrid(zx) == getBuiltinPeriodGrid(BuiltinTuningType::CustomPT_2_ASM));
            expect(tuning.makePeriodGrid(2000000.0) == tuning.makePeriodGrid(zx));
        }
    }
};

static ProjectTuningTests projectTuningTests;

}  // namespace MoTool::Tests
