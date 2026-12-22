#include <JuceHeader.h>

#include "../../plugins/uZX/scope/ScopePluginUI.h"
#include "../../util/Helpers.h"
#include "../../util/TestHelpers.h"
#include "../timeline/TempoInspector.h"
#include "../timeline/TuningPickerComponent.h"
#include "MainDocument.h"
#include "PlayerDocument.h"

namespace MoTool {

class DocumentsTests : public UnitTest
{
public:
    DocumentsTests() : UnitTest("Documents", "MoTool") {}

    void runTest() override {
        auto& engine = *tracktion::Engine::getEngines()[0];
        const auto hasTooltipWindow = [](Component& document) {
            for (auto* child : document.getChildren())
                if (dynamic_cast<TooltipWindow*>(child) != nullptr)
                    return true;
            return false;
        };

        beginTest("The Player's and Studio's windows show tooltips");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selectionManager(engine);
            EditViewState viewState(*edit, selectionManager);
            PlayerDocumentComponent player(*edit, viewState);
            expect(hasTooltipWindow(player), "Player");
            MainDocumentComponent studio(*edit, viewState);
            expect(hasTooltipWindow(studio), "Studio");
        }

        takeScreenshots();
    }

private:
    /** What a screenshot shows: a demo tune playing at a moment, and the seconds in view around it, or from `viewStart`. */
    struct Shot
    {
        const char* name;
        const char* tune;
        int height;
        double time, seconds;
        bool viz = false;
        double viewStart = -1.0;
    };

    /** Development aid, run only when UZX_SCREENSHOTS names a folder: writes the user guide's pictures of the Player
        there at 2x, <name>.png each. scripts/illustrate_user_guide.py runs it. */
    void takeScreenshots() {
        const auto folderName = juce::SystemStats::getEnvironmentVariable("UZX_SCREENSHOTS", {});
        if (folderName.isEmpty())
            return;
        beginTest("Screenshots to UZX_SCREENSHOTS");
        const juce::File folder(folderName);
        const char* const chip = "Megus - Chocolate Chip";
        for (const auto& shot : {Shot{"player-window", chip, 720, 92.16, 6.0},
                                 Shot{"viz-mode", chip, 720, 92.16, 6.0, true},
                                 Shot{"whole-tune", chip, 720, 92.16, 173.54, false, 0.0},
                                 Shot{"turbo-sound", "nIkO, Pator - Virtualism", 800, 40.0, 8.0}})
            takePlayer(shot, folder);

        auto edit = tracktion::Edit::createSingleTrackEdit(*tracktion::Engine::getEngines()[0]);
        const auto clips = Helpers::importPsgFiles(*edit, {TestHelpers::demoFile(chip)});
        expect(!clips.isEmpty());
        if (clips.isEmpty())
            return;
        write(*createTempoInspector(*clips.getFirst()), folder.getChildFile("tempo-inspector.png"));
        TuningPickerComponent picker(*clips.getFirst());
        picker.setSize(560, 400);  // as TuningPickerComponent::show opens it
        write(picker, folder.getChildFile("tuning-and-key.png"));
    }

    void takePlayer(const Shot& shot, const juce::File& folder) {
        constexpr int width = 1280;
        auto& engine = *tracktion::Engine::getEngines()[0];
        auto edit = tracktion::Edit::createSingleTrackEdit(engine);
        auto* track = tracktion::getAudioTracks(*edit).getFirst();  // as the Player, the first chip in the empty track
        expect(!Helpers::importPsgFiles(*edit, {TestHelpers::demoFile(shot.tune)}, {}, track).isEmpty(), shot.tune);

        tracktion::SelectionManager selection(engine);
        EditViewState view(*edit, selection);
        VizOptions options;
        options.decorations = VizOptions::Decorations::always;
        view.showAsPlayer(shot.viz, options);
        view.footersWidth = width * 24 / 100;  // wider than they open, for the scopes
        view.vizScopesWidth = width / 3;
        PlayerDocumentComponent player(*edit, view);
        player.setSize(width, shot.height);

        // Half a second plays, at about its own pace: the scopes fill with it, and the meters read it on their timers
        auto& transport = edit->getTransport();
        engine.getDeviceManager().dispatchPendingUpdates();
        edit->dispatchPendingUpdatesSynchronously();
        transport.setPosition(tracktion::TimePosition::fromSeconds(shot.time));
        transport.play(false);
        const double sampleRate = engine.getDeviceManager().getSampleRate();
        for (int block = 0; block * 512 < sampleRate / 2.0; block += 3) {
            TestHelpers::processBlocks(engine, 3);
            juce::MessageManager::getInstance()->runDispatchLoopUntil(35);
        }

        auto& zoom = view.zoom;
        const auto length = tracktion::TimeDuration::fromSeconds(shot.seconds);
        zoom.setRange({tracktion::TimePosition(), length});
        zoom.showOfflineFrame(transport.getPosition());  // scrolls to the playhead, as while following it
        if (shot.viewStart >= 0.0) {
            zoom.setFollowsPlayback(false);
            zoom.setRange({tracktion::TimePosition::fromSeconds(shot.viewStart), length});
        }
        TestHelpers::flushMessageQueue();
        refreshScopes(player);
        write(player, folder.getChildFile(juce::String(shot.name) + ".png"));
        transport.stop(false, false);
    }

    static void refreshScopes(juce::Component& component) {
        if (auto* scope = dynamic_cast<uZX::WaveformDisplay*>(&component))
            scope->refresh();
        for (auto* child : component.getChildren())
            refreshScopes(*child);
    }

    /** At 2x, over the background a window gives its content. */
    void write(juce::Component& content, const juce::File& file) {
        const auto snapshot = content.createComponentSnapshot(content.getLocalBounds(), true, 2.0f);
        juce::Image image(juce::Image::RGB, snapshot.getWidth(), snapshot.getHeight(), true);
        {
            juce::Graphics g(image);
            g.fillAll(content.findColour(juce::ResizableWindow::backgroundColourId));
            g.drawImageAt(snapshot, 0, 0);
        }
        file.deleteFile();
        juce::FileOutputStream stream(file);
        expect(stream.openedOk() && juce::PNGImageFormat().writeImageToStream(image, stream), file.getFileName());
    }
};

static DocumentsTests documentsTests;

}  // namespace MoTool
