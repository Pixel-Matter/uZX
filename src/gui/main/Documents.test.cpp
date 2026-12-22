#include <JuceHeader.h>

#include "../../plugins/uZX/aychip/AYPluginEditor.h"
#include "../../plugins/uZX/scope/ScopePluginUI.h"
#include "../../util/Helpers.h"
#include "../../util/TestHelpers.h"
#include "../common/LevelMeter.h"
#include "../common/LookAndFeel.h"
#include "../devices/LevelMeterUI.h"
#include "../timeline/PsgClipComponent.h"
#include "../timeline/Ruler.h"
#include "../timeline/TempoInspector.h"
#include "../timeline/TrackComponents.h"
#include "../timeline/TuningPickerComponent.h"
#include "../tuning/TuningPreview.h"
#include "MainDocument.h"
#include "PlayerDocument.h"

#include <algorithm>
#include <functional>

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
        /** Sets the project up before it plays. */
        std::function<void(tracktion::Edit&)> prepare = {};
        /** Makes the picture from the window and its 2x snapshot; without it, the snapshot is the picture. */
        std::function<juce::Image(PlayerDocumentComponent&, const EditViewState&, const juce::Image&)> finish = {};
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
                                 Shot{"turbo-sound", "nIkO, Pator - Virtualism", 800, 40.0, 8.0},
                                 Shot{"window-parts", chip, 640, 92.16, 6.0, false, -1.0, {}, numberWindowParts},
                                 Shot{"loop-strip", chip, 640, 92.16, 6.0, false, -1.0, loopTwoBars, cropLoopStrip},
                                 Shot{"ay-chip", chip, 400, 92.16, 6.0, false, -1.0, muteAndSolo, cropChip},
                                 Shot{"frame-hover", chip, 640, 92.16, 2.0, false, -1.0, {}, hoverFrame}})
            takePlayer(shot, folder);

        auto edit = tracktion::Edit::createSingleTrackEdit(*tracktion::Engine::getEngines()[0]);
        const auto clips = Helpers::importPsgFiles(*edit, {TestHelpers::demoFile(chip)});
        expect(!clips.isEmpty());
        if (clips.isEmpty())
            return;
        write(snapshot(*createTempoInspector(*clips.getFirst())), folder.getChildFile("tempo-inspector.png"));
        TuningPickerComponent picker(*clips.getFirst());
        picker.setSize(560, 400);  // as TuningPickerComponent::show opens it
        write(snapshot(picker), folder.getChildFile("tuning-and-key.png"));

        TuningViewModel tuning(*edit);
        TuningPlayer tuningPlayer(tuning);
        TuningPreviewComponent tables(tuning, tuningPlayer);
        tables.setSize(1200, 748);
        write(snapshot(tables), folder.getChildFile("tuning-tables.png"));
    }

    //==============================================================================
    /** What a picture is made of, found by type so it follows the layout. */
    template <typename Type>
    static void find(juce::Component& parent, juce::Array<Type*>& found) {
        for (auto* child : parent.getChildren()) {
            if (auto* match = dynamic_cast<Type*>(child); match != nullptr && child->isVisible())
                found.add(match);
            find(*child, found);
        }
    }

    template <typename Type>
    static juce::Rectangle<int> boundsOf(PlayerDocumentComponent& player) {
        juce::Array<Type*> found;
        find(player, found);
        jassert(!found.isEmpty());
        return player.getLocalArea(found.getFirst(), found.getFirst()->getLocalBounds());
    }

    /** `area` of the window with room left of it and above it, for callouts; draw in the window's coordinates. */
    static juce::Image crop(const juce::Image& window, juce::Rectangle<int> area, int left, int top,
                            const std::function<void(juce::Graphics&)>& draw = {}) {
        juce::Image image(juce::Image::RGB, (area.getWidth() + left) * 2, (area.getHeight() + top) * 2, true);
        juce::Graphics g(image);
        g.fillAll(Colors::Theme::backgroundDark);
        g.drawImageAt(window.getClippedImage(area * 2), left * 2, top * 2);
        g.addTransform(juce::AffineTransform::translation((float) (left - area.getX()), (float) (top - area.getY()))
                           .scaled(2.0f));
        if (draw)
            draw(g);
        return image;
    }

    /** A numbered disc, and a line from it to what it names. */
    static void callout(juce::Graphics& g, int number, juce::Point<int> disc, juce::Point<int> target) {
        const auto circle = juce::Rectangle<float>(22.0f, 22.0f).withCentre(disc.toFloat());
        g.setColour(Colors::Theme::highlight);
        g.drawLine({disc.toFloat(), target.toFloat()}, 1.5f);
        g.fillEllipse(circle);
        g.setColour(Colors::Theme::dark);
        g.setFont(juce::Font(Fonts::ui(Fonts::menu)).boldened());
        g.drawText(juce::String(number), circle, juce::Justification::centred, false);
    }

    /** The numbers of the Window Reference's tables in the user guide. */
    static juce::Image numberWindowParts(PlayerDocumentComponent& player, const EditViewState&, const juce::Image& window) {
        constexpr int margin = 36;
        return crop(window, player.getLocalBounds(), margin, margin, [&player](juce::Graphics& g) {
            int number = 0;
            const auto above = [&](juce::Rectangle<int> part) {
                callout(g, ++number, {part.getCentreX(), -margin / 2}, {part.getCentreX(), part.getY()});
            };
            const auto beside = [&](juce::Rectangle<int> part, int y) {
                callout(g, ++number, {-margin / 2, y}, {part.getX(), y});
            };
            juce::Array<TransportBar*> bars;
            find(player, bars);
            juce::Array<juce::Button*> buttons;
            find(*bars.getFirst(), buttons);
            std::sort(buttons.begin(), buttons.end(), [](auto* a, auto* b) { return a->getX() < b->getX(); });
            for (auto* button : buttons)  // Rewind, Play, Loop and Follow
                above(player.getLocalArea(button, button->getLocalBounds()));
            above(boundsOf<CpuLoadMeter>(player));
            juce::Array<juce::Slider*> knobs;
            find(*bars.getFirst(), knobs);
            above(player.getLocalArea(knobs.getFirst(), knobs.getFirst()->getLocalBounds()));
            above(boundsOf<MasterLevelMeter>(player));

            const auto ruler = boundsOf<RulerComponent>(player);
            beside(ruler, ruler.getCentreY());
            const auto keys = boundsOf<TrackKeysComponent>(player);
            beside(keys, keys.getY() + keys.getHeight() / 3);
            const auto notes = boundsOf<TrackBodyComponent>(player);
            const juce::Point<int> inNotes {notes.getX() + notes.getWidth() / 8, notes.getY() + 40};
            callout(g, ++number, inNotes, inNotes);
            const auto chip = boundsOf<uZX::AYPluginUI>(player);
            const juce::Point<int> inChip {chip.getCentreX() + 20, chip.getY() + 56};
            callout(g, ++number, inChip, inChip);
            const auto meter = boundsOf<LevelMeterUI>(player);
            callout(g, ++number, {meter.getX() - 26, meter.getY() + 56}, {meter.getX() + 4, meter.getY() + 56});
        });
    }

    static void loopTwoBars(tracktion::Edit& edit) {
        auto& transport = edit.getTransport();
        transport.setLoopRange({tracktion::TimePosition::fromSeconds(92.16), tracktion::TimePosition::fromSeconds(95.04)});
        transport.looping = true;
    }

    static juce::Image cropLoopStrip(PlayerDocumentComponent& player, const EditViewState&, const juce::Image& window) {
        const auto ruler = boundsOf<RulerComponent>(player);
        return crop(window, ruler.withWidth(800).withHeight(ruler.getHeight() + 130), 36, 8, [ruler](juce::Graphics& g) {
            const int quarter = ruler.getHeight() / 4;
            callout(g, 1, {ruler.getX() - 18, ruler.getY() + quarter - 2}, {ruler.getX(), ruler.getY() + quarter});
            callout(g, 2, {ruler.getX() - 18, ruler.getBottom() - quarter + 8}, {ruler.getX(), ruler.getBottom() - quarter});
        });
    }

    static uZX::AYChipPlugin& chipOf(tracktion::Edit& edit) {
        return Helpers::ensureAYPluginOnTrack(*tracktion::getAudioTracks(edit).getFirst());
    }

    /** A and C soloed, B muted. */
    static void muteAndSolo(tracktion::Edit& edit) {
        auto& chip = chipOf(edit);
        chip.channelMuter.getChannelParam(1).setStoredValue(false);
        chip.toggleSolo(0);
        chip.toggleSolo(2);
    }

    static juce::Image cropChip(PlayerDocumentComponent& player, const EditViewState&, const juce::Image& window) {
        return crop(window, boundsOf<uZX::AYPluginUI>(player).getUnion(boundsOf<LevelMeterUI>(player)).expanded(4), 0, 0);
    }

    /** The table that resting the pointer on a frame shows, where it shows it. */
    static juce::Image hoverFrame(PlayerDocumentComponent& player, const EditViewState& view, const juce::Image& window) {
        juce::Array<PsgClipComponent*> clips;
        find(player, clips);
        auto* clip = dynamic_cast<PsgClip*>(&clips.getFirst()->getClip());
        const auto time = tracktion::TimePosition::fromSeconds(92.98);
        const auto body = boundsOf<TrackBodyComponent>(player);
        const juce::Point<int> pointer {body.getX() + juce::roundToInt(view.zoom.timeToX(time)),
                                        body.getY() + body.getHeight() / 2};
        const auto hover = createPsgFrameHover(describePsgClipFrame(*clip, time, false));
        const auto table = hover->getLocalBounds().withPosition(pointer.translated(24, 6));
        const auto area = table.expanded(150, 90).constrainedWithin(body);
        return crop(window, area, 0, 0, [&](juce::Graphics& g) {
            g.drawImage(hover->createComponentSnapshot(hover->getLocalBounds(), true, 2.0f), table.toFloat());
            juce::Path arrow;
            arrow.startNewSubPath(pointer.toFloat());
            for (auto [x, y] : {std::pair {0.0f, 16.0f}, {3.8f, 12.6f}, {6.3f, 18.4f},
                                {8.8f, 17.3f}, {6.4f, 11.7f}, {11.4f, 11.4f}})
                arrow.lineTo(pointer.toFloat().translated(x, y));
            arrow.closeSubPath();
            g.setColour(Colors::Theme::dark);
            g.fillPath(arrow);
            g.setColour(Colors::Theme::light);
            g.strokePath(arrow, juce::PathStrokeType(1.0f));
        });
    }

    void takePlayer(const Shot& shot, const juce::File& folder) {
        constexpr int width = 1280;
        auto& engine = *tracktion::Engine::getEngines()[0];
        auto edit = tracktion::Edit::createSingleTrackEdit(engine);
        auto* track = tracktion::getAudioTracks(*edit).getFirst();  // as the Player, the first chip in the empty track
        expect(!Helpers::importPsgFiles(*edit, {TestHelpers::demoFile(shot.tune)}, {}, track).isEmpty(), shot.tune);
        if (shot.prepare)
            shot.prepare(*edit);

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
        const auto window = snapshot(player);
        write(shot.finish ? shot.finish(player, view, window) : window, folder.getChildFile(juce::String(shot.name) + ".png"));
        transport.stop(false, false);
    }

    static void refreshScopes(juce::Component& component) {
        if (auto* scope = dynamic_cast<uZX::WaveformDisplay*>(&component))
            scope->refresh();
        for (auto* child : component.getChildren())
            refreshScopes(*child);
    }

    /** At 2x, over the background a window gives its content. */
    static juce::Image snapshot(juce::Component& content) {
        const auto drawn = content.createComponentSnapshot(content.getLocalBounds(), true, 2.0f);
        juce::Image image(juce::Image::RGB, drawn.getWidth(), drawn.getHeight(), true);
        juce::Graphics g(image);
        g.fillAll(content.findColour(juce::ResizableWindow::backgroundColourId));
        g.drawImageAt(drawn, 0, 0);
        return image;
    }

    void write(const juce::Image& image, const juce::File& file) {
        file.deleteFile();
        juce::FileOutputStream stream(file);
        expect(stream.openedOk() && juce::PNGImageFormat().writeImageToStream(image, stream), file.getFileName());
    }
};

static DocumentsTests documentsTests;

}  // namespace MoTool
