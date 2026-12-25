#include <JuceHeader.h>

#include "PsgParamEditorComponent.h"
#include "../common/LookAndFeel.h"
#include "../../formats/psg/PsgData.h"

namespace MoTool::Tests {

class PsgParamEditorTests : public juce::UnitTest {
public:
    PsgParamEditorTests() : UnitTest("PsgParamEditor", "MoTool") {}

    void runTest() override {
        auto& engine = *te::Engine::getEngines()[0];
        auto edit = te::Edit::createSingleTrackEdit(engine);
        uZX::PsgData data {{{{uZX::PsgRegType::VolumeA, 12}}}, {50.0, 1}};
        auto clip = PsgClip::insertTo(*te::getAudioTracks(*edit)[0], data,
                                      {{te::TimePosition(), te::TimeDuration::fromSeconds(1.0)}, {}}, "clip");
        te::SelectionManager selection(engine);
        EditViewState view(*edit, selection);
        view.zoom.setViewWidthPx(400);
        view.zoom.setRange({te::TimePosition(), te::TimeDuration::fromSeconds(1.0)});
        TimelineGrid grid(view);
        PsgParamEditorComponent editor(view, grid);
        editor.setSize(400, 100);
        editor.setCurrentParam(PsgParamType::VolumeA);
        // The selection's change message is delivered here, not left to the loop's 50 ms, which a busy CI
        // runner can let pass before the message comes
        const auto settle = [&] {
            selection.dispatchPendingMessages();
            MessageManager::getInstance()->runDispatchLoopUntil(50);
        };

        beginTest("Without a PSG clip there is nothing to hit");
        expect(! editor.hasClip());
        expect(! editor.hitTest(0, 20));

        beginTest("Shows the clip it is given and keeps it while a track is selected");
        selection.selectOnly(clip.get());
        settle();
        expect(! editor.hasClip(), "selecting a clip does not show it");
        editor.setClip(clip.get());
        expect(editor.hasClip());
        expect(editor.hitTest(0, 20), "volume 12 of 15 is drawn at y 20");
        selection.selectOnly(te::getAudioTracks(*edit)[0]);
        settle();
        expect(editor.hasClip());
        editor.setClip(nullptr);
        expect(! editor.hasClip());
        expect(! editor.hitTest(0, 20));
        editor.setClip(clip.get());

        beginTest("The clip it is given is drawn lit whatever is selected: its parameter's name, and the same line");
        {
            const auto snapshot = [&] { return editor.createComponentSnapshot(editor.getLocalBounds(), true, 1.0f); };
            const auto same = [](const Image& a, const Image& b) {
                for (int y = 0; y < a.getHeight(); ++y)
                    for (int x = 0; x < a.getWidth(); ++x)
                        if (a.getPixelAt(x, y) != b.getPixelAt(x, y))
                            return false;
                return a.getBounds() == b.getBounds();
            };
            selection.deselectAll();
            settle();
            const auto unselected = snapshot();
            expect(unselected.getPixelAt(9, 2) == Colors::Theme::light, "the box of the parameter's name, at the top left");
            expect(unselected.getPixelAt(390, 2) != Colors::Theme::light);
            selection.selectOnly(clip.get());
            settle();
            expect(same(unselected, snapshot()), "selected, the clip looks the same");
            selection.selectOnly(te::getAudioTracks(*edit)[0]);
            settle();
        }

        beginTest("A parameter set once is a line to the clip's end, and one never set has none");
        {
            // The clip's one frame sets channel A's volume to 12, drawn at y 20.6, and nothing else
            const auto snapshot = [&](PsgParamType row) {
                editor.setCurrentParam(row);
                return editor.createComponentSnapshot(editor.getLocalBounds(), true, 1.0f);
            };
            const auto volume = snapshot(PsgParamType::VolumeA), unset = snapshot(PsgParamType::VolumeB);
            editor.setCurrentParam(PsgParamType::VolumeA);
            for (const int x : {10, 100, 200, 300, 397})  // right of the point at the frame itself
                expect(volume.getPixelAt(x, 20).getBrightness() > volume.getPixelAt(x, 40).getBrightness() + 0.15f,
                       "the line at x " + String(x));
            bool none = true;
            for (int y = 17; y < 100; ++y)  // below the box of the parameter's name
                none = none && unset.getPixelAt(200, y) == unset.getPixelAt(200, 17);
            expect(none, "no line for channel B's volume, which the clip never sets");
            expect(editor.hitTest(200, 20) && editor.hitTest(397, 20), "the line is hit all along");
            expect(! editor.hitTest(200, 60));
        }

        beginTest("A click on the line selects the clip");
        editor.mouseDown({Desktop::getInstance().getMainMouseSource(), {0.0f, 20.0f}, ModifierKeys::leftButtonModifier,
                          0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &editor, &editor, Time::getCurrentTime(), {0.0f, 20.0f},
                          Time::getCurrentTime(), 1, false});
        expect(selection.isSelected(clip.get()));

        beginTest("The envelope's rows mark each restart, the same shape again too");
        {
            // The shape is written at 0.25 s and again, the same, at 0.5 s: the line stays flat there
            std::vector<uZX::PsgRegsFrame> frames(50);
            frames[0] = {{uZX::PsgRegType::VolumeA, 12}};
            frames[12] = {{uZX::PsgRegType::EnvelopeShape, 8}};
            frames[25] = {{uZX::PsgRegType::EnvelopeShape, 8}};
            uZX::PsgData tune {std::move(frames), {50.0, 1}};
            auto restarting = PsgClip::insertTo(*te::getAudioTracks(*edit)[0], tune,
                                                {{te::TimePosition::fromSeconds(2.0), te::TimeDuration::fromSeconds(1.0)}, {}}, "restarts");
            view.zoom.setRange({te::TimePosition::fromSeconds(2.0), te::TimeDuration::fromSeconds(1.0)});
            editor.setClip(restarting.get());
            selection.selectOnly(restarting.get());
            settle();
            const auto pixelBelowLine = [&](PsgParamType row, int x) {
                editor.setCurrentParam(row);
                // A finished snapshot: on Windows an image gets what is drawn only when its Graphics ends
                return editor.createComponentSnapshot(editor.getLocalBounds(), true, 1.0f).getPixelAt(x, 95);
            };
            // Against another row of the same clip, which has the same grid and no marks
            const auto isMarked = [&](int x) {
                return pixelBelowLine(PsgParamType::EnvelopeShape, x) != pixelBelowLine(PsgParamType::VolumeA, x);
            };
            expect(isMarked(200), "the restart at 0.5 s");
            expect(isMarked(96), "the first write at 0.24 s");
            expect(! isMarked(300), "nothing at 0.75 s");
            expect(pixelBelowLine(PsgParamType::RetriggerEnvelope, 200) == pixelBelowLine(PsgParamType::EnvelopeShape, 200),
                   "the retrigger row has them too");
            restarting->removeFromParent();
            editor.setCurrentParam(PsgParamType::VolumeA);
            editor.setClip(clip.get());
            selection.selectOnly(clip.get());
            settle();
        }

        beginTest("Forgets a deleted clip instead of reading its frames");
        clip->removeFromParent();
        clip = nullptr;
        settle();
        expect(! editor.hasClip());
        expect(! editor.hitTest(0, 20));

        beginTest("A value changed before the view holds level until the next change");
        uZX::PsgData steps {std::vector<uZX::PsgRegsFrame>(50), {50.0, 1}};
        // Every frame sets something, so the frames between the volume changes stay in the clip
        for (size_t i = 0; i < steps.frames.size(); ++i)
            steps.frames[i] = {{uZX::PsgRegType::VolumeB, static_cast<uint8_t>(i % 16)}};
        steps.frames[0] = {{uZX::PsgRegType::VolumeA, 15}};
        steps.frames[1] = {{uZX::PsgRegType::VolumeA, 0}};
        steps.frames[49] = {{uZX::PsgRegType::VolumeA, 15}};
        clip = PsgClip::insertTo(*te::getAudioTracks(*edit)[0], steps,
                                 {{te::TimePosition(), te::TimeDuration::fromSeconds(1.0)}, {}}, "steps");
        editor.setClip(clip.get());
        selection.selectOnly(clip.get());
        // The view starts after the drop to 0 at frame 1
        view.zoom.setRange({te::TimePosition::fromSeconds(0.1), te::TimePosition::fromSeconds(1.0)});
        settle();
        const auto image = editor.createComponentSnapshot(editor.getLocalBounds(), true, 1.0f);
        bool level = true;
        for (int y = 2; y < 90; ++y)
            level = level && image.getPixelAt(200, y) == image.getPixelAt(200, 2);
        expect(level, "no line crosses the middle of the view above the 0 level");

        beginTest("The last value holds to the clip's end, and no further");
        {
            // Volume 15, then 6 from 0.6 s on, in a clip one second long: 15 is drawn at y 1 and 6 at y 59.8
            uZX::PsgData held {std::vector<uZX::PsgRegsFrame>(50), {50.0, 1}};
            for (size_t i = 0; i < held.frames.size(); ++i)
                held.frames[i] = {{uZX::PsgRegType::VolumeB, static_cast<uint8_t>(i % 16)}};
            held.frames[0] = {{uZX::PsgRegType::VolumeA, 15}};
            held.frames[30] = {{uZX::PsgRegType::VolumeA, 6}};
            clip->removeFromParent();
            clip = PsgClip::insertTo(*te::getAudioTracks(*edit)[0], held,
                                     {{te::TimePosition(), te::TimeDuration::fromSeconds(1.0)}, {}}, "held");
            editor.setClip(clip.get());
            const auto isLineAt = [&](int x, int y) {
                const auto shown = editor.createComponentSnapshot(editor.getLocalBounds(), true, 1.0f);
                // Lighter than the same column further down, which a grid line can cross too
                return jmax(shown.getPixelAt(x, y - 1).getBrightness(), shown.getPixelAt(x, y).getBrightness())
                       > shown.getPixelAt(x, y + 10).getBrightness() + 0.15f;
            };
            // Two seconds across the view's 400 pixels: the change is at x 120, and the clip ends at x 200
            view.zoom.setRange({te::TimePosition(), te::TimeDuration::fromSeconds(2.0)});
            settle();
            expect(isLineAt(100, 1) && ! isLineAt(100, 60), "15 until the change");
            expect(isLineAt(140, 60) && isLineAt(170, 60) && isLineAt(197, 60), "then 6, to the clip's end");
            expect(! isLineAt(160, 1), "and no longer 15");
            expect(! isLineAt(203, 60) && ! isLineAt(300, 60), "nothing after the clip");
            expect(editor.hitTest(197, 60) && ! editor.hitTest(197, 20), "the held line is hit where it is drawn");
            expect(! editor.hitTest(203, 60));

            // Scrolled past the last change, the view still has the value it left
            view.zoom.setRange({te::TimePosition::fromSeconds(0.7), te::TimeDuration::fromSeconds(2.0)});
            settle();
            expect(isLineAt(2, 60) && isLineAt(57, 60), "from the view's edge to the clip's end, at x 60");
            expect(! isLineAt(63, 60));
        }
    }
};

static PsgParamEditorTests psgParamEditorTests;

}  // namespace MoTool::Tests
