#include <JuceHeader.h>

#include "EditState.h"
#include "OpenedView.h"
#include "../util/TestHelpers.h"

namespace MoTool::Tests {

class OpenedViewTests : public juce::UnitTest
{
public:
    OpenedViewTests() : UnitTest("OpenedView", "MoTool") {}

    void runTest() override {
        using namespace tracktion::literals;
        auto& engine = *tracktion::Engine::getEngines()[0];
        const auto root = File::createTempFile("opened-view");
        root.createDirectory();
        const auto file = root.getChildFile("song.uzx");
        {
            auto edit = tracktion::createEmptyEdit(engine, file);
            edit->ensureNumberOfAudioTracks(1);
            EditFileOps::stampEditFormatVersion(*edit);
            EditFileOps::saveEdit(*edit, false, true, false);
        }
        tracktion::SelectionManager selection(engine);

        /** An edit as the app has it: opened, shown, and let go by close(). */
        struct Opened
        {
            Opened(tracktion::Engine& e, const File& f, tracktion::SelectionManager& s)
                : edit(tracktion::loadEditFromFile(e, f)), view(*edit, s) {
                TestHelpers::flushMessageQueue();
                edit->resetChangedStatus();
                opened = std::make_unique<OpenedView>(*edit);
            }
            void close() { opened->autoSave(); }

            std::unique_ptr<tracktion::Edit> edit;
            EditViewState view;
            std::unique_ptr<OpenedView> opened;
        };
        const auto playheadIn = [&] { return Opened(engine, file, selection).edit->getTransport().getPosition(); };

        beginTest("A project that is only opened is not written");
        {
            const auto before = file.loadFileAsString();
            Opened(engine, file, selection).close();
            expect(file.loadFileAsString() == before);
        }

        beginTest("The zoom and the playhead are there again, with nothing changed and nothing to undo");
        {
            Opened song(engine, file, selection);
            song.view.zoom.setRange({2_tp, 6_tp});
            song.edit->getTransport().setPosition(3_tp);
            TestHelpers::flushMessageQueue();
            expect(! song.edit->hasChangedSinceSaved() && ! song.edit->getUndoManager().canUndo());
            const auto scale = song.view.zoom.getTimePerPixel();
            song.close();

            Opened again(engine, file, selection);
            expectWithinAbsoluteError(again.view.zoom.getStart().inSeconds(), 2.0, 1.0e-6);
            expectWithinAbsoluteError(again.view.zoom.getTimePerPixel().inSeconds(), scale.inSeconds(), 1.0e-9);
            expectWithinAbsoluteError(again.edit->getTransport().getPosition().inSeconds(), 3.0, 1.0e-6);
        }

        beginTest("A view moved after a save is kept too");
        {
            Opened song(engine, file, selection);
            tracktion::getAudioTracks(*song.edit).getFirst()->setMute(true);
            EditFileOps::saveEdit(*song.edit, false, true, false);
            song.edit->getTransport().setPosition(4_tp);
            song.close();
            expectWithinAbsoluteError(playheadIn().inSeconds(), 4.0, 1.0e-6);
        }

        beginTest("A file that another program wrote since is not written over");
        {
            Opened song(engine, file, selection);
            song.edit->getTransport().setPosition(5_tp);
            auto xml = parseXML(file);
            expect(xml != nullptr);
            if (xml == nullptr)
                return;
            xml->setAttribute(tracktion::IDs::lastSignificantChange, "1");
            expect(xml->writeTo(file));
            file.setLastModificationTime(Time::getCurrentTime() + RelativeTime::minutes(1));
            const auto theirs = file.loadFileAsString();
            song.close();
            expect(file.loadFileAsString() == theirs);
        }

        beginTest("A file in an older format stays in it");
        {
            auto xml = parseXML(file);
            xml->setAttribute("uzxFormatVersion", EditFileOps::editFormatVersion - 1);
            expect(xml->writeTo(file));
            const auto older = file.loadFileAsString();
            Opened song(engine, file, selection);
            song.edit->getTransport().setPosition(6_tp);
            song.close();
            expect(file.loadFileAsString() == older);
        }

        root.deleteRecursively();
    }
};

static OpenedViewTests openedViewTests;

}  // namespace MoTool::Tests
