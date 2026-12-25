#include <JuceHeader.h>

#include "ClipEditorPanel.h"
#include "ComponentTestHelpers.h"
#include "EditComponent.h"
#include "PsgClipComponent.h"
#include "../../controllers/MainController.h"
#include "../../models/EditUtilities.h"
#include "../../util/TestHelpers.h"

namespace MoTool::Tests {

using namespace tracktion::literals;

namespace {

/** The body of `clip` among the track rows under `parent`, or nullptr. */
ClipComponent* findBodyOf(Component& parent, const te::Clip& clip) {
    for (auto* child : parent.getChildren()) {
        if (auto* body = dynamic_cast<ClipComponent*>(child); body != nullptr && &body->getClip() == &clip)
            return body;
        if (auto* body = findBodyOf(*child, clip))
            return body;
    }
    return nullptr;
}

/** A hundred frames at 50 a second: channel A's volume is 15 in the first second and 8 in the second, and
    every frame sets B's, so each stays in the clip. */
uZX::PsgData makeTune() {
    uZX::PsgData data {std::vector<uZX::PsgRegsFrame>(100), {50.0, 1}};
    for (size_t i = 0; i < data.frames.size(); ++i)
        data.frames[i] = {{uZX::PsgRegType::VolumeB, static_cast<uint8_t>(i % 16)}};
    data.frames[0] = {{uZX::PsgRegType::VolumeA, 15}, {uZX::PsgRegType::VolumeB, 0}};
    data.frames[50] = {{uZX::PsgRegType::VolumeA, 8}, {uZX::PsgRegType::VolumeB, 2}};
    return data;
}

/** The y of a volume's line in a parameter view `height` tall. */
int volumeY(int volume, int height) {
    return roundToInt(1.0f + (1.0f - (float) volume / 15.0f) * (float) (height - 2));
}

/** Whether `curves` draws channel A's volume through (x, y), a pixel up or down: what differs there from
    the same view of channel C's volume, which no frame sets, so its line is at the bottom or nowhere. */
bool drawsVolumeAt(PsgParamEditorComponent& curves, int x, int y) {
    const auto was = curves.getCurrentParam();
    const auto snapshot = [&](PsgParamType param) {
        curves.setCurrentParam(param);
        return curves.createComponentSnapshot(curves.getLocalBounds(), true, 1.0f);
    };
    const auto volume = snapshot(PsgParamType::VolumeA), reference = snapshot(PsgParamType::VolumeC);
    curves.setCurrentParam(was);
    for (int row = y - 1; row <= y + 1; ++row)
        if (volume.getPixelAt(x, row) != reference.getPixelAt(x, row))
            return true;
    return false;
}

}  // namespace

//==============================================================================
/** Studio's clip editor as a time view of its own: a track with the PSG clips Verse, over the project's
    first two seconds, and Chorus, from 6 to 8 s, in a Studio view 1000 x 800. */
class ClipEditorPanelTests : public juce::UnitTest
{
public:
    ClipEditorPanelTests() : UnitTest("ClipEditorPanel", "MoTool") {}

    void runTest() override {
        auto& engine = *te::Engine::getEngines()[0];
        auto edit = te::Edit::createSingleTrackEdit(engine);
        Helpers::setProjectFps(*edit, 50.0);
        auto* track = te::getAudioTracks(*edit)[0];
        auto tune = makeTune();
        te::Clip::Ptr verse = PsgClip::insertTo(*track, tune, {{0_tp, 2_td}, {}}, "Verse");
        te::Clip::Ptr chorus = PsgClip::insertTo(*track, tune, {{6_tp, 2_td}, {}}, "Chorus");
        te::SelectionManager selection(engine);
        TestHelpers::flushMessageQueue();
        auto& undo = edit->getUndoManager();
        undo.clearUndoHistory();
        auto& transport = edit->getTransport();

        EditViewState view(*edit, selection);
        view.setSnapPlayheadToGrid(false);  // a click puts the playhead on the frame under the pointer
        const auto savedView = [](EditViewState& v) { return v.state.getChildWithName(IDs::CLIPEDITORZOOM); };
        const auto close = [&] {
            view.clipEditorClip = te::EditItemID();
            TestHelpers::flushMessageQueue();
        };
        const ModifierKeys left {ModifierKeys::leftButtonModifier}, cmd {ModifierKeys::commandModifier};

        beginTest("One place opens a clip: it writes the clip's id and selects the clip, if the panel can edit it");
        {
            te::Clip::Ptr notes = track->insertMIDIClip("Notes", {3_tp, 1_td}, nullptr);
            expect(ClipEditorPanel::canEdit(*verse) && ! ClipEditorPanel::canEdit(*notes));
            expect(! ClipEditorPanel::open(view, *notes), "no editor for a MIDI clip yet");
            expect(view.clipEditorClip.get().isInvalid() && ! selection.isSelected(notes.get()), "which changes nothing");
            expect(ClipEditorPanel::open(view, *verse));
            expect(view.clipEditorClip.get() == verse->itemID && selection.isSelected(verse.get()));
            view.disableClipSelection = true;  // as in the Player
            expect(ClipEditorPanel::open(view, *chorus));
            expect(view.clipEditorClip.get() == chorus->itemID && selection.isSelected(verse.get()),
                   "where clips are not selected, the selection stays");
            view.disableClipSelection = false;
            view.clipEditorClip = te::EditItemID();
            selection.deselectAll();
            notes->removeFromParent();
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();

            const ModifierKeys right {ModifierKeys::rightButtonModifier};
            expect(ClipEditorPanel::opensClip(left) && ! ClipEditorPanel::opensClip(right) && ! ClipEditorPanel::opensClip({}),
                   "by the left button, not by the menu's click");
        }

        beginTest("An edit has no view saved for the clip editor until one is built");
        expect(! savedView(view).isValid(), "making the view state adds none");
        {
            EditComponent studio(*edit, view, {});
            studio.setSize(1000, 800);
            TestHelpers::flushMessageQueue();
            expect(! savedView(view).isValid(), "nor does Studio with no clip open");
            expectEquals(countDescendants<RulerComponent>(studio), 1, "one ruler, the timeline's");
            expectEquals(countDescendants<PlayheadComponent>(studio), 1);
            expectEquals(countDescendants<TimeScrollBar>(studio), 1);
        }

        EditComponent studio(*edit, view, {});
        studio.setSize(1000, 800);
        TestHelpers::flushMessageQueue();
        view.zoom.setRange({0_tp, 20_td});
        TestHelpers::flushMessageQueue();
        const auto arrangementStart = [&] { return view.zoom.getStart().inSeconds(); };
        const auto arrangementScale = [&] { return view.zoom.getTimePerPixel().inSeconds(); };
        // What JUCE tells the view, a listener of its tracks, after two clicks on the clip's body
        Component& tracksListener = studio;
        const auto doubleClick = [&](te::Clip& clip) {
            auto* body = findBodyOf(studio, clip);
            expect(body != nullptr, "the clip has a body in the tracks");
            if (body != nullptr)
                tracksListener.mouseDoubleClick(mouseEventFor(*body, {10.0f, 5.0f}, {10.0f, 5.0f}, left));
            TestHelpers::flushMessageQueue();
            return findChild<ClipEditorPanel>(studio);
        };
        const auto openByID = [&](te::Clip& clip) {
            view.clipEditorClip = clip.itemID;
            TestHelpers::flushMessageQueue();
            return findChild<ClipEditorPanel>(studio);
        };
        // The line is grabbed within 3 pixels of where it stands
        const auto lineIsAt = [](PlayheadComponent& line, int x) {
            return line.hitTest(x, 60) && ! line.hitTest(x - 4, 60) && ! line.hitTest(x + 4, 60);
        };

        beginTest("Open, the editor has a ruler, a playhead line and a time scroll bar of its own, on the timeline's x");
        auto* panel = doubleClick(*chorus);
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        expect(savedView(view).isValid() && savedView(view).getParent() == view.state,
               "its view is kept in the view settings, not in a child of the edit's own");
        auto* ruler = findChild<RulerComponent>(*panel);
        auto* line = findChild<PlayheadComponent>(*panel);
        auto* bar = findChild<TimeScrollBar>(*panel);
        auto* curves = findDescendant<PsgParamEditorComponent>(*panel);
        expect(ruler != nullptr && line != nullptr && bar != nullptr && curves != nullptr);
        if (ruler == nullptr || line == nullptr || bar == nullptr || curves == nullptr)
            return;
        auto* timelineRuler = findChild<RulerComponent>(studio);
        auto* timelineLine = findChild<PlayheadComponent>(studio);
        auto* timelineBar = findChild<TimeScrollBar>(studio);
        expect(timelineRuler != ruler && timelineLine != line && timelineBar != bar,
               "the timeline's are still the view's own");
        const auto& zoom = panel->getZoom();
        const int axisLeft = view.getTimelineLeft();
        const int axisWidth = 1000 - axisLeft;
        {
            const auto inPanel = [&](Component& c) { return panel->getLocalArea(&c, c.getLocalBounds()); };
            expect(ruler->getBounds() == Rectangle<int>(axisLeft, 0, axisWidth, ClipEditorPanel::headerHeight),
                   "the ruler is the header's right part: " + ruler->getBounds().toString());
            expectEquals(studio.getLocalArea(ruler, ruler->getLocalBounds()).getX(), timelineRuler->getX(),
                         "under the timeline's ruler");
            expectEquals(ruler->getWidth(), timelineRuler->getWidth());
            expect(! ruler->isMenuEnabled(), "without the timeline's menu");
            expect(bar->getX() == axisLeft && bar->getWidth() == axisWidth && bar->getBottom() == panel->getHeight()
                       && bar->getHeight() > 0,
                   "the scroll bar is at the bottom, under the ruler's x: " + bar->getBounds().toString());
            expect(inPanel(*curves) == Rectangle<int>(axisLeft, ruler->getBottom(), axisWidth,
                                                      bar->getY() - ruler->getBottom()),
                   "the curves are between them: " + inPanel(*curves).toString());
            expect(line->getBounds() == ruler->getBounds().getUnion(inPanel(*curves)),
                   "and the line runs down the ruler and the curves: " + line->getBounds().toString());
            expect(panel->getIndexOfChildComponent(line) == panel->getNumChildComponents() - 1, "over them");
            expect(line->noGrabArea == ruler->getLoopStripBounds(), "it is not grabbed on the loop strip");
            expectEquals(zoom.getViewWidthPx(), axisWidth, "the view is as wide as its ruler");
        }

        beginTest("A double-click on a clip shows the whole clip in the editor, a margin apart");
        const int margin = ClipEditorPanel::fitMargin;
        expectWithinAbsoluteError(zoom.timeToX(6_tp), (float) margin, 0.01f, "Chorus starts a margin in");
        expectWithinAbsoluteError(zoom.timeToX(8_tp), (float) (axisWidth - margin), 0.01f, "and ends a margin before the edge");
        expect(zoom.getRange().contains(6_tp) && zoom.getRange().contains(8_tp));
        expectWithinAbsoluteError(arrangementStart(), 0.0, 1.0e-9, "the timeline stays where it was");
        expectWithinAbsoluteError(arrangementScale() * view.zoom.getViewWidthPx(), 20.0, 1.0e-9);
        panel = doubleClick(*verse);
        expect(panel != nullptr && view.clipEditorClip.get() == verse->itemID);
        if (panel == nullptr)
            return;
        expectWithinAbsoluteError(zoom.getStart().inSeconds(), 0.0, 1.0e-9, "a clip at the project's start starts the view");
        expectWithinAbsoluteError(zoom.timeToX(2_tp), (float) (axisWidth - 2 * margin), 0.01f, "at the same scale");
        {
            // Zoomed in elsewhere, the clip that is open already is shown whole again
            ruler->mouseMagnify(mouseEventFor(*ruler, {400.0f, 6.0f}, {400.0f, 6.0f}), 4.0f);
            expect(zoom.timeToX(2_tp) > (float) axisWidth);
            doubleClick(*verse);
            expectWithinAbsoluteError(zoom.timeToX(2_tp), (float) (axisWidth - 2 * margin), 0.01f,
                                      "a double-click on the open clip fits it again");
        }

        beginTest("The parameter curves are drawn and hit on the editor's own time axis");
        {
            curves->setCurrentParam(PsgParamType::VolumeA);
            const int height = curves->getHeight();
            const int loud = volumeY(15, height), soft = volumeY(8, height);
            const int inFirstSecond = roundToInt(zoom.timeToX(te::TimePosition::fromSeconds(0.5)));
            expect(inFirstSecond > 150 && inFirstSecond < axisWidth / 2);
            expect(drawsVolumeAt(*curves, inFirstSecond, loud), "volume 15 half a second into Verse");
            expect(! drawsVolumeAt(*curves, inFirstSecond, soft), "and no line lower down there");
            expect(curves->hitTest(inFirstSecond, loud) && ! curves->hitTest(inFirstSecond, soft),
                   "the line is hit where it is drawn");
            // The timeline shows other times, and the curve stays
            view.zoom.setRange({40_tp, 5_td});
            expect(drawsVolumeAt(*curves, inFirstSecond, loud) && curves->hitTest(inFirstSecond, loud));
            view.zoom.setRange({0_tp, 20_td});
        }

        beginTest("Wheel and pinch over the editor scroll and zoom the editor, and leave the timeline");
        const auto timelineStays = [&] {
            return std::abs(arrangementStart()) < 1.0e-9 && std::abs(arrangementScale() * view.zoom.getViewWidthPx() - 20.0) < 1.0e-9;
        };
        const auto fitVerse = [&] { doubleClick(*verse); };
        {
            const Point<float> onCurves {400.0f, 60.0f}, onRuler {400.0f, 6.0f};
            const double fitted = zoom.getTimePerPixel().inSeconds();
            curves->mouseWheelMove(mouseEventFor(*curves, onCurves, onCurves), wheel(0.0f, -0.5f));
            expectGreaterThan(zoom.getStart().inSeconds(), 0.0, "the wheel over the curves scrolls the editor");
            expectWithinAbsoluteError(zoom.getTimePerPixel().inSeconds(), fitted, 1.0e-12);
            expect(timelineStays());

            fitVerse();
            const auto under = zoom.xToTime(400).inSeconds();
            curves->mouseWheelMove(mouseEventFor(*curves, onCurves, onCurves, cmd), wheel(0.0f, 0.1f));
            expectLessThan(zoom.getTimePerPixel().inSeconds(), fitted, "with Cmd it zooms in");
            expectWithinAbsoluteError(zoom.xToTime(400).inSeconds(), under, 1.0e-6, "around the pointer");
            expect(timelineStays());

            fitVerse();
            curves->mouseMagnify(mouseEventFor(*curves, onCurves, onCurves), 2.0f);
            expectWithinAbsoluteError(zoom.getTimePerPixel().inSeconds(), fitted / 2.0, 1.0e-12, "a pinch zooms");
            expectWithinAbsoluteError(zoom.xToTime(400).inSeconds(), under, 1.0e-6, "around the pointer");
            expect(timelineStays());

            fitVerse();
            ruler->mouseWheelMove(mouseEventFor(*ruler, onRuler, onRuler), wheel(0.0f, -0.5f));
            expectGreaterThan(zoom.getStart().inSeconds(), 0.0, "the wheel over its ruler");
            expect(timelineStays());

            fitVerse();
            bar->mouseWheelMove(mouseEventFor(*bar, {400.0f, 4.0f}, {400.0f, 4.0f}), wheel(0.0f, -0.5f));
            expectGreaterThan(zoom.getStart().inSeconds(), 0.0, "and over its scroll bar");
            expect(timelineStays());

            // The playhead's line lies over the ruler and the curves, and passes both on to them
            fitVerse();
            const auto onLine = line->getLocalPoint(curves, onCurves);
            line->mouseWheelMove(mouseEventFor(*line, onLine, onLine), wheel(0.0f, -0.5f));
            expectGreaterThan(zoom.getStart().inSeconds(), 0.0, "over the line, where it crosses the curves");
            fitVerse();
            line->mouseMagnify(mouseEventFor(*line, {400.0f, 6.0f}, {400.0f, 6.0f}), 2.0f);
            expectWithinAbsoluteError(zoom.getTimePerPixel().inSeconds(), fitted / 2.0, 1.0e-12, "and the ruler");
            expect(timelineStays());

            // The list in the left column scrolls by itself, and a swipe it has no use for moves nothing
            fitVerse();
            auto* list = findDescendant<ListBox>(*panel);
            expect(list != nullptr);
            if (list != nullptr)
                list->mouseWheelMove(mouseEventFor(*list), wheel(-0.5f, 0.0f));
            expectWithinAbsoluteError(zoom.getStart().inSeconds(), 0.0, 1.0e-9, "a sideways swipe over the parameter list");
            expect(timelineStays());
        }

        beginTest("Its scroll bar and a drag on its ruler move the editor alone");
        {
            fitVerse();
            const double scale = zoom.getTimePerPixel().inSeconds();
            expectWithinAbsoluteError(bar->getCurrentRangeSize(), scale * axisWidth, 1.0e-9, "the bar shows the editor's range");
            expectEquals(bar->getMaximumRangeLimit(), 8.0, "in the project");
            bar->setCurrentRangeStart(3.0, sendNotificationSync);
            expectWithinAbsoluteError(zoom.getStart().inSeconds(), 3.0, 1.0e-9);
            expect(timelineStays());
            expectWithinAbsoluteError(timelineBar->getCurrentRangeStart(), 0.0, 1.0e-9, "the timeline's bar stays too");

            ruler->mouseDown(mouseEventFor(*ruler, {400.0f, 6.0f}, {400.0f, 6.0f}, left));
            ruler->mouseDrag(mouseEventFor(*ruler, {300.0f, 6.0f}, {400.0f, 6.0f}, left));
            ruler->mouseUp(mouseEventFor(*ruler, {300.0f, 6.0f}, {400.0f, 6.0f}));
            expectWithinAbsoluteError(zoom.getStart().inSeconds(), 3.0 + 100.0 * scale, 1.0e-6, "a drag left by 100 pixels");
            expect(timelineStays());
        }

        beginTest("Scrolling and zooming the timeline leave the editor");
        {
            fitVerse();
            const auto start = zoom.getStart();
            const auto scale = zoom.getTimePerPixel();
            const auto editorStays = [&] { return zoom.getStart() == start && zoom.getTimePerPixel() == scale; };
            timelineRuler->mouseWheelMove(mouseEventFor(*timelineRuler, {400.0f, 6.0f}, {400.0f, 6.0f}), wheel(0.0f, -0.5f));
            expectGreaterThan(arrangementStart(), 0.0);
            expect(editorStays(), "the wheel over the timeline's ruler");
            timelineRuler->mouseMagnify(mouseEventFor(*timelineRuler, {400.0f, 6.0f}, {400.0f, 6.0f}), 2.0f);
            expect(editorStays(), "a pinch there");
            timelineBar->setCurrentRangeStart(1.0, sendNotificationSync);
            expect(editorStays(), "the timeline's scroll bar");
            view.zoom.zoomHorizontally(0.2);
            view.zoom.zoomToRange({4_tp, 5_tp});
            view.zoom.zoomToLevel(ZoomViewState::ZoomLevel::beats);
            expect(editorStays(), "the zoom commands, which act on the timeline");
            expectWithinAbsoluteError(bar->getCurrentRangeStart(), start.inSeconds(), 1.0e-9, "its bar stays too");
            view.zoom.setRange({0_tp, 20_td});
        }

        beginTest("One playhead: each view draws it by its own zoom, and either ruler moves it");
        {
            fitVerse();
            transport.setPosition(1_tp);
            expect(lineIsAt(*line, roundToInt(zoom.timeToX(1_tp))), "at 1 s on the editor's axis");
            expect(lineIsAt(*timelineLine, roundToInt(view.zoom.timeToX(1_tp))), "and on the timeline's");
            expect(roundToInt(zoom.timeToX(1_tp)) != roundToInt(view.zoom.timeToX(1_tp)));

            const int x = roundToInt(zoom.timeToX(te::TimePosition::fromSeconds(1.5)));
            ruler->mouseDown(mouseEventFor(*ruler, {(float) x, 6.0f}, {(float) x, 6.0f}, left));
            ruler->mouseUp(mouseEventFor(*ruler, {(float) x, 6.0f}, {(float) x, 6.0f}));
            expectWithinAbsoluteError(transport.getPosition().inSeconds(), 1.5, 0.011, "a click on the editor's ruler seeks");
            expect(lineIsAt(*line, x));
            expect(lineIsAt(*timelineLine, roundToInt(view.zoom.timeToX(transport.getPosition()))), "the timeline's line goes there too");

            const float timelineX = view.zoom.timeToX(te::TimePosition::fromSeconds(0.5));
            timelineRuler->mouseDown(mouseEventFor(*timelineRuler, {timelineX, 6.0f}, {timelineX, 6.0f}, left));
            timelineRuler->mouseUp(mouseEventFor(*timelineRuler, {timelineX, 6.0f}, {timelineX, 6.0f}));
            expectWithinAbsoluteError(transport.getPosition().inSeconds(), 0.5, 0.03, "a click on the timeline's ruler seeks");
            expect(lineIsAt(*line, roundToInt(zoom.timeToX(transport.getPosition()))), "and moves the editor's line");

            // It scrolls with its own view
            bar->setCurrentRangeStart(0.25, sendNotificationSync);
            expect(lineIsAt(*line, roundToInt(zoom.timeToX(transport.getPosition()))));
        }

        beginTest("A seek while nothing plays: the timeline goes to the playhead, and the editor stays");
        {
            fitVerse();
            view.zoom.setRange({0_tp, 20_td});
            transport.setPosition(50_tp);
            expect(view.zoom.getRange().contains(50_tp), "the timeline jumps to a playhead moved out of it");
            expectWithinAbsoluteError(zoom.getStart().inSeconds(), 0.0, 1.0e-9, "the editor does not");
            expect(! lineIsAt(*line, roundToInt(zoom.timeToX(1_tp))), "its line is out of view");

            // A click on the editor's ruler is a seek like any other: the timeline comes to it
            const int x = roundToInt(zoom.timeToX(1_tp));
            const auto start = zoom.getStart();
            ruler->mouseDown(mouseEventFor(*ruler, {(float) x, 6.0f}, {(float) x, 6.0f}, left));
            ruler->mouseUp(mouseEventFor(*ruler, {(float) x, 6.0f}, {(float) x, 6.0f}));
            expectWithinAbsoluteError(transport.getPosition().inSeconds(), 1.0, 0.011);
            expect(zoom.getStart() == start, "the editor, clicked in, stays");
            expect(view.zoom.getRange().contains(transport.getPosition()), "the timeline shows the playhead again");
            view.zoom.setRange({0_tp, 20_td});
        }

        beginTest("The editor's line scrubs the tune, as the timeline's does");
        {
            fitVerse();
            transport.setPosition(1_tp);
            const float from = zoom.timeToX(1_tp), to = zoom.timeToX(te::TimePosition::fromSeconds(1.5));
            for (int clicks : {1, 2}) {
                // No double-click is for what lies under this line: its second press grabs the line as the first
                transport.setPosition(1_tp);
                transport.play(false);
                expect(transport.isPlaying());
                line->mouseDown(mouseEventFor(*line, {from, 60.0f}, {from, 60.0f}, left, clicks));
                expect(! transport.isPlaying() && transport.isUserDragging(), "a press stops the tune, to scrub: press " + String(clicks));
                line->mouseDrag(mouseEventFor(*line, {to, 60.0f}, {from, 60.0f}, left, clicks));
                expectWithinAbsoluteError(transport.getPosition().inSeconds(), 1.5, 0.011, "the playhead follows the pointer, on the editor's axis");
                expect(timelineStays(), "the timeline is held while the line is dragged");
                line->mouseUp(mouseEventFor(*line, {to, 60.0f}, {from, 60.0f}, {}, clicks));
                expect(! transport.isUserDragging());
            }
            // Past the editor's edge the drag scrolls the editor
            line->mouseDown(mouseEventFor(*line, {to, 60.0f}, {to, 60.0f}, left));
            line->mouseDrag(mouseEventFor(*line, {(float) axisWidth + 40.0f, 60.0f}, {to, 60.0f}, left));
            expectGreaterThan(zoom.getStart().inSeconds(), 0.0);
            expect(timelineStays());
            line->mouseDrag(mouseEventFor(*line, {to, 60.0f}, {to, 60.0f}, left));  // back inside: no more scrolling
            line->mouseUp(mouseEventFor(*line, {to, 60.0f}, {to, 60.0f}));
            expect(! line->hitTest(roundToInt(zoom.timeToX(transport.getPosition())), ruler->getHeight() - 2),
                   "on the loop strip the line is not grabbed");
            transport.setPosition(1_tp);
        }

        beginTest("Follow is the timeline's setting for both views; a view scrolled by hand in playback is held alone");
        {
            fitVerse();
            view.zoom.setRange({0_tp, 20_td});
            expect(view.zoom.followsPlayback() && zoom.followsPlayback(), "on in a new project");
            const auto followAfterJump = [&] {
                transport.setPosition(1_tp);
                transport.play(false);
                view.zoom.setRange({100_tp, 20_td});
                bar->setCurrentRangeStart(100.0, sendNotificationSync);
                transport.setPosition(2_tp);  // a jump, which both views hear
                const std::pair<bool, bool> follow {view.zoom.getRange().contains(2_tp), zoom.getRange().contains(2_tp)};
                transport.stop(false, false);
                return follow;
            };
            expect(followAfterJump() == std::pair(true, true), "both go to the playing playhead");
            view.zoom.setFollowsPlayback(false);
            expect(! zoom.followsPlayback(), "turned off for the timeline, it is off for the editor");
            expect(! (bool) savedView(view).getProperty(IDs::followPlayback, true));
            expect(followAfterJump() == std::pair(false, false), "neither follows");
            view.zoom.setFollowsPlayback(true);
            expect(zoom.followsPlayback());
            expect(followAfterJump() == std::pair(true, true));

            fitVerse();
            view.zoom.setRange({0_tp, 20_td});
            transport.setPosition(1_tp);
            transport.play(false);
            expect(view.zoom.isFollowingPlayhead() && zoom.isFollowingPlayhead());
            curves->mouseWheelMove(mouseEventFor(*curves, {400.0f, 60.0f}, {400.0f, 60.0f}), wheel(0.0f, -0.5f));
            expect(zoom.isFollowSuspended() && ! zoom.isFollowingPlayhead(), "the editor, scrolled by hand, is held");
            expect(! view.zoom.isFollowSuspended() && view.zoom.isFollowingPlayhead(), "the timeline follows on");
            const auto scrollTimeline = [&] {
                timelineRuler->mouseWheelMove(mouseEventFor(*timelineRuler, {400.0f, 6.0f}, {400.0f, 6.0f}), wheel(0.0f, -0.5f));
                TestHelpers::flushMessageQueue();  // the editor hears of the timeline's hold
            };
            scrollTimeline();
            expect(view.zoom.isFollowSuspended(), "the timeline, scrolled by hand, is held too");
            expect(zoom.isFollowSuspended(), "which does not let the editor go");
            view.zoom.resumeFollow();  // what the Follow command does for a view that is held
            TestHelpers::flushMessageQueue();
            expect(view.zoom.isFollowingPlayhead() && zoom.isFollowingPlayhead(), "let go, the timeline takes the editor with it");

            scrollTimeline();
            expect(view.zoom.isFollowSuspended() && ! zoom.isFollowSuspended() && zoom.isFollowingPlayhead(),
                   "the timeline held, the editor follows on");
            curves->mouseWheelMove(mouseEventFor(*curves, {400.0f, 60.0f}, {400.0f, 60.0f}), wheel(0.0f, -0.5f));
            expect(zoom.isFollowSuspended());
            transport.setPosition(te::TimePosition::fromSeconds(1.5));  // a jump ends both holds
            expect(view.zoom.isFollowingPlayhead() && zoom.isFollowingPlayhead());
            transport.stop(false, false);
            TestHelpers::flushMessageQueue();
            view.zoom.setRange({0_tp, 20_td});
        }

        beginTest("The editor's view is saved with the edit, is no edit to undo, and comes back with the editor");
        TestHelpers::flushMessageQueue();
        edit->resetChangedStatus();
        doubleClick(*chorus);
        ruler->mouseMagnify(mouseEventFor(*ruler, {400.0f, 6.0f}, {400.0f, 6.0f}), 2.0f);
        bar->setCurrentRangeStart(6.5, sendNotificationSync);
        const double savedStart = zoom.getStart().inSeconds(), savedScale = zoom.getTimePerPixel().inSeconds();
        expectWithinAbsoluteError(savedStart, 6.5, 1.0e-9);
        expectWithinAbsoluteError((double) savedView(view)[IDs::viewStartTime], savedStart, 1.0e-9, "kept under CLIPEDITORZOOM");
        expectWithinAbsoluteError((double) savedView(view)[IDs::viewTimePerPixel], savedScale, 1.0e-12);
        expect(! undo.canUndo(), "fitting, scrolling and zooming the editor leave nothing to undo");
        TestHelpers::flushMessageQueue();
        expect(! edit->hasChangedSinceSaved(), "and are no change to save by themselves");
        expectEquals(edit->state.getNumChildren(), edit->state.createCopy().getNumChildren());
        {
            close();
            expect(findChild<ClipEditorPanel>(studio) == nullptr);
            expectEquals(countDescendants<RulerComponent>(studio), 1, "closed, the editor's ruler is gone");
            expectEquals(countDescendants<PlayheadComponent>(studio), 1, "and its line");
            expectEquals(countDescendants<TimeScrollBar>(studio), 1, "and its scroll bar");
            expectWithinAbsoluteError((double) savedView(view)[IDs::viewStartTime], savedStart, 1.0e-9, "its view stays in the edit");

            auto* reopened = openByID(*chorus);
            expect(reopened != nullptr);
            if (reopened == nullptr)
                return;
            expectWithinAbsoluteError(reopened->getZoom().getStart().inSeconds(), savedStart, 1.0e-9, "open again, it is where it was");
            expectWithinAbsoluteError(reopened->getZoom().getTimePerPixel().inSeconds(), savedScale, 1.0e-12);
            reopened = openByID(*verse);
            expect(reopened != nullptr && view.clipEditorClip.get() == verse->itemID);
            if (reopened == nullptr)
                return;
            expectWithinAbsoluteError(reopened->getZoom().getStart().inSeconds(), savedStart, 1.0e-9,
                                      "another clip opened without a double-click leaves it too");
            openByID(*chorus);
        }
        {
            // As the project's file has it: every value as text
            const auto file = edit->state.toXmlString();
            const auto reopen = [&](const String& xml) {
                auto reopened = te::Edit::createEdit({engine, ValueTree::fromXml(xml), te::ProjectItemID::createNewID(te::ProjectID(0))});
                prepareOpenedEdit(*reopened);
                return reopened;
            };
            {
                auto reopened = reopen(file);
                EditViewState reopenedView(*reopened, selection);
                EditComponent reopenedStudio(*reopened, reopenedView, {});
                reopenedStudio.setSize(1000, 800);
                TestHelpers::flushMessageQueue();
                auto* reopenedPanel = findChild<ClipEditorPanel>(reopenedStudio);
                expect(reopenedPanel != nullptr, "the project opens with the clip it was saved with");
                if (reopenedPanel != nullptr) {
                    expectWithinAbsoluteError(reopenedPanel->getZoom().getStart().inSeconds(), savedStart, 1.0e-9,
                                              "and the editor shows the range it was saved with");
                    expectWithinAbsoluteError(reopenedPanel->getZoom().getTimePerPixel().inSeconds(), savedScale, 1.0e-12);
                }
            }

            beginTest("A project saved before the editor had a view of its own opens with its clip shown whole");
            auto old = ValueTree::fromXml(file);
            auto oldSettings = old.getChildWithName(IDs::EDITVIEWSTATE);
            expect(oldSettings.getChildWithName(IDs::CLIPEDITORZOOM).isValid());
            oldSettings.removeChild(oldSettings.getChildWithName(IDs::CLIPEDITORZOOM), nullptr);
            {
                auto reopened = reopen(old.toXmlString());
                EditViewState reopenedView(*reopened, selection);
                expect(reopenedView.clipEditorClip.get() == chorus->itemID);
                EditComponent reopenedStudio(*reopened, reopenedView, {});
                reopenedStudio.setSize(1000, 800);
                TestHelpers::flushMessageQueue();
                auto* reopenedPanel = findChild<ClipEditorPanel>(reopenedStudio);
                expect(reopenedPanel != nullptr);
                if (reopenedPanel != nullptr) {
                    const auto& fitted = reopenedPanel->getZoom();
                    expectWithinAbsoluteError(fitted.timeToX(6_tp), (float) margin, 0.01f, "Chorus, a margin in");
                    expectWithinAbsoluteError(fitted.timeToX(8_tp), (float) (axisWidth - margin), 0.01f);
                }
                expect(! reopened->getUndoManager().canUndo());
            }

            beginTest("The Player makes no editor view in a project it opens, and keeps one that Studio saved");
            for (const bool viz : {false, true}) {
                auto reopened = reopen(old.toXmlString());
                EditViewState playerView(*reopened, selection);
                playerView.showAsPlayer(viz, {});
                EditComponent player(*reopened, playerView, {.showEditingPanels = false, .autoFitTrackHeights = true});
                player.setSize(1000, 800);
                TestHelpers::flushMessageQueue();
                expect(findChild<ClipEditorPanel>(player) == nullptr);
                expect(! savedView(playerView).isValid(), "no view is made for an editor that is never built");
                expectEquals(countDescendants<RulerComponent>(player), 1);
                expectEquals(countDescendants<PlayheadComponent>(player), 1);
                expectEquals(countDescendants<TimeScrollBar>(player), 1);
                reopened->getTransport().setPosition(7_tp);
                expect(! savedView(playerView).isValid());
            }
            {
                auto reopened = reopen(file);
                EditViewState playerView(*reopened, selection);
                playerView.showAsPlayer(false, {});
                EditComponent player(*reopened, playerView, {.showEditingPanels = false, .autoFitTrackHeights = true});
                player.setSize(1000, 800);
                TestHelpers::flushMessageQueue();
                auto& playerTransport = reopened->getTransport();
                playerTransport.play(false);
                playerTransport.setPosition(1_tp);
                playerTransport.stop(false, false);
                expectWithinAbsoluteError((double) savedView(playerView)[IDs::viewStartTime], savedStart, 1.0e-9,
                                          "Studio's editor view is still in the project, as it was");
            }
        }

        beginTest("Closed in playback with Follow on, the editor leaves nothing behind that follows");
        {
            panel = doubleClick(*chorus);
            expect(panel != nullptr);
            if (panel == nullptr)
                return;
            const auto savedStartNow = [&] { return (double) savedView(view)[IDs::viewStartTime]; };
            transport.setPosition(6_tp);
            transport.play(false);
            findChild<TimeScrollBar>(*panel)->setCurrentRangeStart(100.0, sendNotificationSync);
            transport.setPosition(7_tp);
            expectLessThan(savedStartNow(), 7.0, "open, it follows the playing playhead, and its saved view with it");
            const double leftAt = savedStartNow();

            close();
            expect(findChild<ClipEditorPanel>(studio) == nullptr && transport.isPlaying());
            view.zoom.setRange({100_tp, 20_td});
            transport.setPosition(1_tp);
            expect(view.zoom.getRange().contains(1_tp), "the timeline follows on");
            expectWithinAbsoluteError(savedStartNow(), leftAt, 1.0e-9, "nothing moves the closed editor's view");
            view.zoom.setFollowsPlayback(false);  // what the editor copied: nobody is left to hear it
            view.zoom.setFollowsPlayback(true);
            transport.setPosition(3_tp);
            TestHelpers::flushMessageQueue();
            transport.stop(false, false);
            transport.setPosition(40_tp);
            TestHelpers::flushMessageQueue();
            expectWithinAbsoluteError(savedStartNow(), leftAt, 1.0e-9);
            expect(! undo.canUndo());
            view.zoom.setRange({0_tp, 20_td});
        }

        beginTest("Nothing of the editor takes the keyboard focus");
        {
            panel = openByID(*chorus);
            expect(panel != nullptr);
            if (panel == nullptr)
                return;
            for (auto* c : KeyboardFocusTraverser().getAllComponents(&studio))
                expect(c != panel && ! panel->isParentOf(c), "in the focus order: " + String(typeid(*c).name()));
            expect(! panel->getWantsKeyboardFocus());
            for (auto* c : panel->getChildren())
                expect(! c->getWantsKeyboardFocus(), "wants the focus: " + String(typeid(*c).name()));
        }

        beginTest("The editor's time axis keeps to the timeline's left edge");
        {
            const auto wereKeys = getNoteKeys(engine);
            setNoteKeys(engine, wereKeys == NoteKeys::hidden ? NoteKeys::piano : NoteKeys::hidden);
            TestHelpers::flushMessageQueue();
            const int newLeft = view.getTimelineLeft();
            expect(newLeft != axisLeft);
            auto* editorRuler = findChild<RulerComponent>(*panel);
            expectEquals(editorRuler->getX(), newLeft);
            expectEquals(editorRuler->getWidth(), 1000 - newLeft);
            expectEquals(panel->getZoom().getViewWidthPx(), 1000 - newLeft, "its view is as wide as its ruler again");
            expectEquals(findChild<PlayheadComponent>(*panel)->getX(), newLeft);
            expectEquals(findChild<TimeScrollBar>(*panel)->getX(), newLeft);
            setNoteKeys(engine, wereKeys);
            TestHelpers::flushMessageQueue();
        }
        close();
        expect(! undo.canUndo());
    }
};

static ClipEditorPanelTests clipEditorPanelTests;

}  // namespace MoTool::Tests
