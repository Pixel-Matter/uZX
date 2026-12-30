#include <JuceHeader.h>

#include "../models/Behavior.h"
#include "../models/EditUtilities.h"
#include "../models/ProjectMetadata.h"
#include "../controllers/MainController.h"
#include "../controllers/PlayWholeEdit.h"
#include "../models/PsgClip.h"
#include "../models/TrackColour.h"
#include "../formats/TuneFile.h"
#include "../formats/psg/PsgFile.h"
#include "../formats/tracker/TrackerModule.h"
#include "../plugins/uZX/aychip/AYPlugin.h"
#include "../plugins/uZX/instrument/ChipInstrumentPlugin.h"
#include "../plugins/uZX/notes_to_psg/NotesToPsgPlugin.h"
#include "FileOps.h"
#include "Helpers.h"
#include "TestHelpers.h"

namespace MoTool::Tests {

class ImportPsgFilesTest : public juce::UnitTest {
public:
    ImportPsgFilesTest() : UnitTest("ImportPsgFiles", "MoTool") {}

    void runTest() override {
        auto& engine = *te::Engine::getEngines()[0];

        auto root = File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("uzx-import", "", false);
        root.createDirectory();
        Array<File> files;
        for (auto fileName : {"tune_1.psg", "tune_2.psg"}) {
            const std::vector<uint8> bytes {'P', 'S', 'G', 0x1A, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                            0xFF, 0x08, 0x0F, 0xFF, 0x08, 0x00};
            auto file = root.getChildFile(fileName);
            file.replaceWithData(bytes.data(), bytes.size());
            files.add(file);
        }

        beginTest("Only formats it plays are offered: not .ay, whose Z80 code needs an emulator");
        {
            expect(Helpers::isTuneFile(files[0]));
            expect(! Helpers::isTuneFile(root.getChildFile("tune.ay")));
            expect(Helpers::getTuneFileWildcard().startsWith("*.psg;"));
            expect(! Helpers::getTuneFileWildcard().contains("*.ay;"));
        }

        beginTest("The Player registers every format it opens with the system, except .txt");
        {
            auto opened = uZX::getTuneExtensions();
            opened.removeString("txt");
            opened.add("uzx");
            opened.sort(false);
            auto registered = StringArray::fromTokens(UZX_PLAYER_FILE_EXTENSIONS, false);  // cmake/FileTypes.cmake
            registered.sort(false);
            expectEquals(registered.joinIntoString(" "), opened.joinIntoString(" "));
        }

        beginTest("Each file lands on a new track after the existing ones");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            const auto clips = Helpers::importPsgFiles(*edit, files);
            expectEquals(clips.size(), 2);
            const auto tracks = te::getAudioTracks(*edit);
            expectEquals(tracks.size(), 3);
            if (tracks.size() == 3 && clips.size() == 2) {
                for (int i = 0; i < 2; ++i) {
                    auto* track = tracks[i + 1];
                    expectEquals(track->getName(), files[i].getFileNameWithoutExtension());
                    expect(track->pluginList.findFirstPluginOfType<uZX::AYChipPlugin>() != nullptr);
                    expectEquals(clips[i]->getPosition().getStart().inSeconds(), 0.0);
                    expect(clips[i]->getTrack() == track);
                }
            }
        }

        beginTest("Chips opened together as one tune each play lower, so their sum is as loud as one chip alone");
        {
            const auto volumeOf = [](te::AudioTrack* track) {
                return track->pluginList.findFirstPluginOfType<uZX::AYChipPlugin>()->dynamicParams.volume.getStoredValue();
            };
            auto edit = te::Edit::createSingleTrackEdit(engine);
            Helpers::importPsgFiles(*edit, {files[0]}, {}, te::getAudioTracks(*edit).getFirst());
            expectEquals(volumeOf(te::getAudioTracks(*edit)[0]), 0.5f, "a single chip: 0 dB");

            auto two = te::Edit::createSingleTrackEdit(engine);
            Helpers::importPsgFiles(*two, files, {}, te::getAudioTracks(*two).getFirst());
            for (auto* track : te::getAudioTracks(*two))
                expectEquals(volumeOf(track), 0.25f, "two chips: -6 dB each");

            auto three = te::Edit::createSingleTrackEdit(engine);
            Helpers::importPsgFiles(*three, {files[0], files[1], files[0]}, {}, te::getAudioTracks(*three).getFirst());
            for (auto* track : te::getAudioTracks(*three))
                expectWithinAbsoluteError(volumeOf(track), 0.5f / 3.0f, 1.0e-6f, "three chips: -9.5 dB each");
        }

        beginTest("The first file goes on the given track");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            auto* first = te::getAudioTracks(*edit).getFirst();
            const auto clips = Helpers::importPsgFiles(*edit, files, {}, first);
            expectEquals(clips.size(), 2);
            expectEquals(te::getAudioTracks(*edit).size(), 2);
            if (clips.size() == 2) {
                expect(clips[0]->getTrack() == first);
                expect(clips[1]->getTrack() != first);
            }
        }

        beginTest("A given track with the devices of MIDI clips is left alone: the file goes on a new track");
        for (const char* device : {uZX::ChipInstrumentPlugin::xmlTypeName, uZX::NotesToPsgPlugin::xmlTypeName,
                                   tracktion::FourOscPlugin::xmlTypeName}) {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            auto* first = te::getAudioTracks(*edit).getFirst();
            first->pluginList.insertPlugin(edit->getPluginCache().createNewPlugin(device, {}), 0, nullptr);
            const int devices = first->pluginList.size();

            const auto clips = Helpers::importPsgFiles(*edit, {files[0]}, {}, first);
            expectEquals(clips.size(), 1, device);
            expectEquals(te::getAudioTracks(*edit).size(), 2, device);
            if (clips.size() == 1 && te::getAudioTracks(*edit).size() == 2) {
                auto* added = te::getAudioTracks(*edit)[1];
                expect(clips[0]->getTrack() == added, String(device) + ": behind it the clip would not be heard");
                expect(added->pluginList.findFirstPluginOfType<uZX::AYChipPlugin>() != nullptr);
                expectEquals(added->getName(), files[0].getFileNameWithoutExtension());
            }
            expectEquals(first->getClips().size(), 0, device);
            expectEquals(first->pluginList.size(), devices, String(device) + ": and it gets no chip");
        }

        beginTest("A given track with an audio clip and no chip is left alone: the chip would silence the clip");
        for (const bool hasChip : {false, true}) {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            auto* first = te::getAudioTracks(*edit).getFirst();
            expect(first->insertWaveClip("Audio", File(), {{20_tp, 22_tp}, {}}, false) != nullptr);
            if (hasChip)
                Helpers::ensureAYPluginOnTrack(*first);

            const auto clips = Helpers::importPsgFiles(*edit, {files[0]}, {}, first);
            expectEquals(clips.size(), 1);
            expectEquals(te::getAudioTracks(*edit).size(), hasChip ? 1 : 2);
            if (clips.size() == 1)
                expect((clips[0]->getTrack() == first) == hasChip, "on the track that has a chip already");
            expect((first->pluginList.findFirstPluginOfType<uZX::AYChipPlugin>() != nullptr) == hasChip,
                   "the track without one gets none");
        }

        beginTest("A tracker module comes in with its title, note table and row grid");
        {
            const File samples(UZX_ZXTUNE_REGRESSION_DIR);
            auto edit = te::Edit::createSingleTrackEdit(engine);
            const auto clips = Helpers::importPsgFiles(*edit, {samples.getChildFile("hypergy.pt3")}, {},
                                                       te::getAudioTracks(*edit).getFirst());
            expectEquals(clips.size(), 1);
            if (clips.size() == 1) {
                expectEquals(clips[0]->getTrack()->getName(), String("hypergy #2"), "the module's title");
                const auto& tuning = clips[0]->getTuning();
                expect(tuning.tableChosen && tuning.table.has_value(), "the module's table is chosen");
                if (tuning.table)
                    expectEquals(String(tuning.table->getLabel().data()),
                                 String(BuiltinTuningType(BuiltinTuningEnum::CustomPT_2_ASM).getLabel().data()));
                const auto framesPerBeat = juce::roundToInt(clips[0]->getPsg().getFramesPerBeat());
                expect(framesPerBeat > 0 && framesPerBeat % 5 == 0, "beats of whole speed-5 rows");
                expect(Helpers::getGridSubdivisionPattern(*edit, framesPerBeat)
                           == std::vector<int>(4, framesPerBeat / 4), "rows as the grid");
            }
        }

        beginTest("A Turbo Sound module lands on two tracks as one tune");
        {
            const File samples(UZX_ZXTUNE_REGRESSION_DIR);
            MemoryBlock first, second;
            samples.getChildFile("hypergy.pt3").loadFileAsData(first);
            samples.getChildFile(";-).pt3").loadFileAsData(second);
            MemoryOutputStream pair;
            pair << first << second;
            pair.write("PT3!", 4);
            pair.writeShort((short) first.getSize());
            pair.write("PT3!", 4);
            pair.writeShort((short) second.getSize());
            pair.write("02TS", 4);
            auto file = root.getChildFile("pair.pt3");
            file.replaceWithData(pair.getData(), pair.getDataSize());

            auto edit = te::Edit::createSingleTrackEdit(engine);
            const auto clips = Helpers::importPsgFiles(*edit, {file}, {}, te::getAudioTracks(*edit).getFirst());
            expectEquals(clips.size(), 2);
            if (clips.size() == 2) {
                expectEquals(clips[0]->getTrack()->getName(), String("hypergy #2/:-) 1"));
                expectEquals(clips[1]->getTrack()->getName(), String("hypergy #2/:-) 2"));
                expectEquals(clips[0]->getTuneClips().size(), 2, "one tune");
                expect(clips[1]->getTuning().tableChosen, "the table applies to both chips");
            }
        }

        beginTest("A Vortex Tracker module brings its chip clock and frame rate");
        {
            MemoryBlock text;
            File(UZX_ZXTUNE_REGRESSION_DIR).getChildFile("little+girl+with+big+yellow+bow.txt").loadFileAsData(text);
            const auto vt2 = text.toString().replace("Speed=", "ChipFreq=1750000\nIntFreq=48828\nSpeed=");
            auto file = root.getChildFile("girl.vt2");
            file.replaceWithText(vt2);

            auto edit = te::Edit::createSingleTrackEdit(engine);
            const auto clips = Helpers::importPsgFiles(*edit, {file}, {}, te::getAudioTracks(*edit).getFirst());
            expectEquals(clips.size(), 2, "a Turbo Sound module");
            for (auto* clip : clips) {
                auto& chip = Helpers::ensureAYPluginOnTrack(*clip->getAudioTrack());
                expectWithinAbsoluteError(chip.staticParams.chipClock.getStoredValue(), 1.75, 1e-9, "Pentagon clock");
            }
            expectWithinAbsoluteError(Helpers::getProjectFps(*edit), 48.828, 1e-9, "Pentagon interrupt rate");

            // It loops back to its fifth position: the loop range runs from there to the end of the tune
            const auto loopFrame = (int) uZX::readTrackerModule(MemoryBlock(vt2.toRawUTF8(), vt2.getNumBytesAsUTF8()))
                                       ->loopFrame.value_or(0);
            expect(loopFrame > 0, "the module loops past its start");
            expect(edit->getTransport().looping, "a module opened into an empty project plays looping");
            const auto loop = edit->getTransport().getLoopRange();
            const auto& frames = clips.isEmpty() ? Array<PsgParamFrame*>() : clips[0]->getPsg().getFrames();
            const auto loopRow = std::find_if(frames.begin(), frames.end(),
                                              [loopFrame](auto* f) { return f->getFrameIndex() == loopFrame; });
            expect(loopRow != frames.end(), "the loop's first row writes registers");
            if (loopRow != frames.end()) {
                expectWithinAbsoluteError(loop.getStart().inSeconds(), (*loopRow)->getRawEditTime(*clips[0]).inSeconds(),
                                          1e-6, "where the clip plays the loop's first frame");
                expectWithinAbsoluteError(loop.getEnd().inSeconds(), clips[0]->getPosition().getEnd().inSeconds(), 1e-9);
            }
        }

        beginTest("A tune opened into an empty project gives it its title and author; into one with clips, not");
        {
            const auto module = File(UZX_ZXTUNE_REGRESSION_DIR).getChildFile("hypergy.pt3");
            auto edit = te::Edit::createSingleTrackEdit(engine);
            Helpers::importPsgFiles(*edit, {module});
            const auto metadata = ProjectMetadata::get(*edit);
            expectEquals(metadata["title"], String("hypergy #2"));
            expectEquals(metadata["artist"], String("karbo"));

            auto withClips = te::Edit::createSingleTrackEdit(engine);
            Helpers::importPsgFiles(*withClips, {files[0]});
            Helpers::importPsgFiles(*withClips, {module});
            expectEquals(ProjectMetadata::get(*withClips).size(), 0, "a PSG file says nothing, and then it had clips");
        }

        beginTest("A file's zxart name fills in what its tune leaves out");
        {
            const auto file = TestHelpers::demoFile("nq - Bad Apple");
            auto edit = te::Edit::createSingleTrackEdit(engine);
            Helpers::importPsgFiles(*edit, {file});
            const auto metadata = ProjectMetadata::get(*edit);
            expectEquals(metadata["title"], String("Bad Apple!!"), "the module's title, not the name's with (TS)");
            expectEquals(metadata["date"], String("2016"), "the year from the name");
            expect(metadata["artist"].isNotEmpty() && metadata["artist"] != "nq",
                   "the author the module states, not the name's: " + metadata["artist"]);
        }

        beginTest("One undo takes the import out of the edit, and nothing else");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            edit->getUndoManager().clearUndoHistory();
            expectEquals(Helpers::importPsgFiles(*edit, files).size(), 2);
            // The app keeps its view state at the end of the edit's, from when the edit is shown. Tracktion's
            // scene list, made undoably inside the first new track's insertion, undid after the track:
            // at an index by then past the end (a ValueTree assertion), or at this child's.
            auto view = edit->state.getOrCreateChildWithName("EDITVIEWSTATE", nullptr);
            TestHelpers::flushMessageQueue();

            edit->undo();
            expectEquals(te::getAudioTracks(*edit).size(), 1);
            expect(! edit->getUndoManager().canUndo(), "the import is one step");
            expect(view.getParent() == edit->state, "the view state stays");

            edit->redo();
            expectEquals(te::getAudioTracks(*edit).size(), 3);
        }

        root.deleteRecursively();
    }
};

static ImportPsgFilesTest importPsgFilesTest;

namespace {

/** What an engine of a test's own needs, to see what the user is told and to set the limits of an edit. */
struct TestStorage : tracktion::PropertyStorage
{
    explicit TestStorage(const File& folder) : PropertyStorage("HelpersTest"), root(folder) {}
    File getAppPrefsFolder() override { return root; }
    File root;
};

// The app's behaviour, which makes PSG clips, with no devices and limits to set
struct TestEngine : ExtEngineBehaviour
{
    bool autoInitialiseDeviceManager() override { return false; }
    bool addSystemAudioIODeviceTypes() override { return false; }
    tracktion::EditLimits getEditLimits() override {
        auto limits = tracktion::EngineBehaviour::getEditLimits();
        limits.maxClipsInTrack = clipLimit;
        limits.maxPluginsOnTrack = pluginLimit;
        return limits;
    }
    int clipLimit = 1500;
    int pluginLimit = 16;
};

struct TestUI : tracktion::UIBehaviour
{
    void showWarningMessage(const String& message) override { warning = message; }
    void showWarningAlert(const String&, const String& message) override { warning = message; }
    void runTaskWithProgressBar(tracktion::ThreadPoolJobWithProgress& job) override {
        if (onTask)
            onTask(job);
        if (cancel) {
            auto& task = dynamic_cast<tracktion::Renderer::RenderTask&>(job);
            job.runJob();
            canCancel = job.canCancel();
            partialFileWritten = task.params.destFile.existsAsFile();
        } else {
            while (job.runJob() == juce::ThreadPoolJob::jobNeedsRunningAgain) {}
        }
        job.signalJobShouldExit();
    }
    String warning;
    std::function<void(tracktion::ThreadPoolJobWithProgress&)> onTask;  // before the task is run
    bool cancel = false;
    bool canCancel = false;
    bool partialFileWritten = false;
};

}  // namespace

class RenderTrackTest : public juce::UnitTest
{
public:
    RenderTrackTest() : UnitTest("RenderTrack", "MoTool") {}

    void runTest() override {
        beginTest("A failed output directory leaves the project and existing file intact");
        const juce::TemporaryFile workspace(String{});
        auto root = workspace.getFile();
        expect(root.createDirectory().wasOk());
        {
            auto ui = std::make_unique<TestUI>();
            auto behaviour = std::make_unique<TestEngine>();
            auto& testUI = *ui;
            auto& testEngine = *behaviour;
            tracktion::Engine engine(std::make_unique<TestStorage>(root), std::move(ui), std::move(behaviour));
            tracktion::HostedAudioDeviceInterface::Parameters deviceParams;
            deviceParams.useMidiDevices = false;
            engine.getDeviceManager().getHostedAudioDeviceInterface().initialise(deviceParams);

            const auto editFile = root.getChildFile("RenderTrack.uzx");
            expect(editFile.create().wasOk());
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            edit->editFileRetriever = [editFile] { return editFile; };
            auto* source = tracktion::getAudioTracks(*edit).getFirst();
            expect(source->insertMIDIClip("Source", {0_tp, 0.15_tp}, nullptr) != nullptr);
            tracktion::SelectionManager selection(engine);
            selection.selectOnly(source);
            const auto renders = EditFileOps::getRendersDirectory(*edit);
            const auto trackCount = tracktion::getAudioTracks(*edit).size();
            const auto checkUnchanged = [&](bool muted) {
                expectEquals(tracktion::getAudioTracks(*edit).size(), trackCount);
                expect(selection.getSelectedObject(0) == source);
                expectEquals(int(source->isMuted(false)), int(muted));
                expect(renders.findChildFiles(File::findFiles, false).isEmpty());
            };

            source->setMute(true);
            expect(renders.replaceWithText("existing"));
            expect(Helpers::renderSelectedTracksToAudioTrack(*edit, selection) == nullptr);
            checkUnchanged(true);
            expect(testUI.warning.isNotEmpty());
            expectEquals(renders.loadFileAsString(), String("existing"));
            expect(renders.deleteFile());

            beginTest("A file that is no tune is reported by the engine's UI, which prints it where there is no window");
            {
                testUI.warning.clear();
                const auto broken = root.getChildFile("broken.psg");
                expect(broken.replaceWithText("nothing"));
                expect(Helpers::importPsgFiles(*edit, {broken}).isEmpty());
                expect(testUI.warning.contains("broken.psg"));
            }

            beginTest("Cancellation cleans up the partial file without adding a track");
            source->setMute(false);
            testUI.warning.clear();
            testUI.cancel = true;
            expect(Helpers::renderSelectedTracksToAudioTrack(*edit, selection) == nullptr);
            expect(testUI.canCancel && testUI.partialFileWritten);
            checkUnchanged(false);
            expect(testUI.warning.isEmpty());
            testUI.cancel = false;

            beginTest("Clip insertion failure rolls back only the new track and its file");
            source->setMute(true);
            testEngine.clipLimit = 0;
            edit->getUndoManager().clearUndoHistory();
            expect(Helpers::renderSelectedTracksToAudioTrack(*edit, selection) == nullptr);
            checkUnchanged(true);
            expect(!edit->getUndoManager().canUndo() && !edit->getUndoManager().canRedo());
            expect(testUI.warning.contains("add the rendered audio"));
            testEngine.clipLimit = 1500;

            for (bool initiallyMuted : {false, true}) {
                beginTest(initiallyMuted ? "Rendering a muted track commits the clip"
                                         : "Rendering commits the clip and mutes the source");
                source->setMute(initiallyMuted);
                edit->getUndoManager().clearUndoHistory();
                auto* rendered = Helpers::renderSelectedTracksToAudioTrack(*edit, selection);
                expect(rendered != nullptr);
                if (rendered != nullptr) {
                    expectEquals(tracktion::getAudioTracks(*edit).size(), trackCount + 1);
                    expect(selection.getSelectedObject(0) == rendered);
                    expect(source->isMuted(false));
                    expectEquals(rendered->getClips().size(), 1);
                    expectEquals(renders.findChildFiles(File::findFiles, false, "*.wav").size(), 1);
                    TestHelpers::flushMessageQueue();
                    expect(edit->getUndoManager().canUndo());
                    edit->undo();
                    expectEquals(tracktion::getAudioTracks(*edit).size(), trackCount);
                    expectEquals(int(source->isMuted(false)), int(initiallyMuted));
                    Helpers::removeUnusedRenderFiles(*edit);
                }
                selection.selectOnly(source);
            }

            beginTest("A render to PSG needs MIDI to PSG on the selected track");
            source->setMute(false);
            testUI.warning.clear();
            expect(!Helpers::canRenderSelectedTrackToPsg(selection));
            expect(Helpers::renderSelectedTrackToPsgTrack(*edit, selection) == nullptr);
            checkUnchanged(false);
            expect(testUI.warning.contains("MIDI to PSG"));

            beginTest("A render to PSG keeps what the chip is told: a file, and a clip on a new track with a chip");
            registerPlugins(engine);
            source->pluginList.insertPlugin(edit->getPluginCache().createNewPlugin(uZX::NotesToPsgPlugin::xmlTypeName, {}),
                                            0, nullptr);
            testUI.warning.clear();
            expect(Helpers::renderSelectedTrackToPsgTrack(*edit, selection) == nullptr, "a track without notes");
            checkUnchanged(false);
            expect(testUI.warning.contains("sent nothing to the chip"), testUI.warning);

            // A4 for a tenth of a second, in a clip of 0.15 s
            dynamic_cast<tracktion::MidiClip*>(source->getClips()[0])
                ->getSequence()
                .addNote(69, tracktion::BeatPosition(), tracktion::BeatDuration::fromBeats(0.2), 127, 0, nullptr);
            edit->getUndoManager().clearUndoHistory();
            testUI.warning.clear();
            expect(Helpers::canRenderSelectedTrackToPsg(selection));

            testEngine.clipLimit = 0;
            expect(Helpers::renderSelectedTrackToPsgTrack(*edit, selection) == nullptr,
                   "a track that takes no clip is rolled back");
            expectEquals(tracktion::getAudioTracks(*edit).size(), trackCount);
            expect(!source->isMuted(false) && selection.getSelectedObject(0) == source);
            expect(testUI.warning.contains("Renders folder"), "and the warning says where the file is");
            for (const auto& left : renders.findChildFiles(File::findFiles, false))
                expect(left.deleteFile());
            testEngine.clipLimit = 1500;
            edit->getUndoManager().clearUndoHistory();
            testUI.warning.clear();

            auto* rendered = Helpers::renderSelectedTrackToPsgTrack(*edit, selection);
            expect(rendered != nullptr, testUI.warning);
            if (rendered != nullptr) {
                expectEquals(tracktion::getAudioTracks(*edit).size(), trackCount + 1);
                expect(selection.getSelectedObject(0) == rendered);
                expect(source->isMuted(false));
                expectEquals(rendered->getClips().size(), 1);
                expect(dynamic_cast<PsgClip*>(rendered->getClips()[0]) != nullptr, "a PSG clip");
                expect(rendered->pluginList.findFirstPluginOfType<uZX::AYChipPlugin>() != nullptr, "and a chip to play it");

                const auto files = renders.findChildFiles(File::findFiles, false, "*.psg");
                expectEquals(files.size(), 1);
                expectEquals(renders.findChildFiles(File::findFiles, false).size(), 1, "the audio it played is not kept");
                if (files.size() == 1) {
                    uZX::PsgFile file(files[0]);
                    expect(file.ensureRead());
                    const auto& frames = file.getData().frames;
                    expect(frames.size() >= 6, "0.15 s at 50 frames a second, or the frame the note ends in");
                    if (frames.size() >= 6) {
                        expectEquals(int(frames[0].getVolume(0)), 15, "the note starts at full volume");
                        expectEquals(int(frames[0].getTonePeriod(0)), 252, "A4 at the chip's default clock");
                        // Tracktion ends a note a hair early, so the frame before the tenth of a second it lasts
                        size_t end = 1;
                        while (end < frames.size() && !frames[end].isSet(uZX::PsgRegType::VolumeA))
                            ++end;
                        expect(end == 4 || end == 5, "and ends a tenth of a second on: frame " + String(int(end)));
                        expect(end < frames.size() && frames[end].getVolume(0) == 0);
                    }
                    expect(files[0].deleteFile());
                }
                // Past Tracktion's 350 ms undo timer, as a slow machine is: the track's deferred sort still
                // belongs to the render's undo step
                Thread::sleep(400);
                TestHelpers::flushMessageQueue();
                expect(edit->getUndoManager().canUndo());
                edit->undo();
                expectEquals(tracktion::getAudioTracks(*edit).size(), trackCount);
                expect(!source->isMuted(false));
            }

            beginTest("The MPE chord example renders to a PSG of the chord it plays");
            {
                // tests/fixtures/MPE chord.uzx, see scripts/make_mpe_fixture.py: a cluster that opens, over two
                // seconds of four, into C3, B3 and G4 with the envelope at E3 as a triangle
                auto chord = tracktion::loadEditFromFile(engine, File(UZX_FIXTURES_DIR).getChildFile("MPE chord.uzx"));
                const auto chordFile = root.getChildFile("MPE chord.uzx");
                chord->editFileRetriever = [chordFile] { return chordFile; };
                expect(chordFile.create().wasOk());
                tracktion::SelectionManager chordSelection(engine);
                auto* chordTrack = tracktion::getAudioTracks(*chord).getFirst();
                chordSelection.selectOnly(chordTrack);
                testUI.warning.clear();

                // The chip is not played for a render that keeps no sound, and is there again after it
                auto* chip = chordTrack->pluginList.findFirstPluginOfType<uZX::AYChipPlugin>();
                expect(chip != nullptr);
                if (chip == nullptr)
                    return;
                bool playsChip = true;
                testUI.onTask = [&](auto& job) {
                    playsChip = !chip->isDisabled();
                    job.signalJobShouldExit();
                };
                expect(Helpers::renderSelectedTrackToPsgTrack(*chord, chordSelection) == nullptr, "cancelled");
                expect(!playsChip && !chip->isDisabled());
                expect(testUI.warning.isEmpty(), testUI.warning);
                expect(EditFileOps::getRendersDirectory(*chord).findChildFiles(File::findFiles, false).isEmpty());
                testUI.onTask = nullptr;
                expect(Helpers::renderSelectedTrackToPsgTrack(*chord, chordSelection) != nullptr, testUI.warning);
                expect(!chip->isDisabled());

                const auto files = EditFileOps::getRendersDirectory(*chord).findChildFiles(File::findFiles, false, "*.psg");
                expectEquals(files.size(), 1);
                if (files.size() == 1) {
                    uZX::PsgFile file(files[0]);
                    expect(file.ensureRead());
                    // What a chip that played the file holds after each frame
                    std::vector<uZX::PsgRegsFrame> held;
                    uZX::PsgRegsFrame chip;
                    int shapeWrites = 0;
                    for (const auto& frame : file.getData().frames) {
                        chip.update(frame);
                        held.push_back(chip);
                        shapeWrites += frame.hasEnvelopeShapeSet() ? 1 : 0;
                    }
                    expect(held.size() >= 200, "four seconds at 50 frames a second");
                    if (held.size() >= 200) {
                        const auto periods = [](const uZX::PsgRegsFrame& regs) {
                            juce::Array<int> all;
                            for (size_t n = 0; n < 3; ++n)
                                all.addUsingDefaultSort(int(regs.getTonePeriod(n)));
                            return all;
                        };
                        // 1773400 / 16 / the frequency of G4, B3 and C3; / 512 / that of E3 for the envelope, a triangle
                        expect(periods(held[150]) == juce::Array<int> {283, 449, 847}, "in tune from two seconds on");
                        expectEquals(int(held[150].getEnvelopePeriod()), 21);
                        expect(periods(held[0]) != periods(held[150]) && periods(held[50]) != periods(held[150]),
                               "and gliding there before");
                        expectEquals(int(held[150].getEnvelopeShape()), 14);
                        expectEquals(shapeWrites, 1, "the shape is written once: the envelope runs on");
                        for (size_t n = 0; n < 3; ++n) {
                            expect(held[150].getVolume(n) == 15 || held[150].getEnvMod(n), "every voice sounds");
                            expect(held.back().getVolume(n) == 0 && !held.back().getEnvMod(n),
                                   "and the file ends in silence");
                        }
                    }
                    // To take the file: UZX_RENDER_PSG_TO=<file.psg> uZXTests RenderTrack
                    if (const File copy(juce::SystemStats::getEnvironmentVariable("UZX_RENDER_PSG_TO", {})); copy != File())
                        expect(files[0].copyFileTo(copy));
                }
            }
        }
        expect(root.deleteRecursively());
    }
};

static RenderTrackTest renderTrackTest;

class AddMidiClipTest : public juce::UnitTest
{
public:
    AddMidiClipTest() : UnitTest("AddMidiClip", "MoTool") {}

    void runTest() override {
        auto& engine = *tracktion::Engine::getEngines()[0];

        beginTest("On the selected track: four bars from the start of the playhead's bar, in MPE mode, selected");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selection(engine);
            auto* track = tracktion::getAudioTracks(*edit)[0];
            selection.selectOnly(track);
            edit->getTransport().setPosition(5_tp);  // in the third bar, of 2 s each

            expect(Helpers::canAddMidiClip(*edit, selection));
            const auto clip = addClip(*edit, selection);
            expectEquals(track->getClips().size(), 1);
            if (expectRange(clip.get(), 4.0, 12.0)) {
                expect(clip->getTrack() == track);
                expectEquals(clip->getName(), String("MIDI"));
                expect(dynamic_cast<PsgClip*>(clip.get()) == nullptr, "a MIDI clip");
                expect(clip->getMPEMode(), "each note on a channel of its own");
                expectEquals(clip->getSequence().getNotes().size(), 0);
                expect(selection.isSelected(clip.get()) && selection.getNumObjectsSelected() == 1, "the selection");
            }
        }

        beginTest("A playhead on a bar line is in the bar that starts there, and a clip may start where one ends");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selection(engine);
            selection.selectOnly(tracktion::getAudioTracks(*edit)[0]);
            // Bars of 24/13 s: no bar line but the first is a time a double holds
            edit->tempoSequence.getTempos()[0]->setBpm(130.0);
            const auto barLine = [&](int bar) {
                return edit->tempoSequence.toTime(tracktion::tempo::BarsAndBeats {bar, {}, 0}).inSeconds();
            };
            expectWithinAbsoluteError(barLine(1), 24.0 / 13.0, 1.0e-9);

            // A hair before the line, as a time read back from a saved project may be
            auto& transport = edit->getTransport();
            transport.setPosition(tracktion::TimePosition::fromSeconds(barLine(3) - 4.0e-7));
            for (const int bar : {3, 7, 11, 15}) {
                expect(Helpers::canAddMidiClip(*edit, selection), "from bar " + String(bar + 1));
                // From the second on, the clip before is selected: the next goes on its track
                const auto clip = addClip(*edit, selection);
                if (! expectRange(clip.get(), barLine(bar), barLine(bar + 4)))
                    break;
                transport.setPosition(clip->getPosition().getEnd());
            }
        }

        beginTest("With a clip selected, on that clip's track");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selection(engine);
            auto* first = tracktion::getAudioTracks(*edit)[0];
            auto* second = Helpers::addAndSelectAudioTrack(*edit, selection);
            const auto later = second->insertMIDIClip("Later", {20_tp, 22_tp}, &selection);
            expect(selection.isSelected(later.get()) && ! selection.isSelected(second));

            const auto clip = addClip(*edit, selection);
            if (expectRange(clip.get(), 0.0, 8.0))
                expect(clip->getTrack() == second);
            expectEquals(first->getClips().size(), 0);
        }

        beginTest("Over the loop range when one is set, which the whole of the edit is not");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selection(engine);
            auto* other = tracktion::getAudioTracks(*edit)[0];
            auto* track = Helpers::addAndSelectAudioTrack(*edit, selection);
            auto& transport = edit->getTransport();
            transport.setPosition(20.5_tp);

            // An edit of ten seconds, with the loop range that a project has until another is set
            expect(other->insertMIDIClip("Tune", {0_tp, 10_tp}, nullptr) != nullptr);
            TestHelpers::flushMessageQueue();
            transport.setLoopRange({0_tp, 10_tp});
            expectRange(addClip(*edit, selection).get(), 20.0, 28.0);

            selection.selectOnly(track);
            transport.setLoopRange({3.3_tp, 7.7_tp});
            expectRange(addClip(*edit, selection).get(), 3.3, 7.7);
            expectEquals(track->getClips().size(), 2);
        }

        beginTest("The loop range the app keeps over the whole project counts as none, as the project grows");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            const PlayWholeEdit wholeEdit(*edit);
            tracktion::SelectionManager selection(engine);
            auto* other = tracktion::getAudioTracks(*edit)[0];
            auto* track = Helpers::addAndSelectAudioTrack(*edit, selection);
            auto& transport = edit->getTransport();
            expect(other->insertMIDIClip("Tune", {0_tp, 10_tp}, nullptr) != nullptr);
            TestHelpers::flushMessageQueue();
            edit->getUndoManager().clearUndoHistory();
            expectWithinAbsoluteError(transport.getLoopRange().getEnd().inSeconds(), 10.0, 1.0e-9, "the loop range");

            // Each command's messages run before the next command, as in the app: the loop range has followed
            const auto addAt = [&](tracktion::TimePosition playhead) {
                selection.selectOnly(track);
                transport.setPosition(playhead);
                return addClip(*edit, selection);
            };
            expectRange(addAt(20.5_tp).get(), 20.0, 28.0);
            expectWithinAbsoluteError(transport.getLoopRange().getEnd().inSeconds(), 28.0, 1.0e-9, "it followed");
            expectRange(addAt(40.5_tp).get(), 40.0, 48.0);
            expectEquals(track->getClips().size(), 2);

            edit->undo();
            TestHelpers::flushMessageQueue();
            expectEquals(track->getClips().size(), 1, "one undo step a clip");
            expectWithinAbsoluteError(transport.getLoopRange().getEnd().inSeconds(), 28.0, 1.0e-9, "it followed back");
            expectRange(addAt(32.5_tp).get(), 32.0, 40.0);
        }

        beginTest("It ends where the next clip starts, and is not added where it would start inside a clip");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selection(engine);
            auto* track = tracktion::getAudioTracks(*edit)[0];
            // The first one ends a hair after a bar line, as a time read back from a saved project may
            expect(track->insertMIDIClip("Taken", {9_tp, 12.0000004_tp}, nullptr) != nullptr);
            expect(track->insertMIDIClip("Later", {30_tp, 31_tp}, nullptr) != nullptr);
            TestHelpers::flushMessageQueue();
            edit->getUndoManager().clearUndoHistory();
            auto& transport = edit->getTransport();

            // The bar that starts at 10 s is inside the first clip, and the one at 30 s is where the second starts
            for (const auto inside : {10.5_tp, 30.5_tp}) {
                selection.selectOnly(track);
                transport.setPosition(inside);
                expect(! Helpers::canAddMidiClip(*edit, selection));
                expect(Helpers::addMidiClip(*edit, selection) == nullptr);
                expectEquals(track->getClips().size(), 2);
                expectEquals(devicesOf(*track), mixer, "and the track gets no devices for it");
                expect(! edit->getUndoManager().canUndo());
            }

            transport.setPosition(5_tp);
            expectRange(addClip(*edit, selection).get(), 4.0, 9.0);

            // A clip that ends where the bar starts is not in the way; the next one ends this clip
            selection.selectOnly(track);
            transport.setPosition(13.9_tp);
            expectRange(addClip(*edit, selection).get(), 12.0, 20.0);

            selection.selectOnly(track);
            transport.setLoopRange({25_tp, 40_tp});
            expectRange(addClip(*edit, selection).get(), 25.0, 30.0);
        }

        beginTest("A new track gets what plays the clip, in front of Volume & Pan and Level Meter, and a note sounds");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selection(engine);
            auto* track = Helpers::addAndSelectAudioTrack(*edit, selection);
            expectEquals(devicesOf(*track), mixer, "as Add > Audio Track leaves it");

            const auto clip = addClip(*edit, selection);
            expectEquals(devicesOf(*track), instrument + " " + converter + " " + chip + " " + mixer);
            auto* ay = track->pluginList.findFirstPluginOfType<uZX::AYChipPlugin>();
            auto* toPsg = track->pluginList.findFirstPluginOfType<uZX::NotesToPsgPlugin>();
            if (expectRange(clip.get(), 0.0, 8.0) && ay != nullptr && toPsg != nullptr) {
                // A4 in the first beat and D5 in the third, of half a second each
                for (const auto& [note, beat] : {std::pair {69, 0.0}, std::pair {74, 2.0}})
                    clip->getSequence().addNote(note, tracktion::BeatPosition::fromBeats(beat),
                                                tracktion::BeatDuration::fromBeats(1.0), 100, 0, nullptr);
                // The tone periods of the chip's channels that sound, after `blocks` more of playback
                const auto soundingAfter = [&](int blocks) {
                    TestHelpers::processBlocks(engine, blocks);
                    const auto regs = ay->getChipRegisters();
                    StringArray periods;
                    for (size_t channel = 0; channel < 3; ++channel)
                        if (regs.getVolume(channel) > 0 && regs.getToneOn(channel))
                            periods.add(String(int(regs.getTonePeriod(channel))));
                    return periods.joinIntoString(" ");
                };
                const auto periodOf = [&](int note) {
                    return String(toPsg->getTuningSystem().midiNoteToPeriod(note, TuningSystem::PeriodMode::Tone));
                };

                engine.getDeviceManager().dispatchPendingUpdates();
                edit->dispatchPendingUpdatesSynchronously();
                auto& transport = edit->getTransport();
                transport.setPosition(0_tp);
                transport.play(false);
                // Blocks of 512 samples at 44.1 kHz: 0.25 s, 0.75 s and 1.25 s into the clip
                expectEquals(soundingAfter(22), periodOf(69), "one chip channel plays the A4, in tune");
                expectEquals(soundingAfter(43), String(), "nothing between the notes");
                expectEquals(soundingAfter(43), periodOf(74), "then the D5");
                expect(periodOf(69) != periodOf(74) && periodOf(69).getIntValue() > 0);

                transport.stop(false, false);
                TestHelpers::processBlocks(engine, 4);
            }
        }

        beginTest("A track with MIDI to PSG keeps its devices as they are");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selection(engine);
            auto* track = tracktion::getAudioTracks(*edit)[0];
            selection.selectOnly(track);
            // After the chip, where it plays nothing: the user's chain all the same
            insertDevice(*track, uZX::AYChipPlugin::xmlTypeName, 0);
            insertDevice(*track, uZX::NotesToPsgPlugin::xmlTypeName, 1);
            const auto devices = chip + " " + converter + " " + mixer;
            expectEquals(devicesOf(*track), devices);

            expect(Helpers::ensureMidiDevicesOnTrack(*track));
            expectEquals(devicesOf(*track), devices);
            expectRange(addClip(*edit, selection).get(), 0.0, 8.0);
            expectEquals(devicesOf(*track), devices);
        }

        beginTest("A track with an instrument of another kind keeps its devices, and plays the clip through it");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selection(engine);
            auto* track = tracktion::getAudioTracks(*edit)[0];
            selection.selectOnly(track);
            insertDevice(*track, tracktion::FourOscPlugin::xmlTypeName, 0);
            const auto devices = String(tracktion::FourOscPlugin::xmlTypeName) + " " + mixer;

            expect(Helpers::ensureMidiDevicesOnTrack(*track));
            const auto clip = addClip(*edit, selection);
            expectEquals(devicesOf(*track), devices);
            if (expectRange(clip.get(), 0.0, 8.0)) {
                clip->getSequence().addNote(69, {}, tracktion::BeatDuration::fromBeats(4.0), 100, 0, nullptr);
                expectGreaterThan(peakOf(engine, *edit, 0.0, 0.5), 0.05f, "the synth plays the note");
            }
        }

        beginTest("A track with an instrument and a chip gets MIDI to PSG alone, in front of the chip");
        for (const bool instrumentFirst : {true, false}) {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selection(engine);
            auto* track = tracktion::getAudioTracks(*edit)[0];
            selection.selectOnly(track);
            insertDevice(*track, uZX::AYChipPlugin::xmlTypeName, 0);
            insertDevice(*track, uZX::ChipInstrumentPlugin::xmlTypeName, instrumentFirst ? 0 : 1);

            expect(addClip(*edit, selection) != nullptr);
            // An instrument behind the chip stays there, where it plays nothing: the user's own order
            expectEquals(devicesOf(*track), instrumentFirst ? instrument + " " + converter + " " + chip + " " + mixer
                                                            : converter + " " + chip + " " + instrument + " " + mixer);
        }

        beginTest("A PSG clip is heard through its chip alone: not behind the devices of MIDI clips");
        {
            const String synth = tracktion::FourOscPlugin::xmlTypeName;
            // The devices in front of the chip, then the one after it
            const std::pair<String, String> chains[] = {
                {"", ""}, {instrument, ""}, {converter, ""}, {instrument + " " + converter, ""}, {"", synth}};
            for (const auto& [before, after] : chains) {
                auto edit = tracktion::Edit::createSingleTrackEdit(engine);
                auto* track = tracktion::getAudioTracks(*edit)[0];
                auto data = makePsgData();
                expect(PsgClip::insertTo(*track, data, {{0_tp, 1_tp}, {}}) != nullptr);
                Helpers::ensureAYPluginOnTrack(*track);
                if (after.isNotEmpty())
                    insertDevice(*track, after.toRawUTF8(), 1);
                const auto inFront = StringArray::fromTokens(before, false);
                for (int i = 0; i < inFront.size(); ++i)
                    insertDevice(*track, inFront[i].toRawUTF8(), i);

                const float peak = peakOf(engine, *edit, 0.0, 0.5);
                if (before.isEmpty() && after.isEmpty())
                    expectGreaterThan(peak, 0.1f, devicesOf(*track));
                else
                    expectLessThan(peak, 0.001f, devicesOf(*track));
            }
        }

        beginTest("A PSG clip played through the instrument leaves it deaf to the notes of a MIDI clip");
        for (const bool psgPlayed : {false, true}) {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            auto* track = tracktion::getAudioTracks(*edit)[0];
            auto data = makePsgData();
            expect(PsgClip::insertTo(*track, data, {{0_tp, 1_tp}, {}}) != nullptr);
            for (const auto& device : {chip, converter, instrument})
                insertDevice(*track, device.toRawUTF8(), 0);
            auto clip = track->insertMIDIClip("MIDI", {2_tp, 4_tp}, nullptr);
            clip->setMPEMode(true);
            clip->getSequence().addNote(69, {}, tracktion::BeatDuration::fromBeats(4.0), 100, 0, nullptr);

            if (psgPlayed) {
                expectLessThan(peakOf(engine, *edit, 0.0, 0.5), 0.001f, "the PSG clip");
                expectLessThan(peakOf(engine, *edit, 2.0, 0.5), 0.001f, "the MIDI clip after it");
            } else {
                expectGreaterThan(peakOf(engine, *edit, 2.0, 0.5), 0.05f, "the MIDI clip before any PSG clip played");
            }
        }

        beginTest("An audio clip is heard on a track without an AY chip, and not behind one");
        {
            const juce::TemporaryFile sine(".wav");
            expect(writeSine(sine.getFile()));
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selection(engine);
            auto* track = tracktion::getAudioTracks(*edit)[0];
            expect(track->insertWaveClip("Sine", sine.getFile(), {{0_tp, 2_tp}, {}}, false) != nullptr);
            // The engine reads the file on a thread of its own, and plays silence until it has
            float asItIs = 0.0f;
            for (int attempt = 0; attempt < 100 && asItIs < 0.1f; ++attempt) {
                asItIs = peakOf(engine, *edit, 0.0, 0.5);
                if (asItIs < 0.1f)
                    juce::Thread::sleep(20);
            }
            expectGreaterThan(asItIs, 0.1f, "as it is");

            // So the track gets no chip for a MIDI clip
            selection.selectOnly(track);
            edit->getTransport().setPosition(10_tp);
            expect(! Helpers::canAddMidiClip(*edit, selection));
            expect(! Helpers::ensureMidiDevicesOnTrack(*track));
            expect(addClip(*edit, selection) == nullptr);
            expectEquals(devicesOf(*track), mixer);
            expectGreaterThan(peakOf(engine, *edit, 0.0, 0.5), 0.1f, "after the command");

            // A track that has a chip already loses nothing more to the other two devices
            insertDevice(*track, uZX::AYChipPlugin::xmlTypeName, 0);
            expectLessThan(peakOf(engine, *edit, 0.0, 0.5), 0.001f, "behind a chip");
            edit->getTransport().setPosition(10_tp);
            expect(Helpers::canAddMidiClip(*edit, selection));
            expectRange(addClip(*edit, selection).get(), 10.0, 18.0);
            expectEquals(devicesOf(*track), instrument + " " + converter + " " + chip + " " + mixer);
        }

        beginTest("A track with an AY chip gets the two devices in front of that chip, and no other chip");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selection(engine);
            auto* track = tracktion::getAudioTracks(*edit)[0];
            selection.selectOnly(track);
            const String volume = tracktion::VolumeAndPanPlugin::xmlTypeName;
            insertDevice(*track, uZX::AYChipPlugin::xmlTypeName, 0);
            insertDevice(*track, tracktion::VolumeAndPanPlugin::xmlTypeName, 0);
            expectEquals(devicesOf(*track), volume + " " + chip + " " + mixer);

            expect(addClip(*edit, selection) != nullptr);
            expectEquals(devicesOf(*track), volume + " " + instrument + " " + converter + " " + chip + " " + mixer);
        }

        beginTest("A track with an instrument keeps it, and gets MIDI to PSG and a chip after it");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selection(engine);
            auto* track = tracktion::getAudioTracks(*edit)[0];
            selection.selectOnly(track);
            const String volume = tracktion::VolumeAndPanPlugin::xmlTypeName;
            insertDevice(*track, uZX::ChipInstrumentPlugin::xmlTypeName, 0);
            insertDevice(*track, tracktion::VolumeAndPanPlugin::xmlTypeName, 0);

            expect(addClip(*edit, selection) != nullptr);
            expectEquals(devicesOf(*track), volume + " " + instrument + " " + converter + " " + chip + " " + mixer);
        }

        beginTest("One undo takes the clip and its devices away, on a machine too slow for Tracktion's undo timer too");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            // Past the new edit's own timer, which restarts the undo timer
            juce::MessageManager::getInstance()->runDispatchLoopUntil(400);
            tracktion::SelectionManager selection(engine);
            auto* track = tracktion::getAudioTracks(*edit)[0];
            selection.selectOnly(track);
            auto& undo = edit->getUndoManager();

            // An earlier step, whose 350 ms come due while this thread is busy: the timer's message is then
            // queued before the one that sorts the track's children after the clip is added
            undo.beginNewTransaction("Earlier");
            track->setName("Earlier");
            TestHelpers::flushMessageQueue();
            Thread::sleep(1000);
            const auto before = track->state.createCopy();

            const auto added = Helpers::addMidiClip(*edit, selection);
            expect(added != nullptr);
            TestHelpers::flushMessageQueue();
            const auto with = instrument + " " + converter + " " + chip + " " + mixer;
            expectEquals(devicesOf(*track), with);
            expectEquals(undo.getUndoDescription(), String("Add MIDI Clip"));
            // The clip has its track's colour, as a PSG clip made there would
            const auto trackColour = getTrackColour(track->getIndexInEditTrackList());
            expect(added != nullptr && added->getColour() == trackColour, "the track's colour");
            expect(added != nullptr && added->getColour() != added->getDefaultColour());

            edit->undo();
            expectEquals(track->getClips().size(), 0, "the clip");
            expectEquals(devicesOf(*track), mixer, "and its devices");
            expect(track->state.isEquivalentTo(before), "the track is as it was");
            expectEquals(undo.getUndoDescription(), String("Earlier"), "and the step before is next");

            edit->redo();
            expectEquals(track->getClips().size(), 1);
            expectEquals(devicesOf(*track), with);
            if (auto* back = dynamic_cast<tracktion::MidiClip*>(track->getClips().getFirst())) {
                expect(back->getMPEMode(), "in MPE mode again");
                expect(back->getColour() == trackColour, "and in its track's colour");
            }

            edit->undo();
            edit->undo();
            expectEquals(track->getName(), String("Track 1"), "the second undo is the earlier step");
            expect(! undo.canUndo());
        }

        beginTest("With no track and no clip selected nothing is added");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selection(engine);
            auto* track = tracktion::getAudioTracks(*edit)[0];
            edit->getUndoManager().clearUndoHistory();

            expect(! Helpers::canAddMidiClip(*edit, selection));
            expect(Helpers::addMidiClip(*edit, selection) == nullptr);
            // A device of the track is neither
            selection.selectOnly(track->pluginList[0]);
            expect(! Helpers::canAddMidiClip(*edit, selection));
            expect(Helpers::addMidiClip(*edit, selection) == nullptr);
            expectEquals(track->getClips().size(), 0);
            expect(! edit->getUndoManager().canUndo());

            // Nor is a track of another project
            auto other = tracktion::Edit::createSingleTrackEdit(engine);
            auto* foreign = tracktion::getAudioTracks(*other)[0];
            selection.selectOnly(foreign);
            expect(! Helpers::canAddMidiClip(*edit, selection));
            expect(Helpers::addMidiClip(*edit, selection) == nullptr);
            expectEquals(foreign->getClips().size(), 0);
            expectEquals(track->getClips().size(), 0);
            selection.deselectAll();
        }

        beginTest("The track the selection means is the selected track, else the selected clip's, else the selected notes'");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selection(engine);
            auto* first = tracktion::getAudioTracks(*edit)[0];
            auto* second = Helpers::addAudioTrackAfter(*edit, first);
            const auto clip = second->insertMIDIClip("Clip", {0_tp, 2_tp}, nullptr);
            expect(Helpers::getTrackOfSelection(selection) == nullptr, "nothing selected");
            selection.selectOnly(first);
            expect(Helpers::getTrackOfSelection(selection) == first);
            selection.selectOnly(clip.get());
            expect(Helpers::getTrackOfSelection(selection) == second);
            selection.selectOnly(first->pluginList[0]);
            expect(Helpers::getTrackOfSelection(selection) == nullptr, "a device is neither");

            // Selected notes, as a note editor selects them: the track of the clips their selection holds
            auto* note = clip->getSequence().addNote(60, {}, tracktion::BeatDuration::fromBeats(1.0), 100, 0, nullptr);
            {
                tracktion::SelectedMidiEvents events(*clip);
                events.setSelected(selection, juce::Array<tracktion::MidiNote*> {note}, false);
                expect(selection.isSelected(events) && selection.getNumObjectsSelected() == 1);
                expect(Helpers::getTrackOfSelection(selection) == second, "selected notes: their clip's track");
                selection.selectOnly(first);
                expect(Helpers::getTrackOfSelection(selection) == first, "a track selected after them");
                // The last selected note deleted: the engine takes its selection out of the manager
                events.setSelected(selection, juce::Array<tracktion::MidiNote*> {note}, false);
                expect(Helpers::getTrackOfSelection(selection) == second);
                clip->getSequence().removeNote(*note, nullptr);
                expect(! selection.isSelected(events) && selection.getNumObjectsSelected() == 0);
                expect(Helpers::getTrackOfSelection(selection) == nullptr, "no note is selected any more: no track");
            }
            TestHelpers::flushMessageQueue();
        }

        runTestsWithOwnEngine();
    }

private:
    const String instrument = uZX::ChipInstrumentPlugin::xmlTypeName;
    const String converter = uZX::NotesToPsgPlugin::xmlTypeName;
    const String chip = uZX::AYChipPlugin::xmlTypeName;
    // What every track ends with: Volume & Pan and Level Meter
    const String mixer = String(tracktion::VolumeAndPanPlugin::xmlTypeName) + " "
                         + tracktion::LevelMeterPlugin::xmlTypeName;

    /** Runs the command and the messages it queues, which an edit must not be deleted in front of. */
    static tracktion::MidiClip::Ptr addClip(tracktion::Edit& edit, tracktion::SelectionManager& selection) {
        auto clip = Helpers::addMidiClip(edit, selection);
        TestHelpers::flushMessageQueue();
        return clip;
    }

    /** The types of the track's devices, in their order. */
    static String devicesOf(tracktion::AudioTrack& track) {
        StringArray types;
        for (auto* plugin : track.pluginList)
            types.add(plugin->getPluginType());
        return types.joinIntoString(" ");
    }

    static void insertDevice(tracktion::AudioTrack& track, const char* type, int index) {
        track.pluginList.insertPlugin(track.edit.getPluginCache().createNewPlugin(type, {}), index, nullptr);
    }

    /** The peak of what is heard in `seconds` of the edit, played from `from`. */
    static float peakOf(tracktion::Engine& engine, tracktion::Edit& edit, double from, double seconds) {
        TestHelpers::flushMessageQueue();
        engine.getDeviceManager().dispatchPendingUpdates();
        edit.dispatchPendingUpdatesSynchronously();
        auto& transport = edit.getTransport();
        transport.setPosition(tracktion::TimePosition::fromSeconds(from));
        transport.play(false);

        auto& audioIO = engine.getDeviceManager().getHostedAudioDeviceInterface();
        juce::AudioBuffer<float> block(2, 512);
        juce::MidiBuffer midi;
        float peak = 0.0f;
        const int blocks = roundToInt(seconds * engine.getDeviceManager().getSampleRate() / block.getNumSamples());
        for (int i = 0; i < blocks; ++i) {
            block.clear();
            audioIO.processBlock(block, midi);
            peak = jmax(peak, block.getMagnitude(0, block.getNumSamples()));
        }
        transport.stop(false, false);
        TestHelpers::processBlocks(engine, 4);
        return peak;
    }

    /** Two seconds of a tone at half of full scale, as a file an audio clip plays. */
    static bool writeSine(const File& file) {
        const double sampleRate = 44100.0;
        juce::AudioBuffer<float> sine(1, roundToInt(2.0 * sampleRate));
        for (int i = 0; i < sine.getNumSamples(); ++i) {
            const double phase = juce::MathConstants<double>::twoPi * 440.0 * i / sampleRate;
            sine.setSample(0, i, 0.5f * static_cast<float>(std::sin(phase)));
        }
        std::unique_ptr<juce::OutputStream> out = file.createOutputStream();
        juce::WavAudioFormat wav;
        const auto writer = wav.createWriterFor(
            out, juce::AudioFormatWriterOptions().withSampleRate(sampleRate).withNumChannels(1).withBitsPerSample(16));
        return writer != nullptr && writer->writeFromAudioSampleBuffer(sine, 0, sine.getNumSamples());
    }

    /** A second of a tone on channel A. */
    static uZX::PsgData makePsgData() {
        using uZX::PsgRegType;
        std::vector<uZX::PsgRegsFrame> frames(51);
        frames[0] = {{PsgRegType::TonePeriodFineA, 0x23}, {PsgRegType::TonePeriodCoarseA, 0x01},
                     {PsgRegType::Mixer, 0x3E}, {PsgRegType::VolumeA, 0x0F}};
        frames[50] = {{PsgRegType::VolumeA, 0x00}};
        return {std::move(frames), {50.0, 1}};
    }

    /** Checks that there is a clip, from `start` to `end` in seconds; false if there is none. */
    bool expectRange(const tracktion::Clip* clip, double start, double end) {
        expect(clip != nullptr, "a clip is added");
        if (clip == nullptr)
            return false;
        expectWithinAbsoluteError(clip->getPosition().getStart().inSeconds(), start, 1.0e-9, "start");
        expectWithinAbsoluteError(clip->getPosition().getEnd().inSeconds(), end, 1.0e-9, "end");
        return true;
    }

    /** What the user is told, and an edit's limits: with an engine that shows both. */
    void runTestsWithOwnEngine() {
        const juce::TemporaryFile workspace(String {});
        const auto root = workspace.getFile();
        expect(root.createDirectory().wasOk());
        {
            auto ui = std::make_unique<TestUI>();
            auto behaviour = std::make_unique<TestEngine>();
            auto& testUI = *ui;
            auto& testEngine = *behaviour;
            tracktion::Engine engine(std::make_unique<TestStorage>(root), std::move(ui), std::move(behaviour));
            tracktion::HostedAudioDeviceInterface::Parameters deviceParams;
            deviceParams.useMidiDevices = false;
            engine.getDeviceManager().getHostedAudioDeviceInterface().initialise(deviceParams);
            registerPlugins(engine);

            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selection(engine);
            auto* track = tracktion::getAudioTracks(*edit)[0];
            auto& undo = edit->getUndoManager();
            // Runs the command where it adds nothing, and gives what it told the user
            const auto refused = [&] {
                const auto before = track->state.createCopy();
                undo.clearUndoHistory();
                testUI.warning.clear();
                expect(Helpers::addMidiClip(*edit, selection) == nullptr);
                expect(track->state.isEquivalentTo(before), "the track is as it was");
                expect(! undo.canUndo() && ! undo.canRedo());
                return testUI.warning;
            };

            beginTest("With nothing selected the user is told to select a track");
            expect(refused().contains("Select a track"));

            beginTest("A track with no room for the devices gets none of them, and no clip");
            selection.selectOnly(track);
            testEngine.pluginLimit = 4;  // it has two, and three are to come
            expect(! Helpers::ensureMidiDevicesOnTrack(*track));
            expect(! Helpers::canAddMidiClip(*edit, selection), "the menu item is off");
            expect(refused().contains("no room"));
            testEngine.pluginLimit = 5;
            expect(Helpers::canAddMidiClip(*edit, selection), "room for the three");
            testEngine.pluginLimit = 16;

            beginTest("A track that takes no more clips loses the devices again, and the steps to redo stay");
            testEngine.clipLimit = 0;
            expect(refused().contains("more clips"), "as Tracktion says it");
            undo.beginNewTransaction("Rename");
            track->setName("Renamed");
            edit->undo();
            expect(Helpers::addMidiClip(*edit, selection) == nullptr);
            expectEquals(devicesOf(*track), mixer);
            expect(! undo.canUndo());
            expectEquals(undo.getRedoDescription(), String("Rename"), "the step undone before can still be redone");
            edit->redo();
            expectEquals(track->getName(), String("Renamed"));
            testEngine.clipLimit = 1500;

            beginTest("A track that holds a PSG clip is refused, whatever its devices: one of the two would be silent");
            auto data = makePsgData();
            expect(PsgClip::insertTo(*track, data, {{20_tp, 21_tp}, {}}) != nullptr);
            Helpers::ensureAYPluginOnTrack(*track);
            TestHelpers::flushMessageQueue();
            selection.selectOnly(track);
            expect(! Helpers::canAddMidiClip(*edit, selection), "the menu item is off");
            expect(! Helpers::ensureMidiDevicesOnTrack(*track));
            expect(refused().contains("A PSG clip and a MIDI clip can't share a track"));
            expectEquals(devicesOf(*track), chip + " " + mixer);
            // With MIDI to PSG too, as the user may have added it: the PSG clip is silent there already
            insertDevice(*track, uZX::NotesToPsgPlugin::xmlTypeName, 0);
            expect(! Helpers::canAddMidiClip(*edit, selection));
            expect(! Helpers::ensureMidiDevicesOnTrack(*track));
            expect(refused().contains("A PSG clip and a MIDI clip can't share a track"));
            expectEquals(devicesOf(*track), converter + " " + chip + " " + mixer);

            beginTest("A track with an audio clip and no AY chip is refused: the chip would silence the clip");
            auto* audio = Helpers::addAndSelectAudioTrack(*edit, selection);
            expect(audio->insertWaveClip("Audio", File(), {{20_tp, 2_td}, {}}, false) != nullptr);
            TestHelpers::flushMessageQueue();
            track = audio;
            expect(! Helpers::canAddMidiClip(*edit, selection), "the menu item is off");
            expect(refused().contains("would silence this track's audio clips"));
            expectEquals(devicesOf(*audio), mixer);

            beginTest("Where the clip would start inside another, the user is told so");
            auto* empty = Helpers::addAndSelectAudioTrack(*edit, selection);
            expect(empty->insertMIDIClip("Taken", {0_tp, 3_tp}, nullptr) != nullptr);
            track = empty;
            expect(refused().contains("There is a clip"));
        }
        expect(root.deleteRecursively());
    }
};

static AddMidiClipTest addMidiClipTest;

}  // namespace MoTool::Tests
