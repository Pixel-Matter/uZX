#include "ProjectMetadata.h"

#include <JuceHeader.h>

namespace MoTool::Tests {

class ProjectMetadataTests : public juce::UnitTest
{
public:
    ProjectMetadataTests() : juce::UnitTest("ProjectMetadata", "MoTool") {}

    void runTest() override {
        namespace PM = ProjectMetadata;
        auto& engine = *tracktion::Engine::getEngines()[0];

        beginTest("A new project has none, and makes up no year");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            expectEquals(PM::get(*edit).size(), 0);
        }

        beginTest("Set pairs read back in order, survive a save as XML, and are one undo step");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            juce::StringPairArray pairs;
            pairs.set("title", juce::String::fromUTF8("Тест"));
            pairs.set("artist", "Megus");
            pairs.set("ripped_by", "Me");
            pairs.set("genre", "");
            PM::set(*edit, pairs);

            const auto stored = PM::get(*edit);
            expectEquals(stored.getAllKeys().joinIntoString(","), juce::String("title,artist,ripped_by"));
            expectEquals(stored["ripped_by"], juce::String("Me"));
            expectEquals(edit->getEditMetadata().artist, juce::String("Megus"), "Tracktion's own key");

            const auto xml = edit->state.createXml();
            auto reloaded =
                tracktion::Edit::createEdit({engine,
                                             juce::ValueTree::fromXml(*xml),
                                             tracktion::ProjectItemID::createNewID(tracktion::ProjectID(0))});
            expect(PM::get(*reloaded) == stored, "read back from XML");

            edit->getUndoManager().undo();
            expectEquals(PM::get(*edit).size(), 0);
            edit->getUndoManager().redo();
            expect(PM::get(*edit) == stored);

            pairs.remove("ripped_by");
            PM::set(*edit, pairs);
            expect(!PM::get(*edit).containsKey("ripped_by"), "a pair left out is gone");
        }

        beginTest("Setting the same pairs again changes nothing");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            juce::StringPairArray pairs;
            pairs.set("title", "Tune");
            PM::set(*edit, pairs);
            edit->getUndoManager().beginNewTransaction();
            PM::set(*edit, pairs);
            edit->getUndoManager().undo();
            expectEquals(PM::get(*edit).size(), 0, "the one undo step was the first set");
        }

        beginTest("An opened tune fills only what the project has no value for");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            juce::StringPairArray own;
            own.set("title", "Mine");
            PM::set(*edit, own);

            juce::StringPairArray tune;
            tune.set("title", "Theirs");
            tune.set("artist", "Someone");
            PM::fillEmpty(*edit, tune);
            expectEquals(PM::get(*edit)["title"], juce::String("Mine"));
            expectEquals(PM::get(*edit)["artist"], juce::String("Someone"));
        }

        beginTest("Anything typed as a key becomes one");
        {
            expectEquals(PM::toKey("Ripped by"), juce::String("ripped_by"));
            expectEquals(PM::toKey("  --Party--  "), juce::String("party"));
            expectEquals(PM::toKey("2nd place"), juce::String("_2nd_place"));
            expectEquals(PM::toKey(juce::String::fromUTF8("автор")), juce::String());
        }

        beginTest("key=value lines read back what they were made from, and a bad line is named");
        {
            juce::StringPairArray pairs;
            pairs.set("party", "CC 2005");
            pairs.set("place", "1 = first");
            juce::StringPairArray read;
            expect(PM::parseLines(PM::toLines(pairs) + "\n\n", read).wasOk());
            expect(read == pairs);

            juce::StringPairArray bad;
            const auto result = PM::parseLines("party=CC\nno equals here", bad);
            expect(result.failed());
            expect(result.getErrorMessage().startsWith("Line 2"), result.getErrorMessage());
            expect(PM::parseLines("=value", bad).failed(), "no key");
        }

        beginTest("A key's label is its field's");
        {
            expectEquals(PM::labelFor("artist"), juce::String("Author"));
            expectEquals(PM::labelFor("place"), juce::String("Place"));
            expectEquals(PM::labelFor("ripped_by"), juce::String("ripped_by"));
        }
    }
};

static ProjectMetadataTests projectMetadataTests;

}  // namespace MoTool::Tests
