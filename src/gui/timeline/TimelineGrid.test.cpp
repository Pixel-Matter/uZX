#include <JuceHeader.h>

#include "TimelineGrid.h"
#include "../../models/PsgFrameRetimer.h"
#include "Ruler.h"
#include "../../models/EditUtilities.h"
#include "../../models/Ids.h"

namespace MoTool {

class TimelineGridTest : public UnitTest {
public:
    TimelineGridTest() : UnitTest("TimelineGrid", "MoTool") {}

    void runTest() override {
        auto& engine = *te::Engine::getEngines()[0];

        beginTest("Musical zoom presets keep their scale while each timecode mode chooses its visible snap");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            edit->tempoSequence.getTempo(0)->setBpm(120.0);
            Helpers::setProjectFps(*edit, 50.0);
            Helpers::setGridSubdivisionPattern(*edit, {6, 6, 6, 7});
            te::SelectionManager selectionManager(engine);
            EditViewState view(*edit, selectionManager);
            view.zoom.setViewWidthPx(1000);
            TimelineGrid grid(view);
            using Level = ZoomViewState::ZoomLevel;
            for (auto mode : {TimecodeDisplayMode::barsBeatsFrames,
                              TimecodeDisplayMode::seconds,
                              TimecodeDisplayMode::framesOnly}) {
                Helpers::setTimecodeDisplayMode(*edit, mode);
                const double snappedMusical[]{0.08, 0.12, 0.5, 2.0};
                const double snappedClock[]{0.08, 0.1, 1.0, 2.0};
                const double probes[]{0.085, 0.13, 0.6, 1.6};
                for (auto level : {Level::frames, Level::rows, Level::beats, Level::bars}) {
                    const auto index = (int) level;
                    view.zoom.zoomToLevel(level);
                    const auto expected =
                        mode == TimecodeDisplayMode::barsBeatsFrames ? snappedMusical[index] : snappedClock[index];
                    expectWithinAbsoluteError(
                        grid.snapTimeToVisibleGrid(te::TimePosition::fromSeconds(probes[index])).inSeconds(),
                        expected,
                        1e-9);
                }
            }
        }

        beginTest("A click puts the playhead on the grid while snapping is on, else and with Cmd on the nearest frame");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            Helpers::setProjectFps(*edit, 50.0);
            te::SelectionManager selectionManager(engine);
            EditViewState editViewState(*edit, selectionManager);
            editViewState.zoom.setViewWidthPx(1000);
            editViewState.zoom.setRange({te::TimePosition::fromSeconds(0.0), te::TimeDuration::fromSeconds(7.0)});
            TimelineGrid grid(editViewState);
            const auto at123 = editViewState.zoom.xToTime(123);
            expectWithinAbsoluteError(at123.inSeconds(), 0.861, 1e-6, "precondition: between frames 0.86 and 0.88");
            const auto onGrid = grid.snapTimeToVisibleGrid(at123).inSeconds();
            expect(std::abs(onGrid - 0.86) > 1e-3, "precondition: the grid is coarser than a frame");
            const ModifierKeys none, cmd(ModifierKeys::commandModifier);

            editViewState.setSnapPlayheadToGrid(true);
            expectEquals(grid.playheadTimeAtX(123, none).inSeconds(), onGrid);
            expectWithinAbsoluteError(grid.playheadTimeAtX(123, cmd).inSeconds(), 0.86, 1e-9);

            editViewState.setSnapPlayheadToGrid(false);
            expectWithinAbsoluteError(grid.playheadTimeAtX(123, none).inSeconds(), 0.86, 1e-9);
            expectWithinAbsoluteError(grid.playheadTimeAtX(123, cmd).inSeconds(), 0.86, 1e-9);
            expectEquals(grid.playheadTimeAtX(-50, none).inSeconds(), 0.0);
        }

        beginTest("Bars beats frames grid uses frame subdivisions when zoomed in below a beat");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            edit->tempoSequence.getTempo(0)->setBpm(120.0);

            te::SelectionManager selectionManager(engine);
            EditViewState editViewState(*edit, selectionManager);
            Helpers::setTimecodeDisplayMode(*edit, TimecodeDisplayMode::barsBeatsFrames);
            Helpers::setProjectFps(*edit, 50.0);

            editViewState.zoom.setViewWidthPx(1000);
            editViewState.zoom.setRange({te::TimePosition::fromSeconds(0.0), te::TimeDuration::fromSeconds(1.0)});

            TimelineGrid grid(editViewState);
            auto ticks = grid.getTicks();
            StringArray labels;

            auto hasTickAtX = [&ticks](int x) {
                return std::any_of(ticks.begin(), ticks.end(), [x](const auto& tick) {
                    return tick.x == x;
                });
            };

            for (const auto& tick : ticks) {
                if (tick.label.isNotEmpty())
                    labels.add(tick.label);
            }

            expect(hasTickAtX(20), "Expected a grid tick at the first 50 fps frame.");
            expect(hasTickAtX(40), "Expected a grid tick at the second 50 fps frame.");
            expect(hasTickAtX(60), "Expected a grid tick at the third 50 fps frame.");
            expect(! hasTickAtX(16), "Grid should not use 1/32-beat ticks when the selected format is frames.");
            // 25 frames a beat: the default groove makes rows of 5, labelled in 50 fps frame counts
            expect(labels.contains("1.1.05"), "Expected ruler labels to use 50 fps frame counts.");
            expect(! labels.contains("1.1.120"),
                   "Ruler labels should not use Tracktion beat ticks for bars/beats/frames.");
            expect(labels.contains("1.2"), "Beat labels should match the native bars/beats format.");
            expect(! labels.contains("1.2.00"), "Beat labels should not add a frame field.");
        }

        beginTest("Bars beats frames grid uses native bars beats when zoomed out");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            edit->tempoSequence.getTempo(0)->setBpm(120.0);

            te::SelectionManager selectionManager(engine);
            EditViewState editViewState(*edit, selectionManager);
            Helpers::setTimecodeDisplayMode(*edit, TimecodeDisplayMode::barsBeatsFrames);
            Helpers::setProjectFps(*edit, 50.0);

            editViewState.zoom.setViewWidthPx(1000);
            editViewState.zoom.setRange({te::TimePosition::fromSeconds(0.0), te::TimeDuration::fromSeconds(16.0)});

            TimelineGrid grid(editViewState);
            auto ticks = grid.getTicks();
            StringArray labels;

            auto hasTickAtX = [&ticks](int x) {
                return std::any_of(ticks.begin(), ticks.end(), [x](const auto& tick) {
                    return tick.x == x;
                });
            };

            for (const auto& tick : ticks) {
                if (tick.label.isNotEmpty())
                    labels.add(tick.label);
            }

            expect(hasTickAtX(31), "Expected a native beat tick at the first beat.");
            expect(! hasTickAtX(13), "Zoomed-out bars/beats/frames should not show frame subdivision ticks.");
            expect(labels.contains("1"), "Expected native bar labels when zoomed out.");
            expect(! labels.contains("1.1.05"), "Zoomed-out labels should not show frame subdivisions.");
        }

        beginTest("Visible grid snapping follows the displayed fine level");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            edit->tempoSequence.getTempo(0)->setBpm(120.0);

            te::SelectionManager selectionManager(engine);
            EditViewState editViewState(*edit, selectionManager);
            Helpers::setTimecodeDisplayMode(*edit, TimecodeDisplayMode::barsBeatsFrames);
            Helpers::setProjectFps(*edit, 50.0);

            editViewState.zoom.setViewWidthPx(1000);
            editViewState.zoom.setRange({te::TimePosition::fromSeconds(0.0), te::TimeDuration::fromSeconds(1.0)});

            TimelineGrid grid(editViewState);
            expectWithinAbsoluteError(grid.snapTimeToVisibleGrid(te::TimePosition::fromSeconds(0.029)).inSeconds(),
                                      0.02, 1.0e-6,
                                      "Zoomed-in snapping should use visible frame grid lines.");

            editViewState.zoom.setRange({te::TimePosition::fromSeconds(0.0), te::TimeDuration::fromSeconds(16.0)});
            expectWithinAbsoluteError(grid.snapTimeToVisibleGrid(te::TimePosition::fromSeconds(0.26)).inSeconds(),
                                      0.5, 1.0e-6,
                                      "Zoomed-out snapping should use visible beat grid lines.");
        }

        beginTest("Short subdivision groups retain single-frame ticks and snapping at deep zoom");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            edit->tempoSequence.getTempo(0)->setBpm(250.0);
            Helpers::setProjectFps(*edit, 50.0);
            Helpers::setTimecodeDisplayMode(*edit, TimecodeDisplayMode::barsBeatsFrames);
            te::SelectionManager selection(engine);
            EditViewState view(*edit, selection);
            view.zoom.setViewWidthPx(1200);
            view.zoom.setRange({te::TimePosition(), te::TimeDuration::fromSeconds(0.24)});
            TimelineGrid grid(view);

            // 12 FPB defaults to 3+3+3+3; explicit patterns may have even shorter groups.
            for (const auto& pattern : {std::vector<int>{3, 3, 3, 3}, std::vector<int>{1, 2, 9}}) {
                Helpers::setGridSubdivisionPattern(*edit, pattern);
                const auto ticks = grid.getTicks();
                for (int frame = 0; frame < 12; ++frame) {
                    expect(std::any_of(ticks.begin(), ticks.end(), [frame](const auto& tick) {
                        return tick.x == frame * 100;
                    }), "Each frame should have a visible tick");
                    const auto time = te::TimePosition::fromSeconds(frame / 50.0);
                    expectWithinAbsoluteError(grid.snapTimeToVisibleGrid(time).inSeconds(), time.inSeconds(), 1.0e-9);
                }
            }
        }

        beginTest("Seeking across a tempo change preserves the visible grid and its snapping");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            edit->tempoSequence.getTempo(0)->setBpm(120.0);
            edit->tempoSequence.insertTempo(te::BeatPosition::fromBeats(4.0), 3000.0 / 26.0, 1.0f);
            Helpers::setProjectFps(*edit, 50.0);
            Helpers::setTimecodeDisplayMode(*edit, TimecodeDisplayMode::barsBeatsFrames);
            te::SelectionManager selection(engine);
            EditViewState view(*edit, selection);
            view.zoom.setViewWidthPx(1000);
            view.zoom.setRange({te::TimePosition(), te::TimeDuration::fromSeconds(4.0)});
            MessageManager::getInstance()->runDispatchLoopUntil(50);
            TimelineGrid grid(view);
            const auto before = grid.getTicks();
            // Rows of 5 frames, the default groove of 25 frames a beat, 25 px apart
            expect(std::any_of(before.begin(), before.end(), [](const auto& tick) { return tick.x == 25; }));
            const auto snapped = grid.snapTimeToVisibleGrid(te::TimePosition::fromSeconds(0.08)).inSeconds();

            edit->getTransport().setPosition(te::TimePosition::fromSeconds(2.1));
            MessageManager::getInstance()->runDispatchLoopUntil(50);
            expectWithinAbsoluteError(grid.snapTimeToVisibleGrid(te::TimePosition::fromSeconds(0.08)).inSeconds(),
                                      snapped, 1.0e-9, "Seeking must not change the grid under a stationary viewport");

            // Rebuild the cache at the same view range: its ticks must still match.
            view.zoom.setRange(view.zoom.getRange());
            MessageManager::getInstance()->runDispatchLoopUntil(50);
            const auto after = grid.getTicks();
            expectEquals(int(after.size()), int(before.size()));
            for (size_t i = 0; i < std::min(before.size(), after.size()); ++i) {
                expectEquals(after[i].x, before[i].x);
                expectEquals(after[i].level, before[i].level);
                expectEquals(after[i].label, before[i].label);
            }
        }

        beginTest("Grid supplies frame label candidates near beat edges for ruler layout");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            edit->tempoSequence.getTempo(0)->setBpm(120.0);

            te::SelectionManager selectionManager(engine);
            EditViewState editViewState(*edit, selectionManager);
            Helpers::setTimecodeDisplayMode(*edit, TimecodeDisplayMode::barsBeatsFrames);
            Helpers::setProjectFps(*edit, 50.0);

            editViewState.zoom.setViewWidthPx(625);
            editViewState.zoom.setRange({te::TimePosition::fromSeconds(0.0), te::TimeDuration::fromSeconds(1.0)});

            TimelineGrid grid(editViewState);
            StringArray labels;

            for (const auto& tick : grid.getTicks()) {
                if (tick.label.isNotEmpty())
                    labels.add(tick.label);
            }

            // 25 frames a beat in the default groove's rows of 5
            expect(labels.contains("1.1.10"), "Expected middle-of-beat frame labels to remain visible.");
            expect(labels.contains("1.1.05"), "The ruler decides whether a label fits after the beat start.");
            expect(labels.contains("1.1.20"), "The ruler decides whether a label fits before the next beat.");
            expect(labels.contains("1.2"), "Expected native beat labels to remain visible.");
        }

        beginTest("Ruler displays the first frame after a beat when its label fits");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            edit->tempoSequence.getTempo(0)->setBpm(100.0);
            Helpers::setTimecodeDisplayMode(*edit, TimecodeDisplayMode::barsBeatsFrames);
            Helpers::setProjectFps(*edit, 50.0);
            te::SelectionManager selection(engine);
            EditViewState view(*edit, selection);
            view.zoom.setViewWidthPx(2400);
            view.zoom.setRange({te::TimePosition::fromSeconds(9.6), te::TimeDuration::fromSeconds(1.0)});
            TimelineGrid grid(view);
            RulerComponent ruler(*edit, view, grid);
            ruler.setSize(2400, 26);
            // Direct2D images (Windows) expose painted pixels only after the Graphics is destroyed.
            auto paintRuler = [&ruler] {
                Image result(Image::RGB, ruler.getWidth(), ruler.getHeight(), true);
                Graphics g(result);
                ruler.paint(g);
                return result;
            };
            const auto image = paintRuler();

            for (const auto& label : {String("5.1"), String("5.1.01"), String("5.1.02")}) {
                const auto ticks = grid.getTicks();
                const auto tick = std::find_if(ticks.begin(), ticks.end(), [&](const auto& t) {
                    return t.label == label;
                });
                expect(tick != ticks.end(), "Missing label candidate: " + label);
                if (tick == ticks.end())
                    continue;

                bool hasText = false;
                for (int y = 0; y < 10; ++y)
                    for (int x = tick->x + 2; x < tick->x + 30; ++x)
                        hasText = hasText || image.getPixelAt(x, y) != Colors::Theme::background;
                expect(hasText, "Label should be painted: " + label);
            }

            beginTest("Ruler keeps beat labels clear of overlapping preceding frame labels");
            edit->state.setProperty(IDs::gridSubdivision, "", nullptr);
            view.zoom.setViewWidthPx(600);
            view.zoom.setRange({te::TimePosition::fromSeconds(9.6), te::TimeDuration::fromSeconds(1.0)});
            ruler.setSize(600, 26);
            const auto denseImage = paintRuler();

            const auto denseTicks = grid.getTicks();
            const auto crowded = std::find_if(denseTicks.begin(), denseTicks.end(), [](const auto& tick) {
                return tick.label == "5.1.28";
            });
            expect(crowded != denseTicks.end(), "Expected a frame label candidate just before beat 5.2");
            if (crowded != denseTicks.end()) {
                bool hasCrowdedText = false;
                for (int y = 0; y < 10; ++y)
                    for (int x = crowded->x + 2; x < crowded->x + 20; ++x)
                        hasCrowdedText = hasCrowdedText || denseImage.getPixelAt(x, y) != Colors::Theme::background;
                expect(! hasCrowdedText, "The overlapping frame label should yield to the beat label");
            }
        }

        beginTest("Extended frames-only grid snaps use selected FPS");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            edit->tempoSequence.getTempo(0)->setBpm(120.0);

            te::SelectionManager selectionManager(engine);
            EditViewState editViewState(*edit, selectionManager);
            Helpers::setTimecodeDisplayMode(*edit, TimecodeDisplayMode::framesOnly);
            Helpers::setProjectFps(*edit, 50.0);

            editViewState.zoom.setViewWidthPx(1000);
            editViewState.zoom.setRange({te::TimePosition::fromSeconds(0.0), te::TimeDuration::fromSeconds(1.0)});

            TimelineGrid grid(editViewState);
            auto ticks = grid.getTicks();
            StringArray labels;

            auto hasTickAtX = [&ticks](int x) {
                return std::any_of(ticks.begin(), ticks.end(), [x](const auto& tick) {
                    return tick.x == x;
                });
            };

            for (const auto& tick : ticks) {
                if (tick.label.isNotEmpty())
                    labels.add(tick.label);
            }

            expect(hasTickAtX(20), "Expected a grid tick at the first 50 fps frame.");
            expect(hasTickAtX(40), "Expected a grid tick at the second 50 fps frame.");
            expect(hasTickAtX(60), "Expected a grid tick at the third 50 fps frame.");
            expect(! hasTickAtX(16), "Frames-only grid should not use musical beat ticks.");
            expect(labels.contains("5"), "Expected frames-only labels to be absolute frame counts.");
            expect(! labels.contains("1.1"), "Frames-only labels should not use bars/beats.");
        }

        beginTest("Subdivision pattern draws swing boundaries between frames and beats");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            edit->tempoSequence.getTempo(0)->setBpm(3000.0 / 26.0);  // beat = 0.52s = 26 frames at 50 fps

            te::SelectionManager selectionManager(engine);
            EditViewState editViewState(*edit, selectionManager);
            Helpers::setTimecodeDisplayMode(*edit, TimecodeDisplayMode::barsBeatsFrames);
            Helpers::setProjectFps(*edit, 50.0);
            Helpers::setGridSubdivisionPattern(*edit, { 6, 7, 6, 7 });

            editViewState.zoom.setViewWidthPx(1000);
            editViewState.zoom.setRange({te::TimePosition::fromSeconds(0.0), te::TimeDuration::fromSeconds(1.0)});

            TimelineGrid grid(editViewState);
            auto ticks = grid.getTicks();
            StringArray labels;

            auto hasLabeledTickAtX = [&ticks](int x) {
                return std::any_of(ticks.begin(), ticks.end(), [x](const auto& tick) {
                    return tick.x == x && tick.level >= 1;
                });
            };

            for (const auto& tick : ticks) {
                if (tick.label.isNotEmpty())
                    labels.add(tick.label);
            }

            // 20 px per frame: subdivision boundaries at frames 6, 13, 19 of the first beat.
            expect(hasLabeledTickAtX(120), "Expected a subdivision tick at frame 6.");
            expect(hasLabeledTickAtX(260), "Expected a subdivision tick at frame 13.");
            expect(hasLabeledTickAtX(380), "Expected a subdivision tick at frame 19.");
            expect(! hasLabeledTickAtX(200), "Frame 10 is not a subdivision boundary.");
            expect(labels.contains("1.1.06"), "Expected subdivision labels with frame numbers.");
            expect(labels.contains("1.1.13"), "Expected subdivision labels with frame numbers.");
            expect(labels.contains("1.2"), "Beat labels should remain.");
        }

        beginTest("Subdivision pattern remains visible at very deep zoom");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            edit->tempoSequence.getTempo(0)->setBpm(3000.0 / 26.0);  // beat = 0.52s = 26 frames at 50 fps

            te::SelectionManager selectionManager(engine);
            EditViewState editViewState(*edit, selectionManager);
            Helpers::setTimecodeDisplayMode(*edit, TimecodeDisplayMode::barsBeatsFrames);
            Helpers::setProjectFps(*edit, 50.0);
            Helpers::setGridSubdivisionPattern(*edit, { 6, 7, 6, 7 });

            editViewState.zoom.setViewWidthPx(2600);
            editViewState.zoom.setRange({te::TimePosition::fromSeconds(0.0), te::TimeDuration::fromSeconds(0.52)});

            TimelineGrid grid(editViewState);
            auto ticks = grid.getTicks();

            auto hasSubdivisionTickAtX = [&ticks](int x) {
                return std::any_of(ticks.begin(), ticks.end(), [x](const auto& tick) {
                    return tick.x == x && tick.level >= 1 && tick.label.isNotEmpty();
                });
            };

            // 100 px per frame: the medium pixel budget picks single frames, so the
            // milestone level must still promote 6/7/6/7 boundaries above frame ticks.
            expect(hasSubdivisionTickAtX(600), "Expected a subdivision tick at frame 6.");
            expect(hasSubdivisionTickAtX(1300), "Expected a subdivision tick at frame 13.");
            expect(hasSubdivisionTickAtX(1900), "Expected a subdivision tick at frame 19.");
        }

        beginTest("Tempo changes invalidate grid ticks");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            edit->tempoSequence.getTempo(0)->setBpm(120.0);

            te::SelectionManager selectionManager(engine);
            EditViewState editViewState(*edit, selectionManager);
            Helpers::setTimecodeDisplayMode(*edit, TimecodeDisplayMode::barsBeatsFrames);
            Helpers::setProjectFps(*edit, 50.0);

            editViewState.zoom.setViewWidthPx(1000);
            editViewState.zoom.setRange({te::TimePosition::fromSeconds(0.0), te::TimeDuration::fromSeconds(1.0)});

            class Probe : public TimelineGrid::Listener {
            public:
                bool changed = false;
                void gridChanged() override { changed = true; }
            };

            TimelineGrid grid(editViewState);
            Probe probe;
            grid.addListener(&probe);

            PsgTiming::setFramesPerBeat(*edit, 30, editViewState.shouldPreservePsgTimingOnTempoChange());
            MessageManager::getInstance()->runDispatchLoopUntil(50);

            expect(probe.changed, "Grid should notify listeners after tempo changes.");
            grid.removeListener(&probe);
        }

        beginTest("Arrow steps go to the next or previous grid line or frame, off the one the playhead is on");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            edit->tempoSequence.getTempo(0)->setBpm(120.0);
            Helpers::setProjectFps(*edit, 50.0);
            te::SelectionManager selectionManager(engine);
            EditViewState view(*edit, selectionManager);
            view.zoom.setViewWidthPx(1000);
            view.zoom.zoomToLevel(ZoomViewState::ZoomLevel::beats);  // a grid line each half second
            TimelineGrid grid(view);
            const auto stepped = [&](double from, bool forward) {
                return grid.stepOnVisibleGrid(te::TimePosition::fromSeconds(from), forward).inSeconds();
            };
            const auto framed = [&](double from, bool forward) {
                return grid.stepByFrame(te::TimePosition::fromSeconds(from), forward).inSeconds();
            };

            expectWithinAbsoluteError(stepped(1.0, true), 1.5, 1e-9);
            expectWithinAbsoluteError(stepped(1.0, false), 0.5, 1e-9);
            expectWithinAbsoluteError(stepped(1.0 - 1e-9, true), 1.5, 1e-9);  // float noise is on the line
            expectWithinAbsoluteError(stepped(1.2, true), 1.5, 1e-9);
            expectWithinAbsoluteError(stepped(1.2, false), 1.0, 1e-9);
            expectEquals(stepped(0.0, false), 0.0);

            expectWithinAbsoluteError(framed(1.0, true), 1.02, 1e-9);
            expectWithinAbsoluteError(framed(1.0, false), 0.98, 1e-9);
            expectWithinAbsoluteError(framed(1.01, true), 1.02, 1e-9);
            expectWithinAbsoluteError(framed(1.01, false), 1.0, 1e-9);
            expectEquals(framed(0.0, false), 0.0);
        }

        beginTest("The grid's step at a time runs from the line at or before it to the next line");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            edit->tempoSequence.getTempo(0)->setBpm(120.0);
            Helpers::setProjectFps(*edit, 50.0);
            Helpers::setGridSubdivisionPattern(*edit, {6, 6, 6, 7});
            te::SelectionManager selectionManager(engine);
            EditViewState view(*edit, selectionManager);
            view.zoom.setViewWidthPx(1000);
            TimelineGrid grid(view);
            const auto expectStep = [&](double at, double from, double to) {
                const auto step = grid.getVisibleGridStepAt(te::TimePosition::fromSeconds(at));
                expectWithinAbsoluteError(step.getStart().inSeconds(), from, 1e-9, "the step at " + String(at) + " starts");
                expectWithinAbsoluteError(step.getEnd().inSeconds(), to, 1e-9, "the step at " + String(at) + " ends");
            };

            view.zoom.zoomToLevel(ZoomViewState::ZoomLevel::beats);  // a grid line each half second
            expectStep(1.2, 1.0, 1.5);
            expectStep(1.49, 1.0, 1.5);
            expectStep(1.0, 1.0, 1.5);  // a time on a line is in the step that starts there
            expectStep(1.0 - 1e-9, 1.0, 1.5);  // and so is a float's noise before it
            expectStep(0.0, 0.0, 0.5);
            expectStep(-3.0, 0.0, 0.5);  // no time is before 0

            // A beat's rows of 6, 6, 6 and 7 frames: the steps are as long as the rows
            view.zoom.zoomToLevel(ZoomViewState::ZoomLevel::rows);
            expectStep(0.13, 0.12, 0.24);
            expectStep(0.4, 0.36, 0.5);
            expectStep(0.5, 0.5, 0.62);

            // The steps a range is on: one that ends on a line, or a float's noise past it, is on none after it
            view.zoom.zoomToLevel(ZoomViewState::ZoomLevel::beats);
            const auto expectSteps = [&](double start, double end, double from, double to) {
                const auto steps = grid.getVisibleGridStepsOver({te::TimePosition::fromSeconds(start), te::TimePosition::fromSeconds(end)});
                expectWithinAbsoluteError(steps.getStart().inSeconds(), from, 1e-9);
                expectWithinAbsoluteError(steps.getEnd().inSeconds(), to, 1e-9);
            };
            expectSteps(0.5, 1.5, 0.5, 1.5);
            expectSteps(0.5, 1.5 + 1e-9, 0.5, 1.5);
            expectSteps(0.6, 1.4, 0.5, 1.5);
            expectSteps(0.6, 1.6, 0.5, 2.0);
            expectSteps(0.6, 0.7, 0.5, 1.0);
        }

        beginTest("A step of the grid takes a time on by the step that holds it, and back by the step before that one");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            edit->tempoSequence.getTempo(0)->setBpm(120.0);
            Helpers::setProjectFps(*edit, 50.0);
            Helpers::setGridSubdivisionPattern(*edit, {6, 6, 6, 7});
            te::SelectionManager selectionManager(engine);
            EditViewState view(*edit, selectionManager);
            view.zoom.setViewWidthPx(1000);
            TimelineGrid grid(view);
            const auto stepFrom = [&](double from, bool forward) {
                return grid.getGridStepFrom(te::TimePosition::fromSeconds(from), forward).inSeconds();
            };

            view.zoom.zoomToLevel(ZoomViewState::ZoomLevel::beats);  // a grid line each half second
            expectWithinAbsoluteError(stepFrom(1.0, true), 0.5, 1e-9, "from a line to the next");
            expectWithinAbsoluteError(stepFrom(1.0, false), -0.5, 1e-9, "and to the one before, a negative length");
            expectWithinAbsoluteError(stepFrom(1.2, true), 0.5, 1e-9, "between two lines: as far, keeping its place between them");
            expectWithinAbsoluteError(stepFrom(1.2, false), -0.5, 1e-9);
            expectWithinAbsoluteError(stepFrom(0.0, false), -0.5, 1e-9, "back from the first step: its own length");
            expectWithinAbsoluteError(stepFrom(0.2, false), -0.5, 1e-9);

            // A beat's rows of 6, 6, 6 and 7 frames, with lines at 0.12, 0.24, 0.36 and 0.5 s: what stands on a
            // line lands on a line both ways, though the steps on its two sides differ
            view.zoom.zoomToLevel(ZoomViewState::ZoomLevel::rows);
            expectWithinAbsoluteError(stepFrom(0.36, true), 0.14, 1e-9, "on by the long row it starts");
            expectWithinAbsoluteError(stepFrom(0.36, false), -0.12, 1e-9, "back by the short row before it");
            expectWithinAbsoluteError(stepFrom(0.5, true), 0.12, 1e-9);
            expectWithinAbsoluteError(stepFrom(0.5, false), -0.14, 1e-9, "back over the long row");
            expectWithinAbsoluteError(stepFrom(0.4, true), 0.14, 1e-9, "inside the long row: on by it");
            expectWithinAbsoluteError(stepFrom(0.4, false), -0.12, 1e-9, "and back by the row before it, which undoes a step on from there");
            expectWithinAbsoluteError(stepFrom(0.05, false), -0.12, 1e-9, "the first row");
        }

        beginTest("A bar takes a time on by the bar that holds it, and back by the bar before that one, in every timecode mode");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            edit->tempoSequence.getTempo(0)->setBpm(120.0);  // a bar of four beats is two seconds
            Helpers::setProjectFps(*edit, 50.0);
            te::SelectionManager selectionManager(engine);
            EditViewState view(*edit, selectionManager);
            view.zoom.setViewWidthPx(1000);
            TimelineGrid grid(view);
            const auto barFrom = [&](double from, bool forward) {
                return grid.getBarFrom(te::TimePosition::fromSeconds(from), forward).inSeconds();
            };

            for (auto mode : {TimecodeDisplayMode::barsBeatsFrames, TimecodeDisplayMode::seconds}) {
                Helpers::setTimecodeDisplayMode(*edit, mode);
                view.zoom.zoomToLevel(ZoomViewState::ZoomLevel::frames);  // whatever the grid's own steps are
                expectWithinAbsoluteError(barFrom(2.0, true), 2.0, 1e-9, "from a bar's line to the next");
                expectWithinAbsoluteError(barFrom(2.0, false), -2.0, 1e-9, "and to the one before");
                expectWithinAbsoluteError(barFrom(2.0 - 1e-9, true), 2.0, 1e-9, "a float's noise before a line is on it");
                expectWithinAbsoluteError(barFrom(2.7, true), 2.0, 1e-9, "inside a bar: as far");
                expectWithinAbsoluteError(barFrom(0.7, false), -2.0, 1e-9, "back from the first bar: its own length");
            }

            // Three beats a bar from the third bar on, at 4 s: bars of a second and a half
            edit->tempoSequence.insertTimeSig(te::TimePosition::fromSeconds(4.0))->setStringTimeSig("3/4");
            expectWithinAbsoluteError(barFrom(3.0, true), 2.0, 1e-9);
            expectWithinAbsoluteError(barFrom(4.0, true), 1.5, 1e-9, "on by the short bar it starts");
            expectWithinAbsoluteError(barFrom(4.0 - 1e-9, true), 1.5, 1e-9, "also read back a hair before its line");
            expectWithinAbsoluteError(barFrom(4.0, false), -2.0, 1e-9, "back by the long bar before it");
            expectWithinAbsoluteError(barFrom(5.5, false), -1.5, 1e-9);
            expectWithinAbsoluteError(barFrom(6.0, false), -1.5, 1e-9);
        }

        beginTest("A dragged time lands on the grid's line nearest to where the pointer takes it, or stays in its own place");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            edit->tempoSequence.getTempo(0)->setBpm(120.0);
            Helpers::setProjectFps(*edit, 50.0);
            te::SelectionManager selectionManager(engine);
            EditViewState view(*edit, selectionManager);
            view.zoom.setViewWidthPx(1000);
            view.zoom.zoomToLevel(ZoomViewState::ZoomLevel::beats);  // a grid line each half second
            TimelineGrid grid(view);
            const auto dragged = [&](double grabbed, double travel) {
                return grid.snapDragged(te::TimePosition::fromSeconds(grabbed), te::TimeDuration::fromSeconds(travel)).inSeconds();
            };

            // Grabbed on a line
            expectEquals(dragged(1.0, 0.0), 1.0);
            expectEquals(dragged(1.0, 0.2), 1.0, "less than half a step: it stays on its line");
            expectWithinAbsoluteError(dragged(1.0, 0.3), 1.5, 1e-9, "more: the next line");
            expectWithinAbsoluteError(dragged(1.0, 1.1), 2.0, 1e-9);
            expectWithinAbsoluteError(dragged(1.0, -0.3), 0.5, 1e-9, "and back");
            expectEquals(dragged(1.0, -5.0), 0.0, "never before 0");

            // Grabbed off the grid, a fifth of a step after a line: its own place is one more line
            expectEquals(dragged(1.1, 0.0), 1.1, "not dragged along the axis, it stays off the grid");
            expectEquals(dragged(1.1, 0.04), 1.1, "nearer to its own place than to the line");
            expectEquals(dragged(1.1, -0.04), 1.1);
            expectWithinAbsoluteError(dragged(1.1, -0.08), 1.0, 1e-9, "nearer to the line before it");
            expectWithinAbsoluteError(dragged(1.1, 0.3), 1.5, 1e-9, "and to the one after");
            expectWithinAbsoluteError(dragged(1.1, 0.5), 1.5, 1e-9, "a step further it is on the grid, not a step from its place");
            // Before 0, as the hidden start of what a clip cuts: it stays there, and comes no nearer than 0
            expectEquals(dragged(-1.0, 0.0), -1.0);
            expectEquals(dragged(-1.0, 0.2), -1.0);
            expectEquals(dragged(-1.0, 0.7), 0.0);
        }

        beginTest("A grid on a second zoom places its ticks, snaps and tells the time at x by that zoom, not the view's");
        {
            auto edit = te::Edit::createSingleTrackEdit(engine);
            edit->tempoSequence.getTempo(0)->setBpm(120.0);  // a beat each half second
            Helpers::setProjectFps(*edit, 50.0);
            te::SelectionManager selectionManager(engine);
            EditViewState view(*edit, selectionManager);
            const auto seconds = [](double s) { return te::TimePosition::fromSeconds(s); };
            // The arrangement far away and zoomed out: a fifth of a second a pixel, from 100 s
            view.zoom.setViewWidthPx(1000);
            view.zoom.setRange({seconds(100.0), te::TimeDuration::fromSeconds(200.0)});
            // The second view, as a clip editor's: 800 pixels over the two seconds from 4 s
            ZoomViewState second {*edit, ValueTree(IDs::ZOOMVIEWSTATE)};
            second.setViewWidthPx(800);
            second.setRange({seconds(4.0), te::TimeDuration::fromSeconds(2.0)});

            TimelineGrid grid(view, second), arrangement(view);
            expect(&grid.getZoom() == &second);
            expect(&arrangement.getZoom() == &view.zoom, "the grid of a view alone is on the view's zoom");

            const auto tickXs = [](TimelineGrid& g) {
                std::vector<int> xs;
                for (const auto& tick : g.getTicks())
                    xs.push_back(tick.x);
                return xs;
            };
            const auto hasTickAt = [&](TimelineGrid& g, int x) {
                const auto xs = tickXs(g);
                return std::find(xs.begin(), xs.end(), x) != xs.end();
            };
            // Its beats are 200 pixels apart, where the second zoom puts them
            for (double beat : {4.0, 4.5, 5.0, 5.5})
                expect(hasTickAt(grid, roundToInt(second.timeToX(seconds(beat)))), "a tick on the beat at " + String(beat));
            expect(hasTickAt(grid, 0) && hasTickAt(grid, 200) && hasTickAt(grid, 400) && hasTickAt(grid, 600));
            for (int x : tickXs(grid))
                expect(x >= 0 && x <= 800, "a tick outside the second view, at " + String(x));

            expectWithinAbsoluteError(grid.timeAtX(400, true).inSeconds(), 5.0, 1e-9);
            expectWithinAbsoluteError(arrangement.timeAtX(400, true).inSeconds(), 180.0, 1e-9);
            // Zoomed in, it snaps to lines closer than a beat; the arrangement's lines are seconds apart
            const auto near5 = grid.snapTimeToVisibleGrid(seconds(5.01)).inSeconds();
            expect(std::abs(near5 - 5.01) < 0.25, "snapped to " + String(near5));
            expect(std::abs(arrangement.snapTimeToVisibleGrid(seconds(5.01)).inSeconds() - 5.01) > 0.5);
            expect(grid.getVisibleGridStepAt(seconds(5.01)).getLength().inSeconds() < 0.25
                       && arrangement.getVisibleGridStepAt(seconds(5.01)).getLength().inSeconds() > 0.5,
                   "its steps are its own lines apart");
            const auto quarter = te::TimeDuration::fromSeconds(0.26);
            expect(std::abs(grid.snapDragged(seconds(5.0), quarter).inSeconds() - 5.26) < 0.25,
                   "and a dragged time lands on its own lines");
            expectEquals(arrangement.snapDragged(seconds(5.0), quarter).inSeconds(), 5.0,
                         "which on the arrangement's are too far for it to leave its place");
            view.setSnapPlayheadToGrid(true);
            expectEquals(grid.playheadTimeAtX(404, {}).inSeconds(), grid.snapTimeToVisibleGrid(second.xToTime(404)).inSeconds(),
                         "the playhead snaps to the grid of the view it is moved in");

            // The view's zoom moves: this grid stays, ticks and all
            const auto before = tickXs(grid);
            view.zoom.setRange({seconds(10.0), te::TimeDuration::fromSeconds(1.0)});
            expect(tickXs(grid) == before, "the arrangement scrolled, and the second view's ticks moved");
            expectWithinAbsoluteError(grid.timeAtX(400, true).inSeconds(), 5.0, 1e-9);

            // Its own zoom moves: the ticks follow, and the arrangement's stay
            const auto arrangementBefore = tickXs(arrangement);
            second.setRange({seconds(4.013), te::TimeDuration::fromSeconds(2.0)});
            expect(tickXs(grid) != before, "the grid did not hear its zoom");
            for (double beat : {4.5, 5.0, 5.5, 6.0})
                expect(hasTickAt(grid, roundToInt(second.timeToX(seconds(beat)))), "a tick on the beat at " + String(beat));
            expect(! hasTickAt(grid, 0), "4.013 s is on no line");
            expect(tickXs(arrangement) == arrangementBefore, "the second view scrolled, and the arrangement's ticks moved");
        }
    }
};

static TimelineGridTest timelineGridTest;

}  // namespace MoTool
