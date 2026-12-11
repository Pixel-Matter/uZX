#include "DemoTunes.h"

#include <JuceHeader.h>

#include "../models/ProjectMetadata.h"
#include "../models/PsgClip.h"
#include "Helpers.h"

namespace MoTool::Tests {

class DemoTunesTest : public juce::UnitTest
{
public:
    DemoTunesTest() : UnitTest("DemoTunes", "MoTool") {}

    void runTest() override {
        auto& engine = *tracktion::Engine::getEngines()[0];
        const auto folder =
            File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("uzx-demos", "", false);

        beginTest("A tune is written once, left with its time while it is the same, and replaced when it differs");
        {
            const char bytes[] = "PSG\x1a";
            const DemoTunes::Tune tune{"Author - Title.psg", bytes, 4};
            const auto file = DemoTunes::writeFile(tune, folder);
            expect(file.existsAsFile(), "the folder is made too");

            const Time past(2020, 0, 1, 12, 0);
            file.setLastModificationTime(past);
            expect(DemoTunes::writeFile(tune, folder) == file);
            expect(file.getLastModificationTime() == past, "the working copy of an unchanged tune stays current");

            file.replaceWithText("changed");
            DemoTunes::writeFile(tune, folder);
            MemoryBlock written;
            expect(file.loadFileAsData(written) && written.matches(bytes, 4));
        }

        beginTest("Every demo the Player comes with opens, with the title and author that credit it");
        {
            const auto tunes = DemoTunes::getAll();
            expect(!tunes.isEmpty());
            for (const auto& tune : tunes) {
                const auto file = DemoTunes::writeFile(tune, folder);
                expect(Helpers::isTuneFile(file), tune.fileName);
                auto edit = tracktion::Edit::createSingleTrackEdit(engine);
                expect(!Helpers::importPsgFiles(*edit, {file}).isEmpty(), tune.fileName);
                const auto metadata = ProjectMetadata::get(*edit);
                expect(metadata["title"].isNotEmpty() && metadata["artist"].isNotEmpty(), tune.fileName);
            }
        }

        folder.deleteRecursively();
    }
};

static DemoTunesTest demoTunesTest;

}  // namespace MoTool::Tests
