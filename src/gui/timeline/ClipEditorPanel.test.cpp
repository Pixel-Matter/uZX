#include <JuceHeader.h>

#include "ClipEditorPanel.h"
#include "ClipEditorContent.h"
#include "ComponentTestHelpers.h"
#include "EditComponent.h"
#include "EditStackLayout.h"
#include "PsgClipComponent.h"
#include "VelocityLaneComponent.h"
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

/** A hundred frames at 50 a second: channel A's volume is 15 in the first second, 8 in the second and 4 in
    the last frame, and every frame sets B's, so each stays in the clip. */
uZX::PsgData makeTune() {
    uZX::PsgData data {std::vector<uZX::PsgRegsFrame>(100), {50.0, 1}};
    for (size_t i = 0; i < data.frames.size(); ++i)
        data.frames[i] = {{uZX::PsgRegType::VolumeB, static_cast<uint8_t>(i % 16)}};
    data.frames[0] = {{uZX::PsgRegType::VolumeA, 15}, {uZX::PsgRegType::VolumeB, 0}};
    data.frames[50] = {{uZX::PsgRegType::VolumeA, 8}, {uZX::PsgRegType::VolumeB, 2}};
    data.frames[99] = {{uZX::PsgRegType::VolumeA, 4}, {uZX::PsgRegType::VolumeB, 3}};
    return data;
}

/** The y of a volume's line in a parameter view `height` tall. */
int volumeY(int volume, int height) {
    return roundToInt(1.0f + (1.0f - (float) volume / 15.0f) * (float) (height - 2));
}

/** How much lighter `curves` is at (x, y), a pixel up or down, for the line of channel A's volume: against
    the same view of channel C's volume, which no frame sets, so it has no line. 0 where no line is drawn. */
float volumeLineContrast(PsgParamEditorComponent& curves, int x, int y) {
    const auto was = curves.getCurrentParam();
    const auto snapshot = [&](PsgParamType param) {
        curves.setCurrentParam(param);
        return curves.createComponentSnapshot(curves.getLocalBounds(), true, 1.0f);
    };
    const auto volume = snapshot(PsgParamType::VolumeA), reference = snapshot(PsgParamType::VolumeC);
    curves.setCurrentParam(was);
    float contrast = 0.0f;
    for (int row = y - 1; row <= y + 1; ++row)
        contrast = jmax(contrast, volume.getPixelAt(x, row).getBrightness() - reference.getPixelAt(x, row).getBrightness());
    return contrast;
}

/** Whether `curves` draws channel A's volume through (x, y), a pixel up or down. */
bool drawsVolumeAt(PsgParamEditorComponent& curves, int x, int y) {
    return volumeLineContrast(curves, x, y) > 0.0f;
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

        beginTest("One place says which clip is open, if the panel can edit it: show writes its id, and open selects it too");
        {
            te::Clip::Ptr notes = track->insertMIDIClip("Notes", {3_tp, 1_td}, nullptr);
            te::Clip::Ptr audio = track->insertWaveClip("Audio", File(), {{4_tp, 1_td}, {}}, false);
            expect(ClipEditor::canEdit(*verse) && ClipEditor::canEdit(*notes) && ! ClipEditor::canEdit(*audio),
                   "a PSG clip and a MIDI clip, not an audio clip");
            expect(! ClipEditor::open(view, *audio), "no editor for an audio clip");
            expect(view.clipEditorClip.get().isInvalid() && ! selection.isSelected(audio.get()), "which changes nothing");
            audio->removeFromParent();
            expect(ClipEditor::open(view, *notes));
            expect(view.clipEditorClip.get() == notes->itemID && selection.isSelected(notes.get()));
            expect(ClipEditor::open(view, *verse));
            expect(view.clipEditorClip.get() == verse->itemID && selection.isSelected(verse.get()));
            view.disableClipSelection = true;  // as in the Player
            expect(ClipEditor::open(view, *chorus));
            expect(view.clipEditorClip.get() == chorus->itemID && selection.isSelected(verse.get()),
                   "where clips are not selected, the selection stays");
            view.disableClipSelection = false;

            // Shown only: the open clip is another, and what is selected stays
            selection.selectOnly(*track);
            expect(! ClipEditor::show(view, *audio) && view.clipEditorClip.get() == chorus->itemID,
                   "no editor shows an audio clip");
            expect(ClipEditor::show(view, *notes));
            expect(view.clipEditorClip.get() == notes->itemID, "show writes the clip's id");
            expect(selection.isSelected(track) && selection.getNumObjectsSelected() == 1, "and selects nothing");
            expect(ClipEditor::show(view, *verse) && view.clipEditorClip.get() == verse->itemID);
            expect(selection.isSelected(track) && ! selection.isSelected(verse.get()));
            view.clipEditorClip = te::EditItemID();
            selection.deselectAll();
            notes->removeFromParent();
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();

            const ModifierKeys right {ModifierKeys::rightButtonModifier};
            expect(ClipEditor::opensClip(left) && ! ClipEditor::opensClip(right) && ! ClipEditor::opensClip({}),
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
            curves->setCurrentParam(PsgParamType::VolumeC);
            for (const int volume : {0, 8, 15})
                expect(! curves->hitTest(inFirstSecond, volumeY(volume, height)),
                       "a parameter the clip never sets has no line to click, at " + String(volume));
            curves->setCurrentParam(PsgParamType::VolumeA);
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
            if (list != nullptr)
                list->mouseMagnify(mouseEventFor(*list), 2.0f);
            expectWithinAbsoluteError(zoom.getTimePerPixel().inSeconds(), fitted, 1.0e-12, "nor does a pinch there zoom");
            expectWithinAbsoluteError(zoom.getStart().inSeconds(), 0.0, 1.0e-9);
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
        const int editsOwnChildren = edit->state.getNumChildren();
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
        expectEquals(edit->state.getNumChildren(), editsOwnChildren, "nor anything new in the edit's own state");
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

            // Whether the project opens with Chorus, the clip it was saved with, across the editor's width
            const auto opensWithChorusWhole = [&](const ValueTree& project) {
                auto reopened = reopen(project.toXmlString());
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
            };

            beginTest("A project saved before the editor had a view of its own opens with its clip shown whole");
            auto old = ValueTree::fromXml(file);
            auto oldSettings = old.getChildWithName(IDs::EDITVIEWSTATE);
            expect(oldSettings.getChildWithName(IDs::CLIPEDITORZOOM).isValid());
            oldSettings.removeChild(oldSettings.getChildWithName(IDs::CLIPEDITORZOOM), nullptr);
            opensWithChorusWhole(old);

            beginTest("So does one whose saved editor view has a scale that can show nothing, as a damaged file has");
            for (const char* scale : {"0", "-0.01", "nan"}) {
                auto damaged = ValueTree::fromXml(file);
                damaged.getChildWithName(IDs::EDITVIEWSTATE).getChildWithName(IDs::CLIPEDITORZOOM)
                    .setProperty(IDs::viewTimePerPixel, scale, nullptr);
                opensWithChorusWhole(damaged);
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

        beginTest("A double-click on a clip shows it whole in an editor that was closed, whatever view was saved");
        {
            expect(findChild<ClipEditorPanel>(studio) == nullptr && savedView(view).hasProperty(IDs::viewTimePerPixel),
                   "closed, with a view saved for it");
            panel = doubleClick(*verse);
            expect(panel != nullptr);
            if (panel == nullptr)
                return;
            expectWithinAbsoluteError(panel->getZoom().getStart().inSeconds(), 0.0, 1.0e-9, "Verse from the project's start");
            expectWithinAbsoluteError(panel->getZoom().timeToX(2_tp), (float) (axisWidth - 2 * margin), 0.01f, "across the width");
            close();
        }

        beginTest("An editor is built with the timeline's Follow, on or off, and knows a timeline that is held");
        {
            view.zoom.setFollowsPlayback(false);  // the closed editor's saved view still says on
            expect((bool) savedView(view).getProperty(IDs::followPlayback, false) && ! view.zoom.followsPlayback());
            panel = openByID(*chorus);
            expect(panel != nullptr);
            if (panel == nullptr)
                return;
            expect(! panel->getZoom().followsPlayback(), "opened with Follow off, the editor does not follow either");
            view.zoom.setFollowsPlayback(true);
            expect(panel->getZoom().followsPlayback(), "and follows when it is turned on");
            close();

            // Built while the timeline is held: let go, the timeline takes this editor with it too
            view.zoom.setRange({0_tp, 20_td});
            transport.setPosition(6_tp);
            transport.play(false);
            timelineRuler->mouseWheelMove(mouseEventFor(*timelineRuler, {400.0f, 6.0f}, {400.0f, 6.0f}), wheel(0.0f, -0.5f));
            TestHelpers::flushMessageQueue();
            expect(view.zoom.isFollowSuspended());
            panel = openByID(*chorus);
            expect(panel != nullptr);
            if (panel == nullptr)
                return;
            auto* heldCurves = findDescendant<PsgParamEditorComponent>(*panel);
            heldCurves->mouseWheelMove(mouseEventFor(*heldCurves, {400.0f, 60.0f}, {400.0f, 60.0f}), wheel(0.0f, -0.5f));
            expect(panel->getZoom().isFollowSuspended(), "the editor, scrolled by hand, is held as well");
            view.zoom.resumeFollow();  // what the Follow command does for a timeline that is held
            TestHelpers::flushMessageQueue();
            expect(view.zoom.isFollowingPlayhead() && panel->getZoom().isFollowingPlayhead(), "both follow again");

            // The Follow command reads the timeline alone. With only the editor held it finds nothing to let
            // go and turns Follow off, for both views; pressed again it turns Follow on, and both follow
            heldCurves->mouseWheelMove(mouseEventFor(*heldCurves, {400.0f, 60.0f}, {400.0f, 60.0f}), wheel(0.0f, -0.5f));
            expect(panel->getZoom().isFollowSuspended() && ! view.zoom.isFollowSuspended());
            view.zoom.setFollowsPlayback(false);
            expect(! panel->getZoom().followsPlayback() && ! panel->getZoom().isFollowingPlayhead()
                       && ! view.zoom.isFollowingPlayhead(), "off for both");
            view.zoom.setFollowsPlayback(true);
            expect(view.zoom.isFollowingPlayhead() && panel->getZoom().isFollowingPlayhead(), "and on for both");
            transport.stop(false, false);
            TestHelpers::flushMessageQueue();
            close();
            view.zoom.setRange({0_tp, 20_td});
        }

        beginTest("With a PSG clip open, nothing of the editor takes the keyboard focus");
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
        beginTest("The editor shows the open clip's whole track: the line of every PSG clip, the open clip's lit");
        te::Clip::Ptr bridge = track->insertMIDIClip("Bridge", {3_tp, 2_td}, nullptr);
        TestHelpers::flushMessageQueue();
        undo.clearUndoHistory();
        panel = doubleClick(*chorus);
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto* trackCurves = findDescendant<PsgParamEditorComponent>(*panel);
        const auto& trackZoom = panel->getZoom();
        const int trackWidth = trackCurves->getWidth(), trackHeight = trackCurves->getHeight();
        // Ten seconds across the editor: Verse to 2 s, Bridge from 3 to 5 s, Chorus from 6 to 8 s
        {
            auto saved = savedView(view);
            saved.setProperty(IDs::viewStartTime, 0.0, nullptr);
            saved.setProperty(IDs::viewTimePerPixel, 10.0 / trackWidth, nullptr);
            TestHelpers::flushMessageQueue();
        }
        const auto xAt = [&](double seconds) { return roundToInt(trackZoom.timeToX(te::TimePosition::fromSeconds(seconds))); };
        const int loudRow = volumeY(15, trackHeight), softRow = volumeY(8, trackHeight);
        trackCurves->setCurrentParam(PsgParamType::VolumeA);
        {
            expect(drawsVolumeAt(*trackCurves, xAt(6.5), loudRow) && drawsVolumeAt(*trackCurves, xAt(7.5), softRow),
                   "Chorus, the open clip, at its time in the project");
            expect(drawsVolumeAt(*trackCurves, xAt(1.5), softRow) && ! drawsVolumeAt(*trackCurves, xAt(1.5), loudRow),
                   "Verse, at its own");
            for (const double between : {2.5, 4.0, 5.5, 9.0})
                expect(! drawsVolumeAt(*trackCurves, xAt(between), softRow) && ! drawsVolumeAt(*trackCurves, xAt(between), loudRow),
                       "no line outside the PSG clips, at " + String(between) + " s");
            const float lit = volumeLineContrast(*trackCurves, xAt(7.5), softRow);
            const float dim = volumeLineContrast(*trackCurves, xAt(1.5), softRow);
            expect(dim > 0.02f && lit > 1.5f * dim, "the open clip's line is lit, the other's dim: " + String(lit) + ", " + String(dim));
        }

        beginTest("Each clip of the track has its extent marked: the open one lit, one that has no line named");
        {
            const auto isPsg = [](const te::Clip& clip) { return dynamic_cast<const PsgClip*>(&clip) != nullptr; };
            Image frames(Image::ARGB, trackWidth, 40, true);
            {
                Graphics g(frames);
                ClipEditor::paintTrackClipFrames(g, frames.getBounds(), trackZoom, *track, chorus.get(), isPsg);
            }
            const auto alphaAt = [&](double seconds, int y) { return (int) frames.getPixelAt(xAt(seconds), y).getAlpha(); };
            // Whether anything is drawn in the band of the clip that starts at `start`, 2 s long, but its fill
            const auto isNamed = [&](double start) {
                const auto fill = frames.getPixelAt(xAt(start) + 2, 2);
                for (int y = 0; y < frames.getHeight(); ++y)
                    for (int x = xAt(start) + 2; x < xAt(start + 2.0) - 2; ++x)
                        if (frames.getPixelAt(x, y) != fill)
                            return true;
                return false;
            };
            expect(alphaAt(1.0, 2) > 0 && alphaAt(4.0, 2) > 0 && alphaAt(7.0, 2) > 0, "a band over each of the three clips");
            expectEquals(alphaAt(2.5, 2), 0, "nothing between them");
            expectEquals(alphaAt(5.5, 2), 0);
            expectEquals(alphaAt(9.0, 2), 0, "nor after the last");
            expect(alphaAt(7.0, 2) > alphaAt(1.0, 2), "the open clip's band is the lit one");
            for (const double start : {0.0, 3.0, 6.0}) {
                const int first = xAt(start), last = xAt(start + 2.0) - 1;
                expect(frames.getPixelAt(first, 2).getAlpha() > frames.getPixelAt(first + 2, 2).getAlpha(), "an edge where a clip starts");
                expect(frames.getPixelAt(last, 2).getAlpha() > frames.getPixelAt(last - 2, 2).getAlpha(), "and where it ends");
            }
            expect(isNamed(3.0), "Bridge, a MIDI clip the PSG view draws nothing in, has its name");
            expect(! isNamed(0.0) && ! isNamed(6.0), "the PSG clips have their lines instead");

            // The PSG view draws them under its lines: the same clips, with and without Bridge's band
            const auto inView = [&] { return trackCurves->createComponentSnapshot(trackCurves->getLocalBounds(), true, 1.0f); };
            const auto withBridge = inView();
            bridge->setStart(8_tp, false, true);
            const auto withoutBridge = inView();
            undo.undo();
            undo.clearUndoHistory();
            expect(withBridge.getPixelAt(xAt(4.0), 30) != withoutBridge.getPixelAt(xAt(4.0), 30), "Bridge's band in the view");
            expect(withBridge.getPixelAt(xAt(2.5), 30) == withoutBridge.getPixelAt(xAt(2.5), 30), "and none beside it");
        }

        beginTest("A click in another PSG clip's extent opens that clip, and the editor's view stays");
        {
            const auto start = trackZoom.getStart();
            const auto scale = trackZoom.getTimePerPixel();
            const auto position = transport.getPosition();
            const auto clickAt = [&](double seconds, int y, ModifierKeys buttons) {
                const Point<float> point {(float) xAt(seconds), (float) y};
                const bool hit = trackCurves->hitTest(xAt(seconds), y);
                if (hit)
                    trackCurves->mouseDown(mouseEventFor(*trackCurves, point, point, buttons));
                TestHelpers::flushMessageQueue();
                return hit;
            };
            expect(view.clipEditorClip.get() == chorus->itemID);
            expect(! clickAt(4.0, 30, left), "a MIDI clip takes no click here: the curves open the clips that have curves");
            expect(! clickAt(2.5, 30, left), "nor does the gap between clips");
            expect(view.clipEditorClip.get() == chorus->itemID);
            expect(clickAt(1.5, 30, ModifierKeys(ModifierKeys::rightButtonModifier)), "Verse's extent takes the click");
            expect(view.clipEditorClip.get() == chorus->itemID, "the menu's click opens nothing");

            expect(clickAt(1.5, 30, left), "anywhere in Verse's extent, not only on its line");
            expect(view.clipEditorClip.get() == verse->itemID, "Verse is the open clip");
            expect(selection.isSelected(verse.get()) && ! selection.isSelected(chorus.get()), "and the selected one");
            expect(findChild<ClipEditorPanel>(studio) == panel, "in the same editor");
            expect(trackZoom.getStart() == start && trackZoom.getTimePerPixel() == scale, "which shows what it showed");
            expect(transport.getPosition() == position, "the playhead stays");
            expect(timelineStays());
            const float lit = volumeLineContrast(*trackCurves, xAt(1.5), softRow);
            const float dim = volumeLineContrast(*trackCurves, xAt(7.5), softRow);
            expect(dim > 0.02f && lit > 1.5f * dim, "Verse's line is the lit one now: " + String(lit) + ", " + String(dim));

            // The open clip: only its line takes a click, which selects it
            selection.deselectAll();
            expect(! clickAt(1.5, softRow + 20, left), "beside the open clip's line nothing is clicked");
            expect(clickAt(1.5, softRow, left), "on its line");
            expect(selection.isSelected(verse.get()) && view.clipEditorClip.get() == verse->itemID, "the clip is selected");
            expect(! trackCurves->hitTest(xAt(2.5), softRow), "the line ends with the clip");

            expect(clickAt(6.5, 30, left));
            expect(view.clipEditorClip.get() == chorus->itemID && selection.isSelected(chorus.get()), "and back to Chorus");
            expect(trackZoom.getStart() == start && trackZoom.getTimePerPixel() == scale);
            expect(! undo.canUndo(), "opening a clip is no edit");
        }

        beginTest("A line is drawn within its clip's extent, and again when a clip of the track changes");
        {
            // Buffered: what the view painted last is shown until it asks to be painted again
            auto* wrapper = trackCurves->getParentComponent();
            trackCurves->setBufferedToImage(true);
            const auto shown = [&] {
                return wrapper->createComponentSnapshot(wrapper->getLocalBounds(), false, 1.0f)
                           .getClippedImage(trackCurves->getBounds());
            };
            const auto lineAt = [&](const Image& image, double seconds, int row) {
                const auto base = image.getPixelAt(xAt(seconds), row + 10);
                for (int y = row - 1; y <= row + 1; ++y)
                    if (image.getPixelAt(xAt(seconds), y).getBrightness() > base.getBrightness() + 0.1f)
                        return true;
                return false;
            };
            expect(lineAt(shown(), 7.5, softRow), "Chorus's second half");

            // Cut to its first second, Chorus keeps the frames of the second, which are not played
            undo.beginNewTransaction();
            chorus->setLength(1_td, true);
            expect(! lineAt(shown(), 7.5, softRow), "nothing is drawn past the clip's end");
            expect(lineAt(shown(), 6.5, loudRow), "its first half stays");
            expect(! trackCurves->hitTest(xAt(7.5), softRow), "and nothing is clicked there");
            undo.undo();
            expect(lineAt(shown(), 7.5, softRow), "whole again");

            // Verse, not the open clip, moved a second later
            undo.beginNewTransaction();
            verse->setStart(1_tp, false, true);
            expect(lineAt(shown(), 2.5, softRow) && ! lineAt(shown(), 1.5, softRow), "a moved clip's line moves with it");
            undo.undo();
            expect(lineAt(shown(), 1.5, softRow) && ! lineAt(shown(), 2.5, softRow));

            // A clip that goes, and comes back
            undo.beginNewTransaction();
            verse->removeFromParent();
            expect(! lineAt(shown(), 1.5, softRow), "a deleted clip's line goes");
            undo.undo();
            TestHelpers::flushMessageQueue();
            expect(lineAt(shown(), 1.5, softRow), "and comes back with the clip");
            // Cut at its start, Chorus keeps the frames before it: its second half is left, from 7 s
            undo.beginNewTransaction();
            chorus->setStart(7_tp, true, false);
            expect(chorus->getEditTimeRange() == te::TimeRange(7_tp, 8_tp));
            expect(! lineAt(shown(), 6.5, loudRow), "nothing is drawn before the clip's start");
            expect(! trackCurves->hitTest(xAt(6.5), loudRow), "and nothing is clicked there");
            expect(lineAt(shown(), 7.5, softRow), "its second half stays");
            chorus->setStart(te::TimePosition::fromSeconds(7.5), true, false);
            expect(lineAt(shown(), 7.75, softRow) && trackCurves->hitTest(xAt(7.75), softRow),
                   "a value set before the start holds from it");
            expect(! lineAt(shown(), 7.25, softRow));
            undo.undo();
            expect(lineAt(shown(), 6.5, loudRow), "whole again");
            trackCurves->setBufferedToImage(false);
            undo.clearUndoHistory();
        }

        beginTest("A PSG clip without frames opens to the grid and the track's bands, with no line");
        {
            uZX::PsgData nothing {{}, {50.0, 1}};
            te::Clip::Ptr silence = PsgClip::insertTo(*track, nothing, {{9_tp, 1_td}, {}}, "Silence");
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
            expect(openByID(*silence) == panel && view.clipEditorClip.get() == silence->itemID);
            const auto image = trackCurves->createComponentSnapshot(trackCurves->getLocalBounds(), true, 1.0f);
            expect(! image.getPixelAt(xAt(8.5), 30).isTransparent(), "the grid's background is drawn");
            expect(image.getPixelAt(xAt(9.5), 30) != image.getPixelAt(xAt(8.5), 30), "the open clip's band, lit");
            expect(image.getPixelAt(xAt(7.0), 30) != image.getPixelAt(xAt(8.5), 30), "and the bands of the track's other clips");
            for (const int volume : {0, 15})
                expect(! trackCurves->hitTest(xAt(9.5), volumeY(volume, trackHeight)), "no line to click");
            expect(trackCurves->hitTest(xAt(7.0), 30), "a neighbour is still opened by a click");
            openByID(*chorus);
            silence->removeFromParent();
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
        }

        beginTest("The open clip deleted under a pressed playhead line: the transport is let go with the editor");
        {
            auto* heldLine = findChild<PlayheadComponent>(*panel);
            transport.setPosition(7_tp);
            const float x = trackZoom.timeToX(7_tp);
            heldLine->mouseDown(mouseEventFor(*heldLine, {x, 60.0f}, {x, 60.0f}, left));
            expect(transport.isUserDragging(), "pressed, the line scrubs");
            undo.beginNewTransaction();
            chorus->removeFromParent();  // as Delete does, which a held button does not stop
            TestHelpers::flushMessageQueue();
            expect(findChild<ClipEditorPanel>(studio) == nullptr, "the editor goes with its clip");
            expect(! transport.isUserDragging(), "and its line's scrub ends");
            undo.undo();
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
        }
        beginTest("A MIDI clip opens to its notes and a PSG clip to its curves: the panel has the content for the open clip's type");
        {
            // Bridge, the track's MIDI clip from 3 to 5 s, gets notes. Two beats a second: C3 from 3 to 4 s and
            // G3 from 4 to 4.5 s
            auto* bridgeNotes = dynamic_cast<te::MidiClip*>(bridge.get());
            expect(bridgeNotes != nullptr && bridge->getEditTimeRange() == te::TimeRange(3_tp, 5_tp));
            if (bridgeNotes == nullptr)
                return;
            const auto addNote = [&](int key, double beat, double length) {
                return bridgeNotes->getSequence().addNote(key, te::BeatPosition::fromBeats(beat),
                                                          te::BeatDuration::fromBeats(length), 100, 0, nullptr)->state;
            };
            const auto c3 = addNote(48, 0.0, 2.0);
            addNote(55, 2.0, 1.0);
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
            expect(! savedView(view).hasProperty(IDs::viewY), "the PSG clips opened so far gave the edit no pitch scroll");

            // The velocity lane under a MIDI clip's notes has its height of the panel. The panel is as much
            // taller from here on, so the notes have the room, and the keys the places, that the tests of them
            // were written for
            const int heightBefore = view.clipEditorHeight.get();
            view.clipEditorHeight = heightBefore + VelocityLaneComponent::height;
            TestHelpers::flushMessageQueue();

            auto* notesPanel = doubleClick(*bridge);
            expect(notesPanel != nullptr && view.clipEditorClip.get() == bridge->itemID);
            if (notesPanel == nullptr)
                return;
            auto* noteEditor = findChild<NoteEditorComponent>(*notesPanel);
            expect(noteEditor != nullptr, "the notes");
            // The keys' scroll bar and the instruments stand beside the notes
            const int barWidth = studio.getLookAndFeel().getDefaultScrollbarWidth();
            const int notesWidth = 1000 - InstrumentsPanel::width - barWidth;
            expect(findDescendant<PsgParamEditorComponent>(*notesPanel) == nullptr && findDescendant<PsgParamEditorWrapper>(*notesPanel) == nullptr,
                   "and no curves, nor their list");
            if (noteEditor == nullptr)
                return;
            auto* notesRuler = findChild<RulerComponent>(*notesPanel);
            auto* notesLine = findChild<PlayheadComponent>(*notesPanel);
            auto* notesBar = findChild<TimeScrollBar>(*notesPanel);
            auto& notesZoom = notesPanel->getZoom();
            const int left0 = view.getTimelineLeft();
            expect(noteEditor->getBounds() == Rectangle<int>(0, notesRuler->getBottom(), notesWidth,
                                                             notesBar->getY() - notesRuler->getBottom() - VelocityLaneComponent::height),
                   "between the header and the velocity lane over the scroll bar, the left column with it: "
                       + noteEditor->getBounds().toString());
            expect(notesPanel->getIndexOfChildComponent(notesLine) == notesPanel->getNumChildComponents() - 1,
                   "under the playhead's line");
            const auto noteBounds = [&](NoteEditorComponent& in) {
                for (const auto& note : in.getTrackNotes()->getNotes())
                    if (note.state == c3)
                        return in.getNoteBounds(note);
                return Rectangle<float>();
            };
            expectWithinAbsoluteError(noteBounds(*noteEditor).getX(), (float) left0 + notesZoom.timeToX(3_tp), 0.01f,
                                      "a note is at its time on the editor's ruler: the keys take the left column");
            expectWithinAbsoluteError(noteBounds(*noteEditor).getRight(), (float) left0 + notesZoom.timeToX(4_tp), 0.01f);
            expectWithinAbsoluteError(notesZoom.timeToX(3_tp), (float) margin, 0.01f, "the double-click shows the clip whole");
            const double centred = MidiPitchAxis::centredOn(noteEditor->getHeight(), 48, 55).getBottomKey();
            expectWithinAbsoluteError(notesZoom.getViewY(), centred, 1.0e-9, "and its notes are in the middle of the keys");
            expectWithinAbsoluteError((double) savedView(view)[IDs::viewY], centred, 1.0e-9, "which the edit keeps");

            beginTest("Under a MIDI clip's notes the panel has the lane of their velocities, over the time scroll bar");
            {
                auto* velocityLane = findChild<VelocityLaneComponent>(*notesPanel);
                expect(velocityLane != nullptr);
                if (velocityLane == nullptr)
                    return;
                expect(velocityLane->getBounds()
                           == Rectangle<int>(0, noteEditor->getBottom(), notesWidth, VelocityLaneComponent::height),
                       "under the note editor, as wide, at its own height: " + velocityLane->getBounds().toString());
                expectEquals(velocityLane->getBottom(), notesBar->getY(), "down to the time scroll bar");
                expect(velocityLane->getLabelArea() == Rectangle<int>(0, 0, left0, VelocityLaneComponent::height),
                       "its left column is as wide as the keys' column");
                expectEquals(velocityLane->getBarsArea().getX(), notesRuler->getX(), "and its bars begin under the ruler");
                expect(notesLine->getBounds()
                           == notesRuler->getBounds().getUnion(noteEditor->getBounds()).getUnion(velocityLane->getBounds())
                                  .withLeft(left0),
                       "the playhead's line runs down the ruler, the notes and the lane: " + notesLine->getBounds().toString());
                expect(notesPanel->getIndexOfChildComponent(notesLine) > notesPanel->getIndexOfChildComponent(velocityLane),
                       "over the lane");

                // The lane's notes are the editor's own: each has its bar under its left edge, and what is
                // selected in the editor is selected here
                auto* trackNotes = noteEditor->getTrackNotes();
                const auto rowOf = [&](const ValueTree& state) {
                    for (const auto& note : trackNotes->getNotes())
                        if (note.state == state)
                            return note;
                    return TrackNotes::Note {};
                };
                const auto c3Bar = velocityLane->getBarBounds(rowOf(c3));
                expectEquals(c3Bar.getX(), std::round(noteBounds(*noteEditor).getX()), "C3's bar begins where C3 does");
                expectEquals(c3Bar.getY(), velocityLane->getBarTop(100), "as high as its velocity");
                const auto barColour = [&] {
                    const auto image = velocityLane->createComponentSnapshot(velocityLane->getLocalBounds(), true, 1.0f);
                    return image.getPixelAt(roundToInt(c3Bar.getX()), VelocityLaneComponent::height - 1);
                };
                expect(barColour() == Colors::Theme::light, "drawn: " + barColour().toString());
                trackNotes->selectOnly(c3);
                expect(barColour() == Colors::Theme::primary, "selected in the editor, its bar is the selected one");
                trackNotes->deselectAll();
                TestHelpers::flushMessageQueue();
            }

            beginTest("Over a MIDI clip's notes a wheel up or down scrolls the keys; sideways, Shift, Cmd and a pinch are time's");
            edit->resetChangedStatus();
            const Point<float> onNotes {(float) left0 + 300.0f, 40.0f}, onKeys {10.0f, 40.0f};
            const auto turn = [&](Component& over, Point<float> point, float deltaX, float deltaY, ModifierKeys mods = {}) {
                over.mouseWheelMove(mouseEventFor(over, point, point, mods), wheel(deltaX, deltaY));
            };
            const auto fitBridge = [&] { notesPanel->fitClip(); };
            const double fittedStart = notesZoom.getStart().inSeconds(), fittedScale = notesZoom.getTimePerPixel().inSeconds();
            const auto timeStays = [&] {
                return std::abs(notesZoom.getStart().inSeconds() - fittedStart) < 1.0e-9
                    && std::abs(notesZoom.getTimePerPixel().inSeconds() - fittedScale) < 1.0e-12;
            };
            turn(*noteEditor, onNotes, 0.0f, 0.12f);
            expectWithinAbsoluteError(notesZoom.getViewY(), centred + 2.0, 1.0e-6, "up: two lanes towards the higher keys");
            expect(timeStays(), "and time stays");
            turn(*noteEditor, onKeys, 0.0f, -0.06f);
            expectWithinAbsoluteError(notesZoom.getViewY(), centred + 1.0, 1.0e-6, "over the keys too");
            const auto onLine = notesLine->getLocalPoint(noteEditor, onNotes);
            turn(*notesLine, onLine, 0.0f, -0.06f);
            expectWithinAbsoluteError(notesZoom.getViewY(), centred, 1.0e-6, "and over the playhead's line, where it crosses the notes");
            expect(timeStays());
            expect(timelineStays());

            turn(*noteEditor, onNotes, -0.5f, 0.0f);
            expectGreaterThan(notesZoom.getStart().inSeconds(), fittedStart, "sideways scrolls time");
            fitBridge();
            turn(*noteEditor, onNotes, 0.0f, -0.5f, ModifierKeys::shiftModifier);
            expectGreaterThan(notesZoom.getStart().inSeconds(), fittedStart, "and so does Shift");
            fitBridge();
            const auto under = notesZoom.xToTime(300).inSeconds();
            turn(*noteEditor, onNotes, 0.0f, 0.1f, cmd);
            expectLessThan(notesZoom.getTimePerPixel().inSeconds(), fittedScale, "with Cmd it zooms in");
            expectWithinAbsoluteError(notesZoom.xToTime(300).inSeconds(), under, 1.0e-6, "around the pointer");
            fitBridge();
            noteEditor->mouseMagnify(mouseEventFor(*noteEditor, onNotes, onNotes), 2.0f);
            expectWithinAbsoluteError(notesZoom.getTimePerPixel().inSeconds(), fittedScale / 2.0, 1.0e-12, "a pinch zooms");
            expectWithinAbsoluteError(notesZoom.xToTime(300).inSeconds(), under, 1.0e-6);
            fitBridge();
            expectWithinAbsoluteError(notesZoom.getViewY(), centred, 1.0e-6, "none of them scrolls the keys");

            // Over the keys, what is time's moves nothing: there is no time under the pointer there
            turn(*noteEditor, onKeys, -0.5f, 0.0f);
            turn(*noteEditor, onKeys, 0.0f, 0.1f, cmd);
            noteEditor->mouseMagnify(mouseEventFor(*noteEditor, onKeys, onKeys), 2.0f);
            expect(timeStays(), "over the keys they move nothing");
            expectWithinAbsoluteError(notesZoom.getViewY(), centred, 1.0e-6);
            expect(timelineStays());

            beginTest("Beside the notes a scroll bar shows which keys are in view, and scrolls them");
            {
                auto* keyBar = findChild<KeyScrollBar>(*notesPanel);
                expect(keyBar != nullptr);
                if (keyBar == nullptr)
                    return;
                expect(keyBar->getBounds() == Rectangle<int>(notesWidth, noteEditor->getY(), barWidth, noteEditor->getHeight()),
                       "at their right edge, as tall: " + keyBar->getBounds().toString());
                expect(notesRuler->getRight() == notesWidth && notesBar->getRight() == notesWidth
                           && notesZoom.getViewWidthPx() == notesWidth - left0,
                       "the time axis ends where it starts");

                const auto showsTheKeys = [&](const String& when) {
                    const auto keys = noteEditor->getPitchAxis().getKeyRange();
                    expectWithinAbsoluteError(keyBar->getCurrentRangeStart(), 128.0 - keys.getEnd(), 1.0e-6, when);
                    expectWithinAbsoluteError(keyBar->getCurrentRangeSize(), keys.getLength(), 1.0e-6, when);
                };
                expectEquals(keyBar->getMinimumRangeLimit(), 0.0);
                expectEquals(keyBar->getMaximumRangeLimit(), 128.0);
                showsTheKeys("all the keys are on it, the highest on top");
                turn(*noteEditor, onNotes, 0.0f, 0.12f);
                showsTheKeys("it follows a wheel over the notes");
                turn(*keyBar, {4.0f, 40.0f}, 0.0f, -0.12f);
                expectWithinAbsoluteError(notesZoom.getViewY(), centred, 1.0e-6, "a wheel over it is one over the keys");
                showsTheKeys("and moves it");

                keyBar->setCurrentRangeStart(keyBar->getCurrentRangeStart() - 5.0, sendNotificationSync);
                expectWithinAbsoluteError(notesZoom.getViewY(), centred + 5.0, 1.0e-6, "moved up, it shows higher keys");
                keyBar->setCurrentRangeStart(0.0, sendNotificationSync);
                expectWithinAbsoluteError(noteEditor->getPitchAxis().getKeyRange().getEnd(), 128.0, 1.0e-6, "the highest at its top");
                keyBar->setCurrentRangeStart(128.0, sendNotificationSync);
                expectWithinAbsoluteError(notesZoom.getViewY(), 0.0, 1.0e-6, "and the lowest at its bottom");
                expect(timeStays() && timelineStays(), "time stays");

                noteEditor->scrollKeysTo(centred);
                const int height = view.clipEditorHeight.get();
                view.clipEditorHeight = height - 24;
                TestHelpers::flushMessageQueue();
                showsTheKeys("in a lower panel, two keys fewer");
                view.clipEditorHeight = height;
                TestHelpers::flushMessageQueue();
                showsTheKeys("and in one as tall as before");
                expectWithinAbsoluteError(notesZoom.getViewY(), centred, 1.0e-6);
            }

            beginTest("The pitch scroll is saved with the edit, is no edit to undo, and comes back with the editor");
            turn(*noteEditor, onNotes, 0.0f, 0.18f);
            const double scrolled = notesZoom.getViewY();
            expectWithinAbsoluteError(scrolled, centred + 3.0, 1.0e-6);
            expectWithinAbsoluteError((double) savedView(view)[IDs::viewY], scrolled, 1.0e-9, "kept under CLIPEDITORZOOM");
            expect(! undo.canUndo());
            TestHelpers::flushMessageQueue();
            expect(! edit->hasChangedSinceSaved(), "nor a change to save by itself");
            close();
            expectWithinAbsoluteError((double) savedView(view)[IDs::viewY], scrolled, 1.0e-9, "closed, it stays in the edit");
            notesPanel = openByID(*bridge);
            expect(notesPanel != nullptr);
            if (notesPanel == nullptr)
                return;
            noteEditor = findChild<NoteEditorComponent>(*notesPanel);
            expect(noteEditor != nullptr);
            if (noteEditor == nullptr)
                return;
            expectWithinAbsoluteError(noteEditor->getPitchAxis().getBottomKey(), scrolled, 1.0e-9,
                                      "open again, the keys are where they were");
            {
                auto reopened = te::Edit::createEdit({engine, ValueTree::fromXml(edit->state.toXmlString()),
                                                      te::ProjectItemID::createNewID(te::ProjectID(0))});
                prepareOpenedEdit(*reopened);
                EditViewState reopenedView(*reopened, selection);
                EditComponent reopenedStudio(*reopened, reopenedView, {});
                reopenedStudio.setSize(1000, 800);
                TestHelpers::flushMessageQueue();
                auto* reopenedPanel = findChild<ClipEditorPanel>(reopenedStudio);
                auto* reopenedNotes = reopenedPanel != nullptr ? findChild<NoteEditorComponent>(*reopenedPanel) : nullptr;
                expect(reopenedNotes != nullptr, "the project opens with the MIDI clip it was saved with, and its notes");
                if (reopenedNotes != nullptr)
                    expectWithinAbsoluteError(reopenedNotes->getPitchAxis().getBottomKey(), scrolled, 1.0e-9,
                                              "at the pitch scroll it was saved with");
                expect(! reopened->getUndoManager().canUndo());
            }

            beginTest("The note editor takes the keyboard focus when it is pressed, and nothing else of the panel does");
            {
                expect(noteEditor->getWantsKeyboardFocus() && noteEditor->getMouseClickGrabsKeyboardFocus());
                expect(! notesPanel->getWantsKeyboardFocus());
                for (auto* c : notesPanel->getChildren())
                    expect(c == noteEditor || ! c->getWantsKeyboardFocus(), "wants the focus: " + String(typeid(*c).name()));
                for (auto* c : KeyboardFocusTraverser().getAllComponents(&studio))
                    expect(c == noteEditor || (c != notesPanel && ! notesPanel->isParentOf(c)),
                           "in the focus order: " + String(typeid(*c).name()));
                // The keys of the app's commands are not used there: they go on to the window
                for (const int code : {KeyPress::spaceKey, KeyPress::deleteKey, KeyPress::backspaceKey, KeyPress::leftKey,
                                       KeyPress::rightKey, KeyPress::upKey, KeyPress::downKey, KeyPress::escapeKey})
                    expect(! noteEditor->keyPressed(KeyPress(code)), "takes the key " + String(code));
                expect(! noteEditor->keyPressed(KeyPress('z', ModifierKeys::commandModifier, 0)));
            }

            beginTest("A press under the playhead's line is the note editor's, on a note and on a lane; the line is grabbed in the ruler");
            {
                // The playhead in the middle of C3, which sounds from 3 to 4 s
                const auto middle = te::TimePosition::fromSeconds(3.5);
                transport.setPosition(middle);
                auto* crossing = findChild<PlayheadComponent>(*notesPanel);
                auto* above = findChild<RulerComponent>(*notesPanel);
                auto* trackNotes = noteEditor->getTrackNotes();
                const auto onNote = noteBounds(*noteEditor).getCentre().roundToInt();
                const auto onLane = onNote.translated(0, 2 * MidiPitchAxis::defaultKeyHeight);  // two keys lower, where no note is
                expect(std::abs(onNote.x - (left0 + roundToInt(notesPanel->getZoom().timeToX(middle)))) <= 1,
                       "the line crosses the note");
                expect(noteEditor->getLocalBounds().contains(onNote) && noteEditor->getLocalBounds().contains(onLane));
                const auto inPanel = [&](Point<int> inEditor) { return notesPanel->getLocalPoint(noteEditor, inEditor); };
                expect(notesPanel->getComponentAt(inPanel(onNote)) == noteEditor, "the note takes a press on the line");
                expect(notesPanel->getComponentAt(inPanel(onNote.translated(-3, 0))) == noteEditor
                           && notesPanel->getComponentAt(inPanel(onNote.translated(3, 0))) == noteEditor,
                       "as far as the line is grabbed");
                expect(notesPanel->getComponentAt(inPanel(onLane)) == noteEditor, "and so does an empty lane");
                expect(notesPanel->getComponentAt(inPanel({onNote.x, 0})) == noteEditor
                           && notesPanel->getComponentAt(inPanel({onNote.x, noteEditor->getHeight() - 1})) == noteEditor,
                       "from the editor's top edge to its bottom one");
                expect(notesPanel->getComponentAt(Point<int>(inPanel(onNote).x, above->getY() + 2)) == crossing,
                       "in the ruler, over its loop strip, the line is grabbed");

                // A press and its release, given to what the panel has at the point
                const auto pressThroughPanel = [&](Point<int> inEditor, int clicks) {
                    auto* target = notesPanel->getComponentAt(inPanel(inEditor));
                    const auto point = target->getLocalPoint(noteEditor, inEditor).toFloat();
                    target->mouseDown(mouseEventFor(*target, point, point, left, clicks));
                    target->mouseUp(mouseEventFor(*target, point, point, left, clicks));
                    if (clicks > 1)
                        target->mouseDoubleClick(mouseEventFor(*target, point, point, left, clicks));
                    return target;
                };
                pressThroughPanel(onNote, 1);
                pressThroughPanel(onNote, 2);
                expectEquals((int) trackNotes->getNotes().size(), 1, "a double-click on a note under the line deletes it");
                expectEquals(undo.getUndoDescription(), String("Delete Notes"));
                expect(notesPanel->getComponentAt(inPanel(onNote)) == noteEditor, "where it was, the lane has the next press");
                expect(undo.undo());
                TestHelpers::flushMessageQueue();
                expectEquals((int) trackNotes->getNotes().size(), 2);
                undo.clearUndoHistory();

                transport.play(false);
                expect(transport.isPlaying());
                pressThroughPanel(onNote, 1);
                expect(transport.isPlaying() && ! transport.isUserDragging(), "the tune plays on: nothing grabbed the line");
                expect(trackNotes->getSelectedNotes() == std::vector<ValueTree> {c3}, "and the note is selected");
                pressThroughPanel(onLane, 1);
                expect(transport.isPlaying() && ! transport.isUserDragging(), "nor does a press on the lane beside the note");
                expect(trackNotes->getSelectedNotes().empty(), "which is a click on a lane: no note is selected");
                // A press on the line in the ruler stops the tune, to scrub
                const auto onRuler = crossing->getLocalPoint(notesPanel, Point<int>(inPanel(onNote).x, above->getY() + 2)).toFloat();
                crossing->mouseDown(mouseEventFor(*crossing, onRuler, onRuler, left));
                expect(! transport.isPlaying() && transport.isUserDragging(), "the line in the ruler is grabbed");
                crossing->mouseUp(mouseEventFor(*crossing, onRuler, onRuler, left));
                expect(! transport.isUserDragging());
            }

            beginTest("A double-click on an empty lane adds a note where its first click put the playhead's line");
            {
                auto* crossing = findChild<PlayheadComponent>(*notesPanel);
                auto* trackNotes = noteEditor->getTrackNotes();
                // Two keys under C3, 3.5 s in
                const auto onLane = noteBounds(*noteEditor).getCentre().roundToInt().translated(0, 2 * MidiPitchAxis::defaultKeyHeight);
                const auto inPanel = [&](Point<int> inEditor) { return notesPanel->getLocalPoint(noteEditor, inEditor); };
                const auto pressThroughPanel = [&](Point<int> inEditor, int clicks) {
                    auto* target = notesPanel->getComponentAt(inPanel(inEditor));
                    const auto point = target->getLocalPoint(noteEditor, inEditor).toFloat();
                    target->mouseDown(mouseEventFor(*target, point, point, left, clicks));
                    target->mouseUp(mouseEventFor(*target, point, point, left, clicks));
                    if (clicks > 1)
                        target->mouseDoubleClick(mouseEventFor(*target, point, point, left, clicks));
                    return target;
                };
                transport.setPosition(3_tp);
                expect(pressThroughPanel(onLane, 1) == noteEditor, "the first click is the lane's");
                expectWithinAbsoluteError(transport.getPosition().inSeconds(), 3.5, 0.05, "and moves the playhead there");
                expect(crossing->getBoundsInParent().contains(inPanel(onLane)), "its line is under the pointer now");
                transport.play(false);
                expect(pressThroughPanel(onLane, 2) == noteEditor, "and the second is the lane's too");
                expect(transport.isPlaying() && ! transport.isUserDragging(), "nothing stops the tune to scrub it");
                expectEquals((int) trackNotes->getNotes().size(), 3, "and the lane gets the note");
                expectEquals(undo.getUndoDescription(), String("Add Note"));
                const auto selected = trackNotes->getSelectedNotes();
                expectEquals((int) selected.size(), 1, "selected alone");
                for (const auto& note : trackNotes->getNotes())
                    if (! selected.empty() && note.state == selected[0]) {
                        expectEquals(note.key, 46, "on the key of the lane");
                        expect(note.clip.get() == bridgeNotes);
                        expect(note.time.getStart().inSeconds() <= 3.5 + 0.02 && note.time.getEnd().inSeconds() > 3.5 - 0.02,
                               "under the pointer");
                    }
                transport.stop(false, false);
                expect(undo.undo());
                TestHelpers::flushMessageQueue();
                expectEquals((int) trackNotes->getNotes().size(), 2);
                expect(! undo.canUndo(), "one step");

                // In the ruler the line is grabbed by the second press of a double-click as by the first: no
                // lane is under it there, and nothing is added
                transport.setPosition(te::TimePosition::fromSeconds(3.5));
                const auto* above = findChild<RulerComponent>(*notesPanel);
                const Point<float> onRuler = crossing->getLocalPoint(notesPanel, Point<int>(inPanel(onLane).x, above->getY() + 2)).toFloat();
                expect(crossing->hitTest(roundToInt(onRuler.x), roundToInt(onRuler.y)));
                transport.play(false);
                crossing->mouseDown(mouseEventFor(*crossing, onRuler, onRuler, left, 2));
                expect(! transport.isPlaying() && transport.isUserDragging(), "it stops the tune, to scrub");
                crossing->mouseUp(mouseEventFor(*crossing, onRuler, onRuler, left, 2));
                crossing->mouseDoubleClick(mouseEventFor(*crossing, onRuler, onRuler, left, 2));
                expect(! transport.isUserDragging());
                expectEquals((int) trackNotes->getNotes().size(), 2);
                expect(! undo.canUndo(), "nothing is written");
                transport.setPosition(te::TimePosition::fromSeconds(3.5));
                undo.clearUndoHistory();
            }

            beginTest("A click on a note of another MIDI clip of the track makes that clip the open one, and the notes stay selected");
            {
                // Outro follows Bridge, from 5 to 6 s, with F3 over its first half second: its first pixels show
                // in the margin right of the fitted clip
                te::MidiClip::Ptr outro = track->insertMIDIClip("Outro", {5_tp, 1_td}, nullptr);
                const auto f3 = outro->getSequence().addNote(53, {}, te::BeatDuration::fromBeats(1.0), 100, 0, nullptr)->state;
                TestHelpers::flushMessageQueue();
                undo.clearUndoHistory();
                auto* trackNotes = noteEditor->getTrackNotes();
                const auto boundsOf = [&](const ValueTree& state) {
                    for (const auto& note : trackNotes->getNotes())
                        if (note.state == state)
                            return noteEditor->getNoteBounds(note).getIntersection(noteEditor->getLocalBounds().toFloat());
                    return Rectangle<float>();
                };
                const auto clickOn = [&](const ValueTree& state) {
                    const auto point = boundsOf(state).getCentre();
                    noteEditor->mouseDown(mouseEventFor(*noteEditor, point, point, left));
                    noteEditor->mouseUp(mouseEventFor(*noteEditor, point, point, left));
                };
                const auto colourOf = [&](const ValueTree& state) {
                    const auto point = boundsOf(state).getCentre().roundToInt();
                    return noteEditor->createComponentSnapshot(noteEditor->getLocalBounds(), true, 1.0f).getPixelAt(point.x, point.y);
                };
                const auto headerOf = [&] {
                    return notesPanel->createComponentSnapshot({0, 0, left0, ClipEditorPanel::headerHeight}, true, 1.0f);
                };
                const auto sameImage = [](const Image& a, const Image& b) {
                    for (int y = 0; y < a.getHeight(); ++y)
                        for (int x = 0; x < a.getWidth(); ++x)
                            if (a.getPixelAt(x, y) != b.getPixelAt(x, y))
                                return false;
                    return true;
                };
                expect(boundsOf(f3).getWidth() >= 8.0f && boundsOf(f3).getHeight() >= 8.0f, "F3 shows: " + boundsOf(f3).toString());
                selection.selectOnly(*bridge);  // as a clip that was opened is
                const auto start = notesPanel->getZoom().getStart();
                const auto scale = notesPanel->getZoom().getTimePerPixel();
                const auto bridgeHeader = headerOf();

                clickOn(f3);
                expect(view.clipEditorClip.get() == outro->itemID, "Outro is the open clip");
                expect(trackNotes->getSelectedNotes() == std::vector<ValueTree> {f3}, "its note is the selected one");
                expect(selection.getNumObjectsSelected() == 1 && ! selection.isSelected(outro.get())
                           && ! selection.isSelected(bridge.get()),
                       "and no clip: the selection holds notes");
                expect(colourOf(f3) != Colors::Theme::primary, "the panel has not heard of it yet");
                TestHelpers::flushMessageQueue();
                expect(findChild<ClipEditorPanel>(studio) == notesPanel && findChild<NoteEditorComponent>(*notesPanel) == noteEditor,
                       "in the same panel, on the same notes");
                expect(noteEditor->getTrackNotes() == trackNotes && trackNotes->getSelectedNotes() == std::vector<ValueTree> {f3},
                       "which are selected still");
                expect(! sameImage(bridgeHeader, headerOf()), "the header has Outro's name");
                expect(colourOf(f3) == Colors::Theme::primary, "and its notes are the lit ones");
                expect(notesPanel->getZoom().getStart() == start && notesPanel->getZoom().getTimePerPixel() == scale,
                       "the view stays");

                clickOn(c3);
                TestHelpers::flushMessageQueue();
                expect(view.clipEditorClip.get() == bridge->itemID && findChild<ClipEditorPanel>(studio) == notesPanel,
                       "and back by a click on a note of Bridge");
                expect(sameImage(bridgeHeader, headerOf()), "which is named again");
                expect(trackNotes->getSelectedNotes() == std::vector<ValueTree> {c3} && ! selection.isSelected(bridge.get()));

                // A press on a selected note of the other clip changes no selection by itself: the clip is shown,
                // and not selected in the notes' place
                const auto onF3 = boundsOf(f3).getCentre();
                noteEditor->mouseDown(mouseEventFor(*noteEditor, onF3, onF3, cmd.withFlags(ModifierKeys::leftButtonModifier)));
                noteEditor->mouseUp(mouseEventFor(*noteEditor, onF3, onF3, cmd.withFlags(ModifierKeys::leftButtonModifier)));
                TestHelpers::flushMessageQueue();
                expect(view.clipEditorClip.get() == outro->itemID);
                const auto onC3 = boundsOf(c3).getCentre();
                noteEditor->mouseDown(mouseEventFor(*noteEditor, onC3, onC3, left));
                expect(view.clipEditorClip.get() == bridge->itemID, "pressed, a selected note of Bridge makes Bridge the open clip");
                expect(trackNotes->getSelectedNotes() == std::vector<ValueTree> {c3, f3} && ! selection.isSelected(bridge.get()),
                       "and both notes are selected still");
                noteEditor->mouseUp(mouseEventFor(*noteEditor, onC3, onC3, left));
                TestHelpers::flushMessageQueue();
                expect(trackNotes->getSelectedNotes() == std::vector<ValueTree> {c3} && selection.getNumObjectsSelected() == 1);
                expect(! undo.canUndo(), "none of it is an edit to undo");
                trackNotes->deselectAll();
                outro->removeFromParent();
                outro = nullptr;
                TestHelpers::flushMessageQueue();
                undo.clearUndoHistory();
            }

            beginTest("The panel swaps its content when a clip of the other type is opened, and keeps its view");
            const auto start = notesPanel->getZoom().getStart();
            const auto scale = notesPanel->getZoom().getTimePerPixel();
            expect(openByID(*chorus) == notesPanel, "a PSG clip, in the same panel");
            auto* swapped = findDescendant<PsgParamEditorComponent>(*notesPanel);
            expect(swapped != nullptr && swapped->hasClip(), "which shows the clip's curves");
            expect(findChild<NoteEditorComponent>(*notesPanel) == nullptr && findChild<KeyScrollBar>(*notesPanel) == nullptr,
                   "and no notes, nor the keys' scroll bar");
            expect(findDescendant<ListBox>(*notesPanel) != nullptr, "the parameters' list is back in the left column");
            if (swapped != nullptr) {
                expectEquals(notesPanel->getLocalArea(swapped, swapped->getLocalBounds()).getX(), view.getTimelineLeft(),
                             "the curves start at the timeline's left edge");
                expect(swapped->getHeight() > 0 && swapped->getWidth() == 1000 - view.getTimelineLeft());
            }
            expect(notesPanel->getIndexOfChildComponent(findChild<PlayheadComponent>(*notesPanel))
                       == notesPanel->getNumChildComponents() - 1,
                   "the playhead's line is over the new content");
            if (swapped != nullptr) {
                // Where C3 was under the line: the curves have no note to leave a press to
                transport.setPosition(te::TimePosition::fromSeconds(3.5));
                const int lineX = left0 + roundToInt(notesPanel->getZoom().timeToX(transport.getPosition()));
                for (int y = swapped->getY() + 4; y < swapped->getBottom(); y += 12)
                    expect(notesPanel->getComponentAt(Point<int>(lineX, notesPanel->getLocalPoint(swapped->getParentComponent(), Point<int>(0, y)).y))
                               == findChild<PlayheadComponent>(*notesPanel),
                           "over a PSG clip's curves the line is grabbed at every height");
                // And every press on it scrubs again, the second of a double-click too: no lane is under it
                auto* crossing = findChild<PlayheadComponent>(*notesPanel);
                const Point<float> onItsLine {(float) (lineX - crossing->getX()), (float) crossing->getHeight() / 2.0f};
                transport.play(false);
                crossing->mouseDown(mouseEventFor(*crossing, onItsLine, onItsLine, left, 2));
                expect(! transport.isPlaying() && transport.isUserDragging(), "the second press of two scrubs");
                crossing->mouseUp(mouseEventFor(*crossing, onItsLine, onItsLine, left, 2));
                crossing->mouseDoubleClick(mouseEventFor(*crossing, onItsLine, onItsLine, left, 2));
                expect(! transport.isUserDragging() && ! undo.canUndo());
                transport.setPosition(te::TimePosition::fromSeconds(3.5));
            }
            expect(openByID(*bridge) == notesPanel);
            noteEditor = findChild<NoteEditorComponent>(*notesPanel);
            expect(noteEditor != nullptr && findDescendant<PsgParamEditorComponent>(*notesPanel) == nullptr, "and back");
            if (noteEditor == nullptr)
                return;
            expect(noteEditor->getHeight() > 0 && noteEditor->getWidth() == notesWidth, "the new content has its place at once");
            expectWithinAbsoluteError(noteEditor->getPitchAxis().getBottomKey(), scrolled, 1.0e-9, "at the same keys");
            expect(notesPanel->getZoom().getStart() == start && notesPanel->getZoom().getTimePerPixel() == scale,
                   "and the same time");

            beginTest("The keys' column keeps to the timeline's left edge");
            {
                const auto wereKeys = getNoteKeys(engine);
                setNoteKeys(engine, wereKeys == NoteKeys::hidden ? NoteKeys::piano : NoteKeys::hidden);
                TestHelpers::flushMessageQueue();
                const int newLeft = view.getTimelineLeft();
                expect(newLeft != left0);
                expectWithinAbsoluteError(noteBounds(*noteEditor).getX(), (float) newLeft + notesPanel->getZoom().timeToX(3_tp), 0.01f,
                                          "the notes start where the ruler does");
                setNoteKeys(engine, wereKeys);
                TestHelpers::flushMessageQueue();
            }

            beginTest("The velocity lane's left column is as wide as the keys' column, wherever the timeline's left edge is");
            {
                auto* velocityLane = findChild<VelocityLaneComponent>(*notesPanel);
                expect(velocityLane != nullptr);
                if (velocityLane == nullptr)
                    return;
                const auto c3Row = [&] {
                    for (const auto& note : noteEditor->getTrackNotes()->getNotes())
                        if (note.state == c3)
                            return note;
                    return TrackNotes::Note {};
                };
                const auto wereKeys = getNoteKeys(engine);
                setNoteKeys(engine, wereKeys == NoteKeys::hidden ? NoteKeys::piano : NoteKeys::hidden);
                TestHelpers::flushMessageQueue();
                const int newLeft = view.getTimelineLeft();
                expect(newLeft != left0);
                expectEquals(velocityLane->getLabelArea().getWidth(), newLeft, "as the timeline's left edge moves");
                expectEquals(velocityLane->getBarsArea().getX(), findChild<RulerComponent>(*notesPanel)->getX());
                expectEquals(velocityLane->getBarBounds(c3Row()).getX(), std::round(noteBounds(*noteEditor).getX()),
                             "a bar stays under its note");
                setNoteKeys(engine, wereKeys);
                TestHelpers::flushMessageQueue();
                expectEquals(velocityLane->getLabelArea().getWidth(), left0);
            }

            beginTest("The playhead's line leaves every press in the velocity lane to the lane: one on a bar under the line selects its note");
            {
                auto* velocityLane = findChild<VelocityLaneComponent>(*notesPanel);
                auto* crossing = findChild<PlayheadComponent>(*notesPanel);
                auto* barUnder = findChild<TimeScrollBar>(*notesPanel);
                auto* trackNotes = noteEditor->getTrackNotes();
                expect(velocityLane != nullptr);
                if (velocityLane == nullptr)
                    return;
                // The playhead in the middle of C3, and on C3's bar a second earlier
                for (const double seconds : {3.5, 3.0}) {
                    transport.setPosition(te::TimePosition::fromSeconds(seconds));
                    const int lineX = left0 + roundToInt(notesPanel->getZoom().timeToX(transport.getPosition()));
                    expect(crossing->getBounds().contains(lineX, velocityLane->getBottom() - 1), "the line runs down the lane");
                    for (int y = velocityLane->getY(); y < velocityLane->getBottom(); y += 5)
                        for (const int x : {lineX - 3, lineX, lineX + 3})
                            expect(notesPanel->getComponentAt(x, y) == velocityLane,
                                   "the lane has the press, as far as the line is grabbed: " + String(x) + ", " + String(y));
                    expect(notesPanel->getComponentAt(lineX, barUnder->getY() + 2) != crossing, "the line ends over the scroll bar");
                }
                trackNotes->deselectAll();
                TestHelpers::flushMessageQueue();
                undo.clearUndoHistory();
                transport.play(false);
                // The line on C3's bar: a click there, and a second soon after it
                const int lineX = left0 + roundToInt(notesPanel->getZoom().timeToX(te::TimePosition::fromSeconds(3.0)));
                for (const int clicks : {1, 2}) {
                    auto* target = notesPanel->getComponentAt(lineX, velocityLane->getY() + 20);
                    const auto point = target->getLocalPoint(notesPanel, Point<int>(lineX, velocityLane->getY() + 20)).toFloat();
                    target->mouseDown(mouseEventFor(*target, point, point, left, clicks));
                    expect(trackNotes->getSelectedNotes() == std::vector<ValueTree> {c3}, "the press is the bar's: its note is selected");
                    target->mouseUp(mouseEventFor(*target, point, point, left, clicks));
                    if (clicks > 1)
                        target->mouseDoubleClick(mouseEventFor(*target, point, point, left, clicks));
                }
                expect(transport.isPlaying() && ! transport.isUserDragging(), "the tune plays on: nothing grabbed the line");
                TestHelpers::flushMessageQueue();
                expect(trackNotes->getSelectedNotes() == std::vector<ValueTree> {c3});
                expectEquals((int) trackNotes->getNotes().size(), 2, "the second click of two deletes no note, and adds none");
                expect(! undo.canUndo(), "nothing is written");

                // A drag from the line on the bar is the bar's too: 10 px down the lane are 26 units of velocity
                auto* target = notesPanel->getComponentAt(lineX, velocityLane->getY() + 20);
                const auto from = target->getLocalPoint(notesPanel, Point<int>(lineX, velocityLane->getY() + 20)).toFloat();
                const auto to = from.translated(0.0f, 10.0f);
                target->mouseDown(mouseEventFor(*target, from, from, left));
                target->mouseDrag(mouseEventFor(*target, to, from, left));
                expect(! transport.isUserDragging() && ! undo.canUndo(), "dragged, the line is not scrubbed and nothing is written");
                target->mouseUp(mouseEventFor(*target, to, from, left));
                expect(transport.isPlaying(), "the tune plays on");
                transport.stop(false, false);
                TestHelpers::flushMessageQueue();
                expectEquals(bridgeNotes->getSequence().getNoteFor(c3)->getVelocity(), 74, "let go, the note is 26 units quieter");
                expectEquals(undo.getUndoDescription(), String("Change Velocity"));
                expect(undo.undo() && ! undo.canUndo(), "one undo step");
                expectEquals(bridgeNotes->getSequence().getNoteFor(c3)->getVelocity(), 100);
                trackNotes->deselectAll();
                TestHelpers::flushMessageQueue();
                // The playhead goes back off C3's bar. With no audio device the engine's own playhead stays
                // where the playback graph was last built, which the note write above did at 3 s, and the
                // transport's timer takes the transport back there. Built again, the graph is at 3.5 s too
                transport.setPosition(te::TimePosition::fromSeconds(3.5));
                transport.ensureContextAllocated(true);
            }

            beginTest("Esc, which the note editor leaves to the panel, gives up a press that is down on a bar of the velocity lane");
            {
                auto* velocityLane = findChild<VelocityLaneComponent>(*notesPanel);
                auto* trackNotes = noteEditor->getTrackNotes();
                expect(velocityLane != nullptr);
                if (velocityLane == nullptr)
                    return;
                const KeyPress esc {KeyPress::escapeKey};
                // On C3's bar, at 3 s, with both of the clip's notes selected
                const auto onBar = Point<float>((float) left0 + notesPanel->getZoom().timeToX(3_tp) + 2.0f, 20.0f);
                const auto taken = velocityLane->barAt(onBar);
                expect(taken.has_value() && taken->state == c3);
                if (! taken)
                    return;
                for (const auto& note : trackNotes->getNotes())
                    if (! note.selected)
                        trackNotes->toggle(note.state);
                const auto both = trackNotes->getSelectedNotes();
                expectEquals((int) both.size(), 2);
                TestHelpers::flushMessageQueue();
                undo.clearUndoHistory();

                expect(! notesPanel->keyPressed(esc), "with no button down the key goes on, to the app's commands");
                velocityLane->mouseDown(mouseEventFor(*velocityLane, onBar, onBar, left));
                expect(! noteEditor->keyPressed(esc), "the note editor, which has the keys, does not take it: no button is down there");
                expect(! notesPanel->keyPressed(KeyPress(KeyPress::deleteKey)) && ! notesPanel->keyPressed(KeyPress(KeyPress::spaceKey)),
                       "the panel takes no other key");
                expect(notesPanel->keyPressed(esc), "the panel gives it to the lane, which takes it");
                velocityLane->mouseUp(mouseEventFor(*velocityLane, onBar, onBar, left));
                expect(trackNotes->getSelectedNotes() == both, "the press given up, its release is no click: both stay selected");
                expect(! notesPanel->keyPressed(esc), "and a second Esc goes on");

                // A bar dragged, and given up
                const auto dragged = onBar.translated(0.0f, 10.0f);
                velocityLane->mouseDown(mouseEventFor(*velocityLane, onBar, onBar, left));
                velocityLane->mouseDrag(mouseEventFor(*velocityLane, dragged, onBar, left));
                expectEquals(velocityLane->getLabelText(), String("74"), "dragged 10 px down: the lane reads C3 26 units quieter");
                expect(notesPanel->keyPressed(esc), "Esc with a bar dragged is the lane's");
                expectEquals(velocityLane->getLabelText(), String("Velocity"));
                velocityLane->mouseUp(mouseEventFor(*velocityLane, dragged, onBar, left));
                for (const auto& note : trackNotes->getNotes())
                    expectEquals(note.velocity, 100, "the drag it gave up changes no velocity");
                expect(trackNotes->getSelectedNotes() == both && ! undo.canUndo());
                velocityLane->mouseDown(mouseEventFor(*velocityLane, onBar, onBar, left));
                velocityLane->mouseUp(mouseEventFor(*velocityLane, onBar, onBar, left));
                expect(trackNotes->getSelectedNotes() == std::vector<ValueTree> {taken->state}, "a click that is not given up selects the note alone");
                expect(! undo.canUndo());
                trackNotes->deselectAll();
                TestHelpers::flushMessageQueue();
            }

            beginTest("A click on a bar of the velocity lane is heard through the note editor: one note at a time for the two");
            {
                auto* velocityLane = findChild<VelocityLaneComponent>(*notesPanel);
                auto* trackNotes = noteEditor->getTrackNotes();
                auto* bridgeTrack = dynamic_cast<te::AudioTrack*>(bridge->getTrack());
                expect(velocityLane != nullptr && bridgeTrack != nullptr);
                if (velocityLane == nullptr || bridgeTrack == nullptr)
                    return;
                const auto onBar = Point<float>((float) left0 + notesPanel->getZoom().timeToX(3_tp) + 2.0f, 20.0f);
                const auto onNote = noteBounds(*noteEditor).getCentre();
                // The note that the clicks on its bar above let be heard is ended first, as a press in the note
                // editor ends what is heard when it ends
                noteEditor->mouseDown(mouseEventFor(*noteEditor, onNote, onNote, left));
                expect(noteEditor->keyPressed(KeyPress(KeyPress::escapeKey)));
                noteEditor->mouseUp(mouseEventFor(*noteEditor, onNote, onNote, left));
                trackNotes->deselectAll();

                TestHelpers::LiveNotes live(*bridgeTrack);
                velocityLane->mouseDown(mouseEventFor(*velocityLane, onBar, onBar, left));
                expect(live.take().isEmpty(), "nothing is heard while the button is down on a bar");
                velocityLane->mouseUp(mouseEventFor(*velocityLane, onBar, onBar, left));
                expectEquals(live.take(), String("on 48 ch1 v100"), "let go, its note is heard: through the note editor, on the clip's track");
                // A press on the note takes over the one that is heard, which is on its key, and ends it when
                // the press ends
                noteEditor->mouseDown(mouseEventFor(*noteEditor, onNote, onNote, left));
                expect(live.take().isEmpty(), "the note goes on");
                noteEditor->mouseUp(mouseEventFor(*noteEditor, onNote, onNote, left));
                expectEquals(live.take(), String("off 48 ch1"), "and ends with the press on it");
                expect(trackNotes->getSelectedNotes() == std::vector<ValueTree> {c3} && ! undo.canUndo());
                trackNotes->deselectAll();
                TestHelpers::flushMessageQueue();
            }

            beginTest("While a button is down on a bar of the velocity lane the arrow keys move no note and sound none, as with one down on a note");
            {
                auto* velocityLane = findChild<VelocityLaneComponent>(*notesPanel);
                auto* trackNotes = noteEditor->getTrackNotes();
                auto* bridgeTrack = dynamic_cast<te::AudioTrack*>(bridge->getTrack());
                expect(velocityLane != nullptr && bridgeTrack != nullptr);
                if (velocityLane == nullptr || bridgeTrack == nullptr)
                    return;
                const auto onBar = Point<float>((float) left0 + notesPanel->getZoom().timeToX(3_tp) + 2.0f, 20.0f);
                const auto dragged = onBar.translated(0.0f, 10.0f);
                const auto c3Note = [&] { return bridgeNotes->getSequence().getNoteFor(c3); };
                const auto isWhereItWas = [&] {
                    return c3Note()->getNoteNumber() == 48 && c3Note()->getStartBeat() == te::BeatPosition()
                        && c3Note()->getVelocity() == 100 && ! undo.canUndo();
                };
                const std::vector<KeyPress> arrows {KeyPress(KeyPress::upKey), KeyPress(KeyPress::downKey),
                                                    KeyPress(KeyPress::leftKey), KeyPress(KeyPress::rightKey),
                                                    KeyPress(KeyPress::upKey, ModifierKeys::shiftModifier, 0),
                                                    KeyPress(KeyPress::rightKey, ModifierKeys::shiftModifier, 0)};
                TestHelpers::flushMessageQueue();
                undo.clearUndoHistory();
                TestHelpers::LiveNotes live(*bridgeTrack);

                velocityLane->mouseDown(mouseEventFor(*velocityLane, onBar, onBar, left));
                expect(trackNotes->getSelectedNotes() == std::vector<ValueTree> {c3});
                for (const auto& arrow : arrows) {
                    expect(noteEditor->keyPressed(arrow), "the key is the editor's, and goes no further: " + arrow.getTextDescription());
                    expect(isWhereItWas(), "and moves nothing, with the button down on the bar: " + arrow.getTextDescription());
                }
                expect(live.take().isEmpty(), "nor is a note heard");
                velocityLane->mouseDrag(mouseEventFor(*velocityLane, dragged, onBar, left));
                for (const auto& arrow : arrows)
                    expect(noteEditor->keyPressed(arrow) && isWhereItWas(), "nor with the bar dragged: " + arrow.getTextDescription());
                expectEquals(velocityLane->getLabelText(), String("74"), "the drag goes on");
                expect(live.take().isEmpty());
                velocityLane->mouseUp(mouseEventFor(*velocityLane, dragged, onBar, left));
                expectEquals(c3Note()->getVelocity(), 74, "and is written when the button is let go");
                expectEquals(undo.getUndoDescription(), String("Change Velocity"));
                expectEquals(live.take(), String("on 48 ch1 v74"));
                expect(undo.undo() && ! undo.canUndo(), "the one step of the press");

                // The button up, the arrows move the bar's note again
                expect(noteEditor->keyPressed(KeyPress(KeyPress::upKey)));
                expectEquals(c3Note()->getNoteNumber(), 49, "let go, an arrow moves the note");
                expect(undo.undo() && ! undo.canUndo());
                // A press that is given up lets them go too, and so does one where no bar is
                velocityLane->mouseDown(mouseEventFor(*velocityLane, onBar, onBar, left));
                expect(notesPanel->keyPressed(KeyPress(KeyPress::escapeKey)));
                expect(noteEditor->keyPressed(KeyPress(KeyPress::upKey)));
                expectEquals(c3Note()->getNoteNumber(), 49, "after Esc on the bar");
                velocityLane->mouseUp(mouseEventFor(*velocityLane, onBar, onBar, left));
                expect(undo.undo() && ! undo.canUndo());
                const auto noBar = onBar.translated(200.0f, 0.0f);
                expect(! velocityLane->barAt(noBar));
                velocityLane->mouseDown(mouseEventFor(*velocityLane, noBar, noBar, left));
                expect(noteEditor->keyPressed(KeyPress(KeyPress::upKey)));
                expectEquals(c3Note()->getNoteNumber(), 49, "with the button down where no bar is: that press is nothing's");
                velocityLane->mouseUp(mouseEventFor(*velocityLane, noBar, noBar, left));
                expect(undo.undo() && ! undo.canUndo());

                // The note that the keys let be heard is ended, as a press in the note editor ends it
                const auto onNote = noteBounds(*noteEditor).getCentre();
                noteEditor->mouseDown(mouseEventFor(*noteEditor, onNote, onNote, left));
                expect(noteEditor->keyPressed(KeyPress(KeyPress::escapeKey)));
                noteEditor->mouseUp(mouseEventFor(*noteEditor, onNote, onNote, left));
                trackNotes->deselectAll();
                TestHelpers::flushMessageQueue();
            }

            beginTest("A click on the velocity lane between two clicks in the note editor parts them: the two are no double-click");
            {
                auto* velocityLane = findChild<VelocityLaneComponent>(*notesPanel);
                auto* trackNotes = noteEditor->getTrackNotes();
                expect(velocityLane != nullptr);
                if (velocityLane == nullptr)
                    return;
                // C3 and its bar, and two keys under C3 an empty lane, over a place of the velocity lane that has no bar
                const auto onNote = noteBounds(*noteEditor).getCentre();
                const auto onLane = onNote.translated(0.0f, 2.0f * (float) MidiPitchAxis::defaultKeyHeight);
                const auto onBar = Point<float>((float) left0 + notesPanel->getZoom().timeToX(3_tp) + 2.0f, 20.0f);
                const auto noBar = Point<float>(onLane.x, 20.0f);
                expect(velocityLane->barAt(onBar).has_value() && ! velocityLane->barAt(noBar).has_value());
                // A click as the mouse gives it: JUCE counts the clicks of a run that are near in time and
                // place, whatever each is on, and tells of a double-click from the second on
                const auto clickOn = [&](Component& on, Point<float> point, int clicks) {
                    on.mouseDown(mouseEventFor(on, point, point, left, clicks));
                    on.mouseUp(mouseEventFor(on, point, point, left, clicks));
                    if (clicks > 1)
                        on.mouseDoubleClick(mouseEventFor(on, point, point, left, clicks));
                    TestHelpers::flushMessageQueue();
                };
                const auto noteCount = [&] { return (int) trackNotes->getNotes().size(); };
                trackNotes->deselectAll();
                TestHelpers::flushMessageQueue();
                undo.clearUndoHistory();

                clickOn(*noteEditor, onNote, 1);
                clickOn(*velocityLane, onBar, 2);
                clickOn(*noteEditor, onNote, 3);
                expectEquals(noteCount(), 2, "a note, its bar, the note again: the note is not deleted");
                expect(! undo.canUndo(), "nothing is written");
                expect(trackNotes->getSelectedNotes() == std::vector<ValueTree> {c3}, "each click selected it");
                clickOn(*noteEditor, onNote, 4);
                expectEquals(noteCount(), 1, "the click on the note after the bar's is the first of the next pair");
                expect(undo.undo() && ! undo.canUndo());
                TestHelpers::flushMessageQueue();
                expectEquals(noteCount(), 2);

                // An empty lane, a place of the velocity lane where no bar is, the lane again
                clickOn(*noteEditor, onLane, 1);
                clickOn(*velocityLane, noBar, 2);
                clickOn(*noteEditor, onLane, 3);
                expectEquals(noteCount(), 2, "no note is added");
                expect(! undo.canUndo());
                // With the menu's button, and in the lane's left column
                clickOn(*noteEditor, onLane, 1);
                velocityLane->mouseDown(mouseEventFor(*velocityLane, noBar, noBar, ModifierKeys(ModifierKeys::rightButtonModifier), 2));
                velocityLane->mouseUp(mouseEventFor(*velocityLane, noBar, noBar, ModifierKeys(ModifierKeys::rightButtonModifier), 2));
                clickOn(*noteEditor, onLane, 3);
                clickOn(*noteEditor, onNote, 1);
                clickOn(*velocityLane, {10.0f, 20.0f}, 2);
                clickOn(*noteEditor, onNote, 3);
                expectEquals(noteCount(), 2, "any press on the velocity lane parts the two");
                expect(! undo.canUndo());

                // The note that the clicks let be heard is ended, and the playhead is where it was
                noteEditor->mouseDown(mouseEventFor(*noteEditor, onNote, onNote, left));
                expect(noteEditor->keyPressed(KeyPress(KeyPress::escapeKey)));
                noteEditor->mouseUp(mouseEventFor(*noteEditor, onNote, onNote, left));
                trackNotes->deselectAll();
                TestHelpers::flushMessageQueue();
                transport.setPosition(te::TimePosition::fromSeconds(3.5));
                transport.ensureContextAllocated(true);
            }

            beginTest("Over the velocity lane a wheel is time's: it scrolls the editor, and with Cmd or a pinch zooms it");
            {
                auto* velocityLane = findChild<VelocityLaneComponent>(*notesPanel);
                expect(velocityLane != nullptr);
                if (velocityLane == nullptr)
                    return;
                auto& laneZoom = notesPanel->getZoom();
                const Point<float> onBars {(float) left0 + 300.0f, 20.0f}, onLabel {10.0f, 20.0f};
                notesPanel->fitClip();
                const double fittedAt = laneZoom.getStart().inSeconds(), fittedPerPixel = laneZoom.getTimePerPixel().inSeconds();
                const double keys = laneZoom.getViewY();
                const auto stays = [&] {
                    return std::abs(laneZoom.getStart().inSeconds() - fittedAt) < 1.0e-9
                        && std::abs(laneZoom.getTimePerPixel().inSeconds() - fittedPerPixel) < 1.0e-12;
                };
                turn(*velocityLane, onBars, 0.0f, -0.5f);
                expectGreaterThan(laneZoom.getStart().inSeconds(), fittedAt, "up or down scrolls time, as over the ruler");
                expectWithinAbsoluteError(laneZoom.getTimePerPixel().inSeconds(), fittedPerPixel, 1.0e-12);
                notesPanel->fitClip();
                expect(stays());
                turn(*velocityLane, onBars, -0.5f, 0.0f);
                expectGreaterThan(laneZoom.getStart().inSeconds(), fittedAt, "and so does sideways");
                notesPanel->fitClip();
                const auto underPointer = laneZoom.xToTime(300).inSeconds();
                turn(*velocityLane, onBars, 0.0f, 0.1f, cmd);
                expectLessThan(laneZoom.getTimePerPixel().inSeconds(), fittedPerPixel, "with Cmd it zooms in");
                expectWithinAbsoluteError(laneZoom.xToTime(300).inSeconds(), underPointer, 1.0e-6, "around the pointer");
                notesPanel->fitClip();
                velocityLane->mouseMagnify(mouseEventFor(*velocityLane, onBars, onBars), 2.0f);
                expectWithinAbsoluteError(laneZoom.getTimePerPixel().inSeconds(), fittedPerPixel / 2.0, 1.0e-12, "a pinch zooms");
                expectWithinAbsoluteError(laneZoom.xToTime(300).inSeconds(), underPointer, 1.0e-6);
                notesPanel->fitClip();
                expectWithinAbsoluteError(laneZoom.getViewY(), keys, 1.0e-9, "none of them scrolls the keys");

                // Over its left column there is no time under the pointer
                turn(*velocityLane, onLabel, 0.0f, -0.5f);
                turn(*velocityLane, onLabel, -0.5f, 0.0f);
                turn(*velocityLane, onLabel, 0.0f, 0.1f, cmd);
                velocityLane->mouseMagnify(mouseEventFor(*velocityLane, onLabel, onLabel), 2.0f);
                expect(stays(), "over the lane's left column they move nothing");
                expect(! undo.canUndo());
            }

            beginTest("The lane is drawn again when the editor's notes or the selection change, and shows the notes of the open clip's track");
            {
                auto* velocityLane = findChild<VelocityLaneComponent>(*notesPanel);
                expect(velocityLane != nullptr);
                if (velocityLane == nullptr)
                    return;
                // Buffered: what the lane painted last is shown until it asks to be painted again
                velocityLane->setBufferedToImage(true);
                const auto shown = [&] { return notesPanel->createComponentSnapshot(velocityLane->getBounds(), false, 1.0f); };
                const auto light = Colors::Theme::light, primary = Colors::Theme::primary;
                const int onC3 = left0 + roundToInt(notesPanel->getZoom().timeToX(3_tp));
                const int top = roundToInt(velocityLane->getBarTop(100)), loudTop = roundToInt(velocityLane->getBarTop(127));
                expect(shown().getPixelAt(onC3, top) == light && shown().getPixelAt(onC3, loudTop) != light,
                       "C3's bar, as high as 100");

                auto* trackNotes = noteEditor->getTrackNotes();
                trackNotes->selectOnly(c3);
                TestHelpers::flushMessageQueue();
                expect(shown().getPixelAt(onC3, top) == primary, "a note selected");
                trackNotes->deselectAll();
                TestHelpers::flushMessageQueue();
                expect(shown().getPixelAt(onC3, top) == light, "and not");
                bridgeNotes->getSequence().getNoteFor(c3)->setVelocity(127, nullptr);
                TestHelpers::flushMessageQueue();
                expect(shown().getPixelAt(onC3, loudTop) == light, "a note's velocity: its bar is taller");
                bridgeNotes->getSequence().getNoteFor(c3)->setVelocity(100, nullptr);
                TestHelpers::flushMessageQueue();
                expect(shown().getPixelAt(onC3, loudTop) != light && shown().getPixelAt(onC3, top) == light);

                // A MIDI clip of another track, opened in the same panel: the editor makes other notes, and
                // the lane has those. Its note starts at 4.5 s, where none of the first track does, and clear
                // of the playhead's line
                auto* second = edit->insertNewAudioTrack(te::TrackInsertPoint::getEndOfTracks(*edit), nullptr).get();
                te::MidiClip::Ptr solo = second->insertMIDIClip("Solo", {3_tp, 2_td}, nullptr);
                solo->getSequence().addNote(60, te::BeatPosition::fromBeats(3.0), te::BeatDuration::fromBeats(1.0), 127, 0, nullptr);
                TestHelpers::flushMessageQueue();
                expect(openByID(*solo) == notesPanel && findChild<VelocityLaneComponent>(*notesPanel) == velocityLane,
                       "in the same panel, with the same lane");
                expect(noteEditor->getTrackNotes() != nullptr && noteEditor->getTrackNotes()->getNotes().size() == 1);
                const int onSolo = left0 + roundToInt(notesPanel->getZoom().timeToX(te::TimePosition::fromSeconds(4.5)));
                expect(shown().getPixelAt(onSolo, loudTop) == light, "the other track's note has its bar");
                expect(shown().getPixelAt(onC3, top) != light, "and the first track's have none");
                expect(openByID(*bridge) == notesPanel);
                expect(shown().getPixelAt(onC3, top) == light && shown().getPixelAt(onSolo, loudTop) != light, "and back");
                velocityLane->setBufferedToImage(false);
                solo = nullptr;
                edit->deleteTrack(second);
                TestHelpers::flushMessageQueue();
                undo.clearUndoHistory();
            }

            beginTest("The lane goes with the notes: a PSG clip's parameters have none, and the room they had before");
            {
                const auto rulerBottom = findChild<RulerComponent>(*notesPanel)->getBottom();
                const auto barTop = findChild<TimeScrollBar>(*notesPanel)->getY();
                const auto inPanel = [&](Component& c) { return notesPanel->getLocalArea(&c, c.getLocalBounds()); };
                const auto hasLaneUnderNotes = [&](ClipEditorPanel& in) {
                    auto* lane = findChild<VelocityLaneComponent>(in);
                    auto* notesOver = findChild<NoteEditorComponent>(in);
                    return lane != nullptr && notesOver != nullptr && lane->getY() == notesOver->getBottom()
                        && lane->getHeight() == VelocityLaneComponent::height
                        && lane->getBottom() == findChild<TimeScrollBar>(in)->getY();
                };
                expect(hasLaneUnderNotes(*notesPanel));

                expect(openByID(*chorus) == notesPanel, "a PSG clip of the track, in the same panel");
                expect(findChild<VelocityLaneComponent>(*notesPanel) == nullptr, "which has no velocity lane");
                auto* itsCurves = findDescendant<PsgParamEditorComponent>(*notesPanel);
                auto* itsList = findDescendant<ListBox>(*notesPanel);
                expect(itsCurves != nullptr && itsList != nullptr);
                if (itsCurves == nullptr || itsList == nullptr)
                    return;
                expect(inPanel(*itsCurves) == Rectangle<int>(left0, rulerBottom, 1000 - left0, barTop - rulerBottom),
                       "the curves have all that is between the header and the scroll bar: " + inPanel(*itsCurves).toString());
                expect(inPanel(*itsList) == Rectangle<int>(0, rulerBottom, left0, barTop - rulerBottom),
                       "and the parameters' list beside them: " + inPanel(*itsList).toString());
                expect(findChild<PlayheadComponent>(*notesPanel)->getBounds()
                           == Rectangle<int>(left0, 0, 1000 - left0, barTop),
                       "the playhead's line runs down the ruler and the curves");

                expect(openByID(*bridge) == notesPanel && hasLaneUnderNotes(*notesPanel), "the MIDI clip again: with its lane");
                expect(openByID(*verse) == notesPanel && findChild<VelocityLaneComponent>(*notesPanel) == nullptr,
                       "the track's other PSG clip: none");
                expect(openByID(*bridge) == notesPanel && hasLaneUnderNotes(*notesPanel));

                // Closed and opened again, the panel is another one
                close();
                expect(findChild<ClipEditorPanel>(studio) == nullptr);
                notesPanel = openByID(*bridge);
                expect(notesPanel != nullptr);
                if (notesPanel == nullptr)
                    return;
                noteEditor = findChild<NoteEditorComponent>(*notesPanel);
                expect(noteEditor != nullptr && hasLaneUnderNotes(*notesPanel), "opened again, the notes have their lane");
                if (auto* lane = findChild<VelocityLaneComponent>(*notesPanel)) {
                    const int onC3 = left0 + roundToInt(notesPanel->getZoom().timeToX(3_tp));
                    const auto image = lane->createComponentSnapshot(lane->getLocalBounds(), true, 1.0f);
                    expect(image.getPixelAt(onC3, VelocityLaneComponent::height - 1) == Colors::Theme::light, "and their bars");
                }
            }

            beginTest("A panel too short to leave the notes six keys over the lane shows the notes without it");
            {
                const int wanted = view.clipEditorHeight.get();
                const int around = ClipEditorPanel::headerHeight + studio.getLookAndFeel().getDefaultScrollbarWidth();
                const int enough = around + ClipEditorPanel::minNotesHeight + VelocityLaneComponent::height;
                expectEquals(ClipEditorPanel::minNotesHeight, 6 * MidiPitchAxis::defaultKeyHeight);
                expect(EditStackLayout::minEditorHeight < enough && enough < wanted, "the smallest panel is shorter than that");
                auto* velocityLane = findChild<VelocityLaneComponent>(*notesPanel);
                auto* crossing = findChild<PlayheadComponent>(*notesPanel);
                auto* scrollBar = findChild<TimeScrollBar>(*notesPanel);
                auto* above = findChild<RulerComponent>(*notesPanel);
                expect(velocityLane != nullptr && noteEditor != nullptr);
                if (velocityLane == nullptr || noteEditor == nullptr)
                    return;
                const auto resizeTo = [&](int height) {
                    view.clipEditorHeight = height;
                    TestHelpers::flushMessageQueue();
                    expectEquals(notesPanel->getHeight(), height);
                };

                resizeTo(enough);
                expectEquals(noteEditor->getHeight(), ClipEditorPanel::minNotesHeight, "just tall enough: the notes have six keys");
                expect(velocityLane->getBounds() == Rectangle<int>(0, noteEditor->getBottom(), notesWidth, VelocityLaneComponent::height),
                       "and the lane its height: " + velocityLane->getBounds().toString());
                expectEquals(velocityLane->getBottom(), scrollBar->getY());

                resizeTo(enough - 1);
                expect(velocityLane->getBounds().isEmpty(), "a pixel shorter: no lane");
                expect(noteEditor->getBounds() == Rectangle<int>(0, above->getBottom(), notesWidth, scrollBar->getY() - above->getBottom()),
                       "the notes have all that is between the header and the scroll bar: " + noteEditor->getBounds().toString());
                expect(crossing->getBounds() == Rectangle<int>(left0, 0, notesWidth - left0, scrollBar->getY()),
                       "and the playhead's line runs down the ruler and the notes");
                expect(notesPanel->getComponentAt(left0 + 100, scrollBar->getY() - 2) == noteEditor, "a press there is the notes'");

                resizeTo(EditStackLayout::minEditorHeight);
                expect(velocityLane->getBounds().isEmpty() && noteEditor->getBottom() == scrollBar->getY(), "nor at the panel's smallest");

                resizeTo(wanted);
                expect(velocityLane->getBounds() == Rectangle<int>(0, noteEditor->getBottom(), notesWidth, VelocityLaneComponent::height)
                           && velocityLane->getBottom() == scrollBar->getY(),
                       "taller again, the lane is back");
            }

            openByID(*chorus);
            view.clipEditorHeight = heightBefore;
            TestHelpers::flushMessageQueue();
        }
        close();
        expect(! undo.canUndo());
    }
};

static ClipEditorPanelTests clipEditorPanelTests;

}  // namespace MoTool::Tests
