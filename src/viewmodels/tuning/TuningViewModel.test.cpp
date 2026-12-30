#include <JuceHeader.h>
#include "TuningViewModel.h"
#include "../../util/TestHelpers.h"
#include "../../util/StringLiterals.h"
#include <iostream>

// Debug helper: always flushes stderr (unbuffered on Windows), survives crashes
#define DBGCI(msg) do { std::cerr << "[CI] " << msg << "\n"; std::cerr.flush(); } while(0)

using namespace MoTool;

class TuningViewModelTest : public juce::UnitTest {
public:
    TuningViewModelTest() : UnitTest("TuningViewModel", "MoTool") {}

    void runTest() override {
        auto& engine = *te::Engine::getEngines()[0];
        DBGCI("creating edit");
        auto edit = te::Edit::createSingleTrackEdit(engine);
        DBGCI("edit created");

        beginTest("Reference Tuning Selection");
        DBGCI("beginTest: Reference Tuning Selection");
        {
            DBGCI("constructing viewModel [RefTuning]");
            TuningViewModel viewModel(*edit);
            DBGCI("viewModel constructed [RefTuning]");
            expectEquals(static_cast<int>(viewModel.getTuningType()), static_cast<int>(TuningSystemType::EqualTemperament));

            DBG("Setting tuning type to Pythagorean");
            viewModel.selectedParams.tuningType.setStoredValue(TuningSystemType::Pythagorean);
            TestHelpers::flushMessageQueue();
            // expectEquals(String(viewModel.selectedParams.tuningType.getPropertyAsValue().getValue()), TuningSystemType(TuningSystemType::Pythagorean).getLabel().data());
            expectEquals(static_cast<int>(viewModel.getTuningType()), static_cast<int>(TuningSystemType::Pythagorean));
            DBGCI("scope end [RefTuning]");
        }
        DBGCI("viewModel destroyed [RefTuning]");

        beginTest("A tuning handed to the preview, whose audio thread reads it, never changes: a new one takes its place");
        {
            TuningViewModel viewModel(*edit);
            auto& params = viewModel.selectedParams;
            const auto expectReplaced = [&](const String& what, auto change) {
                TestHelpers::flushMessageQueue();
                const auto old = viewModel.getTuningSystem();
                const auto* reference = old->getReferenceTuning();
                const auto description = old->getDescription();
                const auto tonic = old->getRoot();
                change();
                TestHelpers::flushMessageQueue();
                expect(viewModel.getTuningSystem() != old, what + " makes a new tuning");
                expect(old->getReferenceTuning() == reference, what + " frees nothing of the old one");
                expect(old->getDescription() == description && old->getRoot() == tonic, what + " leaves the old one");
            };
            expectReplaced("Temperament", [&] { params.tuningType.setStoredValue(TuningSystemType::Pythagorean); });
            expectReplaced("Tonic", [&] { params.tonic.setStoredValue(Scale::Tonic::A); });
            expectReplaced("setCurrentTonic", [&] { viewModel.setCurrentTonic(Scale::Tonic::D); });
            expectReplaced("A4", [&] { params.a4Frequency.setStoredValue(432.0); });
            expectReplaced("Clock", [&] { params.clockFrequencyMhz.setStoredValue(1.0); });

            const auto tuning = viewModel.getTuningSystem();
            expect(viewModel.getTuningType() == TuningSystemType::Pythagorean, "each change keeps the ones before it");
            expect(tuning->getRoot() == Scale::Tonic::D);
            expectWithinAbsoluteError(tuning->getA4Frequency(), 432.0, 1.0e-9);
            expectWithinAbsoluteError(tuning->getClockFrequency(), 1.0e6, 1.0e-3);

            expectReplaced("Table", [&] { params.tuningTable.setStoredValue(BuiltinTuningType::CustomPT_0_PT); });
            const auto period = viewModel.getTuningSystem()->midiNoteToPeriod(60);
            expectReplaced("Clock of a table", [&] { params.clockFrequencyMhz.setStoredValue(1.5); });
            expectEquals(viewModel.getTuningSystem()->midiNoteToPeriod(60), period, "a table keeps its periods");
        }

        beginTest("Scale and Key selection - C Major");
        DBGCI("beginTest: C Major");
        {
            DBGCI("constructing viewModel [CMaj]");
            TuningViewModel viewModel(*edit);
            DBGCI("viewModel constructed [CMaj]");
            // Default should be C Major
            expectEquals(static_cast<int>(viewModel.getCurrentTonic()), static_cast<int>(Scale::Tonic::C));
            expectEquals(static_cast<int>(viewModel.getCurrentScaleType()), static_cast<int>(Scale::ScaleType::IonianOrMajor));
            expectEquals(viewModel.getScaleName(), String("C Major (Ionian)"));

            // Check that C Major scale notes are in scale
            auto noteNames = viewModel.getColumnNoteNames();
            expectEquals(static_cast<int>(noteNames.size()), 12);

            // C Major scale intervals: [0, 2, 4, 5, 7, 9, 11] (C, D, E, F, G, A, B)
            expect(noteNames[0].isInScale);   // C
            expect(!noteNames[1].isInScale);  // C#
            expect(noteNames[2].isInScale);   // D
            expect(!noteNames[3].isInScale);  // D#
            expect(noteNames[4].isInScale);   // E
            expect(noteNames[5].isInScale);   // F
            expect(!noteNames[6].isInScale);  // F#
            expect(noteNames[7].isInScale);   // G
            expect(!noteNames[8].isInScale);  // G#
            expect(noteNames[9].isInScale);   // A
            expect(!noteNames[10].isInScale); // A#
            expect(noteNames[11].isInScale);  // B
            DBGCI("flushing [CMaj]");
            TestHelpers::flushMessageQueue();
            DBGCI("scope end [CMaj]");
        }
        DBGCI("viewModel destroyed [CMaj]");

        beginTest("Scale and Key selection - A Minor");
        DBGCI("beginTest: A Minor");
        {
            DBGCI("constructing viewModel [AMin]");
            TuningViewModel viewModel(*edit);
            DBGCI("viewModel constructed [AMin]");

            // Set to A Minor (Natural Minor = Aeolian)
            viewModel.setCurrentTonic(Scale::Tonic::A);
            expectEquals(static_cast<int>(viewModel.getCurrentTonic()), static_cast<int>(Scale::Tonic::A));

            viewModel.setCurrentScaleType(Scale::ScaleType::AeolianOrMinor);
            expectEquals(static_cast<int>(viewModel.getCurrentScaleType()), static_cast<int>(Scale::ScaleType::AeolianOrMinor));
            expectEquals(viewModel.getScaleName(), String("A Minor (Aeolian)"));

            // Check that A Minor scale notes are in scale
            auto noteNames = viewModel.getColumnNoteNames();

            // A Minor scale intervals: [0, 2, 3, 5, 7, 8, 10] transposed to A (9): [9, 11, 0, 2, 4, 5, 7] (A, B, C, D, E, F, G)
            expect(noteNames[0].isInScale);   // C -> in scale
            expect(!noteNames[1].isInScale);  // C#
            expect(noteNames[2].isInScale);   // D -> in scale
            expect(!noteNames[3].isInScale);  // D#
            expect(noteNames[4].isInScale);   // E -> in scale
            expect(noteNames[5].isInScale);   // F -> in scale
            expect(!noteNames[6].isInScale);  // F#
            expect(noteNames[7].isInScale);   // G -> in scale
            expect(!noteNames[8].isInScale);  // G#
            expect(noteNames[9].isInScale);   // A -> in scale (root)
            expect(!noteNames[10].isInScale); // A#
            expect(noteNames[11].isInScale);  // B -> in scale
            DBGCI("flushing [AMin]");
            TestHelpers::flushMessageQueue();
            DBGCI("scope end [AMin]");
        }
        DBGCI("viewModel destroyed [AMin]");

        beginTest("Scale and Key selection - F# Major");
        DBGCI("beginTest: F# Major");
        {
            TuningViewModel viewModel(*edit);

            // Set to F# Major
            viewModel.setCurrentTonic(Scale::Tonic::Enum::FSharp);
            viewModel.setCurrentScaleType(Scale::ScaleType::IonianOrMajor);

            expectEquals(static_cast<int>(viewModel.getCurrentTonic()), static_cast<int>(Scale::Tonic::Enum::FSharp));
            expectEquals(viewModel.getScaleName(), "F♯ Major (Ionian)"_u);

            // Check that F# Major scale notes are in scale
            auto noteNames = viewModel.getColumnNoteNames();

            // F# Major scale intervals: [0, 2, 4, 5, 7, 9, 11] transposed to F# (6): [6, 8, 10, 11, 1, 3, 5] (F#, G#, A#, B, C#, D#, F)
            expect(!noteNames[0].isInScale);  // C
            expect(noteNames[1].isInScale);   // C# -> in scale
            expect(!noteNames[2].isInScale);  // D
            expect(noteNames[3].isInScale);   // D# -> in scale
            expect(!noteNames[4].isInScale);  // E
            expect(noteNames[5].isInScale);   // F -> in scale (as E#)
            expect(noteNames[6].isInScale);   // F# -> in scale (root)
            expect(!noteNames[7].isInScale);  // G
            expect(noteNames[8].isInScale);   // G# -> in scale
            expect(!noteNames[9].isInScale);  // A
            expect(noteNames[10].isInScale);  // A# -> in scale
            expect(noteNames[11].isInScale);  // B -> in scale
            TestHelpers::flushMessageQueue();
        }

        beginTest("Scale and Key selection - D Dorian");
        {
            TuningViewModel viewModel(*edit);

            // Set to D Dorian
            viewModel.setCurrentTonic(Scale::Tonic::D);
            viewModel.setCurrentScaleType(Scale::ScaleType::Dorian);

            expectEquals(static_cast<int>(viewModel.getCurrentTonic()), static_cast<int>(Scale::Tonic::D));
            expectEquals(viewModel.getScaleName(), String("D Dorian"));

            // Check that D Dorian scale notes are in scale
            auto noteNames = viewModel.getColumnNoteNames();

            // D Dorian scale intervals: [0, 2, 3, 5, 7, 9, 10] transposed to D (2): [2, 4, 5, 7, 9, 11, 0] (D, E, F, G, A, B, C)
            expect(noteNames[0].isInScale);   // C -> in scale
            expect(!noteNames[1].isInScale);  // C#
            expect(noteNames[2].isInScale);   // D -> in scale (root)
            expect(!noteNames[3].isInScale);  // D#
            expect(noteNames[4].isInScale);   // E -> in scale
            expect(noteNames[5].isInScale);   // F -> in scale
            expect(!noteNames[6].isInScale);  // F#
            expect(noteNames[7].isInScale);   // G -> in scale
            expect(!noteNames[8].isInScale);  // G#
            expect(noteNames[9].isInScale);   // A -> in scale
            expect(!noteNames[10].isInScale); // A#
            expect(noteNames[11].isInScale);  // B -> in scale
            TestHelpers::flushMessageQueue();
        }

        beginTest("Key names functionality");
        {
            TuningViewModel viewModel(*edit);

            auto keyNames = Scale::getAllNoteNames();
            expectEquals(static_cast<int>(keyNames.size()), 12);
            expectEquals(keyNames[0], String("C"));
            expectEquals(keyNames[1], "C♯"_u);
            expectEquals(keyNames[9], String("A"));
            expectEquals(keyNames[11], String("B"));

            expectEquals(Scale::getTonicName(Scale::Tonic::Enum::C), String("C"));
            expectEquals(Scale::getTonicName(Scale::Tonic::Enum::A), String("A"));
            expectEquals(Scale::getTonicName(Scale::Tonic::Enum::FSharp), "F♯"_u);
            TestHelpers::flushMessageQueue();
        }

        beginTest("Scale type names functionality");
        {
            TuningViewModel viewModel(*edit);

            auto scaleNames = viewModel.getScaleTypeNames();

            expectGreaterThan(static_cast<int>(scaleNames.size()), 45);  // Should have 45+ scales minus UserDefined
            expect(scaleNames.contains("Major (Ionian)"));
            expect(scaleNames.contains("Minor (Aeolian)"));
            expect(scaleNames.contains("Double Harmonic"));
            expect(scaleNames.contains("Dorian"));
            expect(!scaleNames.contains("User Defined"));  // Should not include UserDefined
            TestHelpers::flushMessageQueue();
        }

        beginTest("CSV export functionality");
        {
            TuningViewModel viewModel(*edit);

            // Set up test configuration
            viewModel.setCurrentScaleType(Scale::ScaleType::IonianOrMajor);
            viewModel.setCurrentTonic(Scale::Tonic::C);
            viewModel.setA4Frequency(440.0);

            // Export to CSV
            String csvData = viewModel.exportToCSV();

            // Basic validation - should not be empty
            expect(csvData.isNotEmpty(), "CSV data should not be empty");

            // Split into lines for analysis
            auto lines = StringArray::fromLines(csvData);
            expectGreaterThan(static_cast<int>(lines.size()), 10, "Should have multiple lines of data");

            // Find data header line
            int dataHeaderIndex = -1;
            for (int i = 0; i < lines.size(); ++i) {
                if (lines[i].startsWith("MIDI,Note,Period")) {
                    dataHeaderIndex = i;
                    break;
                }
            }
            // expect(dataHeaderIndex >= 0, "Should contain CSV data header");

            // Check data header format
            String expectedHeader = "MIDI,Note,Period";
            expectEquals(lines[dataHeaderIndex], expectedHeader, "Data header should match expected format");

            // Check that we have data rows after header
            expectGreaterThan(static_cast<int>(lines.size()), dataHeaderIndex + 10, "Should have data rows after header");

            // Validate a few data rows format
            if (dataHeaderIndex + 1 < lines.size()) {
                String firstDataRow = lines[dataHeaderIndex + 1];
                auto fields = StringArray::fromTokens(firstDataRow, ",", "");
                expectEquals(static_cast<int>(fields.size()), 3, "Each data row should have 3 fields");

                // First field should be MIDI note, second should be note name
                expect(fields[0].containsOnly("0123456789") || fields[0] == "N/A", "First field should be MIDI note number");
                expect(fields[1].contains("C-0"), "Second field should contain note name C0, got '"
                       + fields[1] + "'");

                // Check that note names use ASCII characters
                expect(!firstDataRow.contains("♯"_u), "Should not contain Unicode sharp");
                expect(!firstDataRow.contains("♭"_u), "Should not contain Unicode flat");
            }

            // Test with different scale
            viewModel.setCurrentScaleType(Scale::ScaleType::MinorPentatonic);
            viewModel.setCurrentTonic(Scale::Tonic::A);

            String csvData2 = viewModel.exportToCSV();
            expect(csvData2.isNotEmpty(), "CSV data should not be empty for different scale");

            // Test ASCII character conversion - should only use sharps, no flats
            String csvData3 = viewModel.exportToCSV();
            expect(!csvData3.contains("♯"_u), "Should not contain Unicode sharp character");
            expect(!csvData3.contains("♭"_u), "Should not contain Unicode flat character");
            expect(csvData3.contains("#"), "Should contain ASCII sharp character");

            // Verify only sharps are used, no flats
            expect(!csvData3.contains("Db"), "Should not contain Db (use C# instead)");
            expect(!csvData3.contains("Eb"), "Should not contain Eb (use D# instead)");
            expect(!csvData3.contains("Gb"), "Should not contain Gb (use F# instead)");
            expect(!csvData3.contains("Ab"), "Should not contain Ab (use G# instead)");
            expect(!csvData3.contains("Bb"), "Should not contain Bb (use A# instead)");

            // Verify sharps are present
            expect(csvData3.contains("C#"), "Should contain C#");
            expect(csvData3.contains("D#"), "Should contain D#");
            expect(csvData3.contains("F#"), "Should contain F#");
            expect(csvData3.contains("G#"), "Should contain G#");
            expect(csvData3.contains("A#"), "Should contain A#");
            TestHelpers::flushMessageQueue();
        }

        beginTest("Envelope periods are those of the chosen shape: a triangle's is half a sawtooth's");
        {
            TuningViewModel viewModel(*edit);
            viewModel.selectedParams.playTone.setStoredValue(false);
            viewModel.selectedParams.playEnvelope.setStoredValue(true);
            const auto envelopeOfA = [&](EnvShapeSimpleEnum::Enum shape) {
                viewModel.selectedParams.envelopeShape.setStoredValue(shape);
                return viewModel.getOctaveNotes(2)[9];  // A2, 110 Hz
            };
            const auto saw = envelopeOfA(EnvShapeSimpleEnum::Sawtooth);
            const auto triangle = envelopeOfA(EnvShapeSimpleEnum::Triangle);
            expectEquals(saw.midiNote, 45);
            expectWithinAbsoluteError(saw.period, 2 * triangle.period, 1);
            expectWithinAbsoluteError(triangle.frequency, 110.0, 2.0, "and it sounds at the note, not an octave under");
            expectEquals(saw.tonePeriodsPerEnvPeriod, 16);
            expectEquals(triangle.tonePeriodsPerEnvPeriod, 32, "a tone keeps in step with it at multiples of 32");
        }

        beginTest("What the window sends to a project plays the periods the window shows");
        {
            TuningViewModel vm(*edit);
            const auto expectSamePeriods = [&](const String& what) {
                const auto sent = vm.getProjectTuning().makeTuningSystem(
                    vm.selectedParams.clockFrequencyMhz.getStoredValue() * MHz);
                for (int note = 24; note < 108; ++note)
                    expectEquals(sent->midiNoteToPeriod(note), vm.getTuningSystem()->midiNoteToPeriod(note),
                                 what + ", note " + String(note));
            };
            for (int i = 0; i < static_cast<int>(BuiltinTuningType::size()); ++i) {
                const BuiltinTuningType table(i);
                vm.selectedParams.tuningTable.setStoredValue(table);
                TestHelpers::flushMessageQueue();
                expect(vm.getProjectTuning().table == table);
                expectSamePeriods(String(table.getLabel().data()));
            }

            // Set by hand: the system, the root, the scale, and an A4 at the end of its slider
            vm.selectedParams.tuningTable.setStoredValue(BuiltinTuningType::EqualTemperament);
            TestHelpers::flushMessageQueue();
            vm.selectedParams.tuningType.setStoredValue(TuningSystemType::Just5LimitT45_64);
            TestHelpers::flushMessageQueue();
            vm.setCurrentTonic(Scale::Tonic::G);
            vm.setCurrentScaleType(Scale::ScaleType::Dorian);
            vm.setA4Frequency(880.0);
            TestHelpers::flushMessageQueue();
            expectSamePeriods("by hand");
            Helpers::setProjectTuning(*edit, vm.getProjectTuning());
            const auto kept = Helpers::getProjectTuning(*edit);
            expect(kept.table == BuiltinTuningType::Just5Limit2);
            expect(kept.tonic == Scale::Tonic::G && kept.scale == Scale::ScaleType::Dorian);
            expectEquals(kept.a4Frequency, 880.0);
        }

        beginTest("The window opens on the project's tuning, with its A4 and key and not the table's own");
        {
            for (int i = 0; i < static_cast<int>(BuiltinTuningType::size()); ++i) {
                const ProjectTuning project {BuiltinTuningType(i), 432.0, Scale::Tonic::G, Scale::ScaleType::Dorian};
                const String what(project.table.getLabel().data());
                TuningViewModel vm(*edit, project);
                TestHelpers::flushMessageQueue();  // what the parameters tell comes late, and changes none of it
                expect(vm.selectedParams.tuningTable.getStoredValue() == project.table, what);
                const auto shown = vm.getProjectTuning();
                expect(shown.table == project.table, what);
                expectEquals(shown.a4Frequency, project.a4Frequency, what);
                expect(shown.tonic == project.tonic && shown.scale == project.scale, what);
                expect(vm.getCurrentScale().getType() == project.scale, what);
                const auto played = project.makeTuningSystem(vm.selectedParams.clockFrequencyMhz.getStoredValue() * MHz);
                for (int note = 24; note < 108; ++note)
                    expectEquals(vm.getTuningSystem()->midiNoteToPeriod(note), played->midiNoteToPeriod(note),
                                 what + ", note " + String(note));
            }
        }

        beginTest("Default export filename generation");
        {
            TuningViewModel viewModel(*edit);

            // Test default filename with C Major
            viewModel.setCurrentScaleType(Scale::ScaleType::IonianOrMajor);
            viewModel.setCurrentTonic(Scale::Tonic::C);
            viewModel.setA4Frequency(440.0);

            String filename1 = viewModel.getDefaultExportFilename();
            expect(filename1.isNotEmpty(), "Filename should not be empty");
            expect(filename1.endsWith(".csv"), "Filename should end with .csv");
            expect(filename1.contains("C Major"), "Filename should contain scale info");

            // Test with different scale and non-standard A4
            viewModel.setCurrentScaleType(Scale::ScaleType::MinorPentatonic);
            viewModel.setCurrentTonic(Scale::Tonic::A);
            viewModel.setA4Frequency(442.0);

            String filename2 = viewModel.getDefaultExportFilename();
            expect(filename2.contains("A Minor Pentatonic"), "Filename should contain new scale");
            expect(filename2.contains("A4=442"), "Filename should contain non-standard A4 frequency");
            expect(filename2 != filename1, "Filename should change with different settings");

            // Test filename safety (no invalid characters)
            expect(!filename2.contains("/"), "Filename should not contain forward slash");
            expect(!filename2.contains("\\"), "Filename should not contain backslash");
            expect(!filename2.contains(":"), "Filename should not contain colon");
            expect(!filename2.contains("*"), "Filename should not contain asterisk");
            expect(!filename2.contains("?"), "Filename should not contain question mark");
            TestHelpers::flushMessageQueue();
        }

    }
};

static TuningViewModelTest tuningViewModelTest;