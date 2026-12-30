#include <JuceHeader.h>

#include "EditComponent.h"
#include "ClipEditorContent.h"
#include "ClipEditorPanel.h"
#include "ComponentTestHelpers.h"
#include "EditStackLayout.h"
#include "NoteEditorComponent.h"
#include "../devices/TrackDevicesPanel.h"
#include "../devices/LevelMeterUI.h"
#include "../../plugins/uZX/aychip/AYPluginEditor.h"
#include "PlayheadComponent.h"
#include "PsgClipComponent.h"
#include "PsgParamEditorComponent.h"
#include "VelocityLaneComponent.h"
#include "../../controllers/MainController.h"
#include "../../util/Helpers.h"
#include "../../util/TestHelpers.h"

namespace MoTool::Tests {

using namespace tracktion::literals;

class EditComponentTests : public juce::UnitTest {
public:
    EditComponentTests() : UnitTest("EditComponent", "MoTool") {}

    void runTest() override {
        auto& engine = *te::Engine::getEngines()[0];
        runLayoutTests(engine);
        runMinimumHeightTests(engine);
        runPlayerOverlayTests(engine);
        runVizModeTests(engine);
        runLoopLinesTests(engine);
        runTrackKeysTests(engine);
        runClipEditorTests(engine);
        runAddMidiClipTests(engine);

        auto edit = te::Edit::createSingleTrackEdit(engine);
        te::getAudioTracks(*edit)[0]->insertMIDIClip({0_tp, 10_tp}, nullptr);

        te::SelectionManager selectionManager(engine);
        EditViewState editViewState(*edit, selectionManager);
        auto& zoom = editViewState.zoom;
        // as in the Player: tracks fit the height and never scroll vertically
        EditComponent component(*edit, editViewState, {.showEditingPanels = false, .autoFitTrackHeights = true});
        component.setSize(editViewState.getTrackHeaderWidth() + 1000, 300);
        zoom.setRange({0_tp, 2_td});

        auto* scrollBar = findChild<ScrollBar>(component);
        auto* tracks = findChild<Viewport>(component);

        beginTest("Time scrollbar spans the clips and shows the visible range");
        {
            expect(scrollBar != nullptr);
            expectEquals(scrollBar->getMaximumRangeLimit(), 10.0);
            expectWithinAbsoluteError(scrollBar->getCurrentRangeStart(), 0.0, 1e-9);
            expectWithinAbsoluteError(scrollBar->getCurrentRangeSize(), 2.0, 1e-9);
        }

        beginTest("Dragging the time scrollbar scrolls the timeline");
        {
            scrollBar->setCurrentRangeStart(3.0, sendNotificationSync);
            expectWithinAbsoluteError(zoom.getStart().inSeconds(), 3.0, 1e-9);
            expectWithinAbsoluteError(zoom.getViewSpan().inSeconds(), 2.0, 1e-9);
        }

        beginTest("Scrolling the timeline moves the time scrollbar");
        {
            zoom.setStart(5_tp);
            expectWithinAbsoluteError(scrollBar->getCurrentRangeStart(), 5.0, 1e-9);
        }

        beginTest("Time scrollbar grows when a clip is added past the end");
        {
            te::getAudioTracks(*edit)[0]->insertMIDIClip({20_tp, 30_tp}, nullptr);
            TestHelpers::flushMessageQueue();
            expectEquals(scrollBar->getMaximumRangeLimit(), 30.0);
        }

        beginTest("Playback follows again after a view drag, whatever the buttons at release");
        {
            auto& transport = edit->getTransport();
            const auto followsAfter = [&](auto releaseDrag) {
                transport.setPosition(0_tp);  // so moving to 1 s below is a change
                releaseDrag();
                transport.play(false);
                zoom.setRange({100_tp, 2_td});
                transport.setPosition(1_tp);
                transport.stop(false, false);
                return zoom.getStart() < 1_tp;
            };
            const ModifierKeys left {ModifierKeys::leftButtonModifier}, right {ModifierKeys::rightButtonModifier},
                middle {ModifierKeys::middleButtonModifier};

            auto* ruler = findChild<RulerComponent>(component);
            expect(followsAfter([&] {
                ruler->mouseDown(mouseEventFor(*ruler, {100, 10}, {100, 10}, left));
                ruler->mouseDrag(mouseEventFor(*ruler, {200, 10}, {100, 10}, left));
                ruler->mouseUp(mouseEventFor(*ruler, {200, 10}, {100, 10}, right));  // popup-menu modifier
            }), "ruler drag");

            Component& tracksArea = component;  // gets the tracks' mouse events
            expect(followsAfter([&] {
                tracksArea.mouseDown(mouseEventFor(*tracks, {100, 10}, {100, 10}, middle));
                tracksArea.mouseDrag(mouseEventFor(*tracks, {200, 10}, {100, 10}, middle));
                tracksArea.mouseUp(mouseEventFor(*tracks, {200, 10}, {100, 10}, left));
            }), "middle-button drag over the tracks");
        }

        beginTest("Wheel over the time scrollbar scrolls the timeline, as on the ruler");
        {
            zoom.setStart(5_tp);
            scrollBar->mouseWheelMove(mouseEventFor(*scrollBar), wheel(0.0f, -0.5f));
            expectGreaterThan(zoom.getStart().inSeconds(), 5.0);
        }

        beginTest("Wheel over tracks that never scroll vertically scrolls the timeline");
        {
            zoom.setStart(5_tp);
            tracks->mouseWheelMove(mouseEventFor(*tracks), wheel(0.0f, -0.5f));
            expectGreaterThan(zoom.getStart().inSeconds(), 5.0);
        }

        beginTest("Over scrollable tracks, wheel stays vertical and a sideways swipe scrolls the timeline");
        {
            EditComponent studio(*edit, editViewState, {.showEditingPanels = false});
            studio.setSize(editViewState.getTrackHeaderWidth() + 1000, 300);
            auto* studioTracks = findChild<Viewport>(studio);

            zoom.setStart(5_tp);
            studioTracks->mouseWheelMove(mouseEventFor(*studioTracks), wheel(0.0f, -0.5f));
            expectWithinAbsoluteError(zoom.getStart().inSeconds(), 5.0, 1e-9);

            studioTracks->mouseWheelMove(mouseEventFor(*studioTracks), wheel(-0.5f, 0.1f));
            expectGreaterThan(zoom.getStart().inSeconds(), 5.0);
        }
    }

private:
    void runLayoutTests(te::Engine& engine) {
        beginTest("Player layout stays out of undo, ends track rows in their devices, and leaves Studio's headers alone");
        auto edit = te::Edit::createSingleTrackEdit(engine);
        te::SelectionManager selectionManager(engine);
        edit->getUndoManager().clearUndoHistory();
        {
            EditViewState playerView(*edit, selectionManager);
            playerView.showHeaders = false;  // as the Player does
            playerView.showFooters = true;
            EditComponent player(*edit, playerView, {.showEditingPanels = false, .autoFitTrackHeights = true});
            player.setSize(1000, 300);
            player.setSize(1000, 400);  // auto-fit resizes the tracks
            TestHelpers::flushMessageQueue();

            // the timeline stops before the devices at the end of each track row
            const int timelineRight = 1000 - EditViewState::footerWidth;
            expectEquals(findChild<RulerComponent>(player)->getRight(), timelineRight, "ruler");
            auto* row = findDescendant<TrackRowComponent>(player);
            expect(row != nullptr && row->footer != nullptr, "track row with devices");
            if (row != nullptr && row->footer != nullptr) {
                expectEquals(row->footer->getX(), timelineRight, "devices start");
                expectEquals(row->footer->getRight(), row->getWidth(), "devices end");
                expectEquals(row->body.getRight(), timelineRight, "clips end");
            }
        }
        expect(!edit->getUndoManager().canUndo());
        EditViewState studioView(*edit, selectionManager);
        expectEquals(studioView.getTrackHeaderWidth(), EditViewState::minHeadersWidth);

        beginTest("The Player's track header is hidden, and no track button or viewport takes the keys");
        {
            EditViewState playerView(*edit, selectionManager);
            playerView.showHeaders = false;
            playerView.showFooters = true;
            EditComponent player(*edit, playerView, {.showEditingPanels = false, .autoFitTrackHeights = true});
            player.setSize(1000, 400);
            TestHelpers::flushMessageQueue();
            auto* header = findDescendant<TrackHeaderComponent>(player);
            expect(header != nullptr && ! header->isVisible(), "its name and buttons stay out of the accessibility tree");

            EditComponent studio(*edit, studioView, {.showEditingPanels = false});
            studio.setSize(1000, 400);
            TestHelpers::flushMessageQueue();
            int buttons = 0;
            for (auto* root : {(Component*) &player, (Component*) &studio})
                for (auto* c : KeyboardFocusTraverser().getAllComponents(root)) {
                    expect(dynamic_cast<Button*>(c) == nullptr, "a button: " + c->getName());
                    expect(dynamic_cast<Viewport*>(c) == nullptr, "a viewport");
                }
            if (auto* studioHeader = findDescendant<TrackHeaderComponent>(studio))
                for (auto* c : studioHeader->getChildren())
                    if (dynamic_cast<Button*>(c) != nullptr)
                        ++buttons;
            expect(buttons >= 3, "M, S and I are there");
        }
    }

    /** The rows of the view, as drawn, where the clip draws an octave's line, where it shades a lane, and
        where a dark row starts or the row under one does; beside it those where the keys have a line between
        two white keys (B | C, an octave's, and E | F), where a black key starts or the key under it does,
        and where the column has an octave's line of its own. */
    struct KeyRows
    {
        std::vector<int> octaveLines, shadedRows, darkEdges, keyLines, blackKeyEdges, columnLines;
    };

    static bool has(const std::vector<int>& rows, int y) {
        return std::find(rows.begin(), rows.end(), y) != rows.end();
    }

    static KeyRows readKeyRows(Component& editComponent) {
        auto* row = findDescendant<TrackRowComponent>(editComponent);
        auto* clip = findDescendant<PsgClipComponent>(editComponent);
        const auto image = editComponent.createComponentSnapshot(editComponent.getLocalBounds(), false, 1.0f);
        const auto keys = editComponent.getLocalArea(&row->keys, row->keys.getLocalBounds());
        const auto notes = editComponent.getLocalArea(clip, clip->getLocalBounds());
        KeyRows rows;

        // The clip's last second is silent: there a column like its neighbours holds the lanes alone, no tick,
        // left of the Player's legend in its top right corner
        const auto likeNeighbours = [&](int x) {
            for (int y = notes.getY(); y < notes.getBottom(); ++y)
                if (image.getPixelAt(x, y) != image.getPixelAt(x - 1, y) || image.getPixelAt(x, y) != image.getPixelAt(x + 1, y))
                    return false;
            return true;
        };
        int x = notes.getCentreX() + 5;
        while (x < notes.getRight() - 3 && ! likeNeighbours(x))
            ++x;
        const auto background = clip->getBackground();
        const auto octaveLine = background.overlaidWith(Colors::Timeline::trackGridTickColors[1]);
        // Blended by the renderer, not by Colour: a unit or two apart
        const auto dark = background.overlaidWith(Colors::Timeline::darkLane);
        const auto isDark = [&](Colour c) {
            return std::abs(c.getRed() - dark.getRed()) <= 2 && std::abs(c.getGreen() - dark.getGreen()) <= 2
                && std::abs(c.getBlue() - dark.getBlue()) <= 2;
        };
        for (int y = notes.getY(); y < notes.getBottom(); ++y) {
            const auto c = image.getPixelAt(x, y);
            if (c == octaveLine)
                rows.octaveLines.push_back(y);
            if (c != background)
                rows.shadedRows.push_back(y);
            if (y > notes.getY() && y < notes.getBottom() - 1 && isDark(c) != isDark(image.getPixelAt(x, y - 1)))
                rows.darkEdges.push_back(y);
        }

        // At the keys' left end a white key is light and a black one dark; a line between two white keys is
        // one darker row among light ones, and a black key some rows of them
        // The keys are level with the clip
        const auto isLight = [&](int y) { return image.getPixelAt(keys.getX() + 3, y).getBrightness() > 0.75f; };
        for (int y = notes.getY() + 1; y < notes.getBottom() - 1; ++y) {
            if (! isLight(y) && isLight(y - 1) && isLight(y + 1))
                rows.keyLines.push_back(y);
            else if (isLight(y) != isLight(y - 1) && ! has(rows.keyLines, y - 1))
                rows.blackKeyEdges.push_back(y);
        }

        // Above the clips' bodies the column is its background alone; its right end is clear of names
        const auto columnLine = image.getPixelAt(keys.getX(), keys.getY())
                                    .overlaidWith(Colors::Timeline::trackGridTickColors[1]);
        for (int y = keys.getY(); y < keys.getBottom(); ++y)
            if (image.getPixelAt(keys.getRight() - 1, y) == columnLine)
                rows.columnLines.push_back(y);
        return rows;
    }

    void runTrackKeysTests(te::Engine& engine) {
        // An octave of C major on channel A for a second, then a second of silence
        auto edit = te::Edit::createSingleTrackEdit(engine);
        auto* track = te::getAudioTracks(*edit)[0];
        Helpers::ensureAYPluginOnTrack(*track);
        const auto& pt1 = getBuiltinPeriodGrid(BuiltinTuningType::CustomPT_1_ST);
        uZX::PsgData data {{}, {50.0, 1}};
        for (const int note : {60, 62, 64, 65, 67, 69, 71, 72, 67, 60}) {
            const int period = std::find_if(pt1.begin(), pt1.end(), [=](auto& e) { return e.second == note; })->first;
            data.frames.push_back({{uZX::PsgRegType::Mixer, 0x3e}, {uZX::PsgRegType::VolumeA, 15},
                                   {uZX::PsgRegType::TonePeriodFineA, static_cast<uint8_t>(period & 0xff)},
                                   {uZX::PsgRegType::TonePeriodCoarseA, static_cast<uint8_t>(period >> 8)}});
            data.frames.resize(data.frames.size() + 4);
        }
        data.frames.push_back({{uZX::PsgRegType::VolumeA, 0}});
        data.frames.resize(100);
        PsgClip::insertTo(*track, data, {{0_tp, 2_td}, {}}, "PSG");
        te::SelectionManager selectionManager(engine);
        const auto wereLanes = getNoteLanes(engine);
        const auto wereKeys = getNoteKeys(engine);
        setNoteLanes(engine, NoteLanes::piano);
        setNoteKeys(engine, NoteKeys::piano);
        constexpr int keysWidth = 40;

        // Piano keys and blocks alike: at the column's left end a black key is as tall as its lane either way
        const auto expectKeysBesideLanes = [&](Component& view, const String& place) {
            for (const auto keys : {NoteKeys::blocks, NoteKeys::piano}) {
                setNoteKeys(engine, keys);
                const auto where = place + (keys == NoteKeys::blocks ? ", blocks" : ", piano keys");
                const auto rows = readKeyRows(view);
                expect(! rows.octaveLines.empty(), where + ": the clip draws its octaves' lines");
                for (const int y : rows.octaveLines)
                    expect(has(rows.keyLines, y), where + ": no line between the keys B and C at row " + String(y)
                                                      + ", where the clip has C's");
                expect(rows.keyLines.size() > rows.octaveLines.size(), where + ": E | F lines between them");
                expect(rows.blackKeyEdges.size() >= 10, where + ": an octave's black keys");
                for (const int y : rows.blackKeyEdges)
                    expect(has(rows.darkEdges, y), where + ": a black key starts or ends at row " + String(y)
                                                       + ", where no dark row of the clip does");
                expectEquals(rows.darkEdges.size(), rows.blackKeyEdges.size(), where + ": a dark row for each black key");
            }
        };

        beginTest("Studio: the keys stand between the track header and the clips, and the timeline starts after them");
        {
            EditViewState view(*edit, selectionManager);
            EditComponent studio(*edit, view, {.showEditingPanels = false});
            studio.setSize(1000, 400);
            TestHelpers::flushMessageQueue();
            view.zoom.setRange({0_tp, 2_td});
            TestHelpers::flushMessageQueue();
            const int headerWidth = view.getTrackHeaderWidth(), left = headerWidth + keysWidth;
            auto* row = findDescendant<TrackRowComponent>(studio);
            auto* ruler = findChild<RulerComponent>(studio);
            expect(row != nullptr);
            if (row == nullptr)
                return;
            expectEquals(row->header.getRight(), headerWidth, "header");
            expectEquals(row->keys.getX(), headerWidth, "keys start");
            expectEquals(row->keys.getRight(), left, "keys end");
            expectEquals(row->body.getX(), left, "clips start");
            expectEquals(row->keys.getY(), row->body.getY());
            expectEquals(row->keys.getHeight(), row->body.getHeight(), "as tall as the clips' part of the row");
            expectEquals(ruler->getX(), left, "ruler");
            expectEquals(findChild<PlayheadComponent>(studio)->getX(), left, "playhead");
            expectEquals(findChild<LoopLinesComponent>(studio)->getX(), left, "loop lines");
            expectEquals(findChild<ScrollBar>(studio)->getX(), left, "time scrollbar");
            expectEquals(view.zoom.getViewWidthPx(), 1000 - left, "the view's width in time");
            expectEquals(findDescendant<TrackHeaderOverlayComponent>(studio)->getWidth(), headerWidth,
                         "the headers' own width stays theirs to drag");
            expectKeysBesideLanes(studio, "Studio");

            beginTest("A click on the keys goes to the row, and selects its track");
            selectionManager.deselectAll();
            const auto onKeys = row->keys.getBounds().getCentre();
            expect(row->getComponentAt(onKeys) == row, "the keys take no clicks of their own");
            row->mouseDown(mouseEventFor(*row, onKeys.toFloat(), onKeys.toFloat(), ModifierKeys::leftButtonModifier));
            expect(selectionManager.isSelected(track));
            selectionManager.deselectAll();

            beginTest("Zooming with the wheel keeps the time under the pointer, past the keys");
            auto* tracks = findChild<Viewport>(studio);
            const auto before = view.zoom.xToTime(300);
            const Point<float> pointer {(float) left + 300.0f, 50.0f};
            tracks->mouseWheelMove(mouseEventFor(*tracks, pointer, pointer, ModifierKeys::commandModifier),
                                   wheel(0.0f, 0.5f));
            expect(view.zoom.getTimePerPixel() != te::TimeDuration::fromSeconds(2.0 / (1000 - left)), "zoomed");
            expectWithinAbsoluteError(view.zoom.xToTime(300).inSeconds(), before.inSeconds(), 0.02);
            view.zoom.setRange({0_tp, 2_td});

            beginTest("The column follows the keys' mode and the track's view at once, and stays with the lanes off");
            setNoteKeys(engine, NoteKeys::hidden);
            TestHelpers::flushMessageQueue();
            expectEquals(ruler->getX(), headerWidth, "hidden: no column");
            expectEquals(row->body.getX(), headerWidth);
            expectEquals(row->keys.getWidth(), 0);
            for (const auto keys : {NoteKeys::blocks, NoteKeys::piano}) {
                setNoteKeys(engine, keys);
                TestHelpers::flushMessageQueue();
                expectEquals(ruler->getX(), left);
                expectEquals(row->body.getX(), left);
                expectEquals(row->keys.getWidth(), keysWidth);
            }
            setNoteLanes(engine, NoteLanes::hidden);
            TestHelpers::flushMessageQueue();
            expectEquals(ruler->getX(), left, "no lanes: the keys stay");
            expectEquals(row->keys.getWidth(), keysWidth);
            const auto withoutLanes = readKeyRows(studio);
            expect(withoutLanes.shadedRows.empty(), "the clip draws no lanes");
            expect(withoutLanes.keyLines.size() >= 2 && withoutLanes.blackKeyEdges.size() >= 10, "the keys are drawn");
            setNoteLanes(engine, NoteLanes::piano);
            TrackViewState::setPsgView(track->state, TrackViewState::PsgView::registers);
            TestHelpers::flushMessageQueue();
            expectEquals(ruler->getX(), headerWidth, "registers: no column");
            TrackViewState::setPsgView(track->state, TrackViewState::PsgView::notes);
            TestHelpers::flushMessageQueue();
            expectEquals(ruler->getX(), left);
            expectEquals(row->body.getX(), left);
        }

        beginTest("Studio's clip editor starts its time axis at the timeline's left edge, and follows it");
        {
            EditViewState view(*edit, selectionManager);
            EditComponent studio(*edit, view, {});
            studio.setSize(1000, 800);
            TestHelpers::flushMessageQueue();
            expect(findDescendant<PsgParamEditorComponent>(studio) == nullptr, "no clip is open yet");
            view.clipEditorClip = track->getClips().getFirst()->itemID;
            TestHelpers::flushMessageQueue();
            auto* editor = findDescendant<PsgParamEditorComponent>(studio);
            expect(editor != nullptr);
            if (editor == nullptr)
                return;
            const auto editorX = [&] { return studio.getLocalArea(editor, editor->getLocalBounds()).getX(); };
            expectEquals(editorX(), view.getTrackHeaderWidth() + keysWidth);
            expectEquals(editor->getWidth(), view.zoom.getViewWidthPx(), "as wide as the timeline");
            setNoteKeys(engine, NoteKeys::hidden);
            TestHelpers::flushMessageQueue();
            expectEquals(editorX(), view.getTrackHeaderWidth());
            expectEquals(editor->getWidth(), view.zoom.getViewWidthPx());
            setNoteKeys(engine, NoteKeys::piano);

            expect(editor->hasClip(), "it shows the open clip");
            selectionManager.selectOnly(track);
            selectionManager.dispatchPendingMessages();
            expect(editor->hasClip(), "and keeps it while a track is selected");
            selectionManager.deselectAll();
            view.clipEditorClip = te::EditItemID();  // it is the edit's, as the other views here are
        }

        beginTest("A row too short for keys: the clip's octave lines go on across the column");
        {
            TrackViewState trackView(track->state);
            const int height = trackView.getHeight();
            trackView.setTrackHeight(56);
            EditViewState view(*edit, selectionManager);
            EditComponent studio(*edit, view, {.showEditingPanels = false});
            studio.setSize(1000, 400);
            TestHelpers::flushMessageQueue();
            view.zoom.setRange({0_tp, 2_td});
            TestHelpers::flushMessageQueue();
            for (const auto keys : {NoteKeys::blocks, NoteKeys::piano}) {
                setNoteKeys(engine, keys);
                const auto rows = readKeyRows(studio);
                expect(! rows.octaveLines.empty(), "the clip draws its octaves' lines");
                expect(rows.columnLines == rows.octaveLines, "the column has them on the same rows");
                expect(rows.keyLines.empty() && rows.blackKeyEdges.empty(), "and no keys");
            }
            setNoteLanes(engine, NoteLanes::hidden);
            expect(readKeyRows(studio).shadedRows.empty(), "lanes hidden: the clip draws no lines");
            expect(readKeyRows(studio).columnLines.empty(), "nor does the column");
            setNoteLanes(engine, NoteLanes::piano);
            trackView.setTrackHeight(height);
        }

        beginTest("The keys come in at the row height where the clip's rows do: a semitone of 3 px");
        {
            TrackViewState trackView(track->state);
            const int height = trackView.getHeight();
            TrackPitchAxis axis(*track);
            // Studio, with the track this tall
            const auto check = [&](int trackHeight, const std::function<void(EditComponent&, LaneDetail)>& test) {
                trackView.setTrackHeight(trackHeight);
                EditViewState view(*edit, selectionManager);
                EditComponent studio(*edit, view, {.showEditingPanels = false});
                studio.setSize(1000, 400);
                TestHelpers::flushMessageQueue();
                view.zoom.setRange({0_tp, 2_td});
                TestHelpers::flushMessageQueue();
                const auto* clip = findDescendant<PsgClipComponent>(studio);
                test(studio, makeLaneView(axis, static_cast<float>(clip->getHeight()))->detail);
            };
            int rowsHeight = 56;
            for (bool rows = false; ! rows && rowsHeight < 300;)
                check(++rowsHeight, [&](EditComponent&, LaneDetail detail) { rows = detail == LaneDetail::rows; });
            expect(rowsHeight < 300, "a row tall enough for a row a semitone: " + String(rowsHeight));
            check(rowsHeight, [&](EditComponent& studio, LaneDetail) { expectKeysBesideLanes(studio, "3 px"); });
            check(rowsHeight - 1, [&](EditComponent& studio, LaneDetail detail) {
                expect(detail == LaneDetail::octaves);
                for (const auto keys : {NoteKeys::blocks, NoteKeys::piano}) {
                    setNoteKeys(engine, keys);
                    const auto rows = readKeyRows(studio);
                    expect(rows.keyLines.empty() && rows.blackKeyEdges.empty(), "a pixel shorter, no keys");
                    expect(! rows.octaveLines.empty() && rows.columnLines == rows.octaveLines, "the octave lines on both");
                }
            });
            trackView.setTrackHeight(height);
        }

        beginTest("Player: the keys are the first thing in the row, beside the lanes at any row height");
        {
            EditViewState view(*edit, selectionManager);
            view.showAsPlayer(false, {});
            EditComponent player(*edit, view, {.showEditingPanels = false, .autoFitTrackHeights = true});
            for (const int height : {400, 573, 700}) {
                player.setSize(1000, height);
                TestHelpers::flushMessageQueue();
                view.zoom.setRange({0_tp, 2_td});
                TestHelpers::flushMessageQueue();
                auto* row = findDescendant<TrackRowComponent>(player);
                expect(row != nullptr);
                if (row == nullptr)
                    return;
                expectEquals(row->keys.getX(), 0);
                expectEquals(row->body.getX(), keysWidth);
                expectEquals(row->body.getRight(), 1000 - EditViewState::footerWidth, "the devices keep their column");
                expectEquals(findChild<RulerComponent>(player)->getX(), keysWidth);
                expectKeysBesideLanes(player, "Player, " + String(height) + " px");
            }
        }

        beginTest("Viz mode with the scopes under the notes: the keys end where the notes do, above the scopes");
        {
            EditViewState view(*edit, selectionManager);
            view.showAsPlayer(true, {.scopes = VizOptions::Scopes::sideBySide});
            EditComponent viz(*edit, view, {.showEditingPanels = false, .autoFitTrackHeights = true});
            viz.setSize(1000, 600);
            TestHelpers::flushMessageQueue();
            view.zoom.setRange({0_tp, 2_td});
            TestHelpers::flushMessageQueue();
            auto* row = findDescendant<TrackRowComponent>(viz);
            expect(row != nullptr && row->footer != nullptr);
            if (row == nullptr || row->footer == nullptr)
                return;
            expectEquals(row->keys.getBottom(), row->body.getBottom());
            expect(row->keys.getBottom() < row->footer->getY(), "the scopes' band is below the keys");
            expectEquals(row->footer->getX(), 0, "and as wide as the row");
            // The piano pattern chosen draws as Grid Only here: lines between lanes, no dark rows; the keys keep theirs
            const auto rows = readKeyRows(viz);
            expect(rows.darkEdges.empty(), "Viz: no dark rows in the clip");
            expect(! rows.shadedRows.empty(), "Viz: the lines between lanes");
            expect(rows.blackKeyEdges.size() >= 10, "Viz: the keys' black keys");
        }

        beginTest("A row with no PSG clip leaves its part of the column empty");
        {
            auto* midi = edit->insertNewAudioTrack(te::TrackInsertPoint::getEndOfTracks(*edit), nullptr).get();
            midi->insertMIDIClip({0_tp, 2_tp}, nullptr);
            EditViewState view(*edit, selectionManager);
            EditComponent studio(*edit, view, {.showEditingPanels = false});
            studio.setSize(1000, 400);
            TestHelpers::flushMessageQueue();
            TrackRowComponent* midiRow = nullptr;
            for (auto* child : findDescendant<TrackRowComponent>(studio)->getParentComponent()->getChildren())
                if (auto* r = dynamic_cast<TrackRowComponent*>(child))
                    midiRow = r;  // the last row
            expect(midiRow != nullptr);
            if (midiRow != nullptr) {
                expectEquals(midiRow->keys.getWidth(), keysWidth, "the column is as wide in every row");
                const auto image = midiRow->keys.createComponentSnapshot(midiRow->keys.getLocalBounds(), false, 1.0f);
                const auto lane = image.getPixelAt(0, 0);
                int others = 0;
                for (int y = 0; y < image.getHeight(); ++y)
                    for (int x = 0; x < image.getWidth(); ++x)
                        others += image.getPixelAt(x, y) != lane;
                expectEquals(others, 0, "nothing but the lane's colour");
            }
            edit->deleteTrack(midi);
            TestHelpers::flushMessageQueue();
        }

        setNoteLanes(engine, wereLanes);
        setNoteKeys(engine, wereKeys);
    }

    void runClipEditorTests(te::Engine& engine) {
        // A PSG clip on the first track; on the second an audio clip, which the clip editor has nothing for
        auto edit = te::Edit::createSingleTrackEdit(engine);
        auto* track = te::getAudioTracks(*edit)[0];
        const uZX::PsgRegsFrame tone {{uZX::PsgRegType::Mixer, 0x3e}, {uZX::PsgRegType::TonePeriodFineA, 0xfc},
                                      {uZX::PsgRegType::VolumeA, 15}};
        uZX::PsgData data {std::vector<uZX::PsgRegsFrame>(100, tone), {50.0, 1}};
        te::Clip::Ptr psg = PsgClip::insertTo(*track, data, {{0_tp, 2_td}, {}}, "Lead 1");
        const auto psgID = psg->itemID;
        auto* audioTrack = edit->insertNewAudioTrack(te::TrackInsertPoint::getEndOfTracks(*edit), nullptr).get();
        te::Clip::Ptr audio = audioTrack->insertWaveClip("Audio", File(), {{0_tp, 2_td}, {}}, false);
        te::SelectionManager selectionManager(engine);
        TestHelpers::flushMessageQueue();
        auto& undo = edit->getUndoManager();
        undo.clearUndoHistory();

        EditViewState view(*edit, selectionManager);
        const auto isOpen = [&](te::EditItemID id) { return view.clipEditorClip.get() == id; };
        const auto closeEditor = [&] {
            view.clipEditorClip = te::EditItemID();
            TestHelpers::flushMessageQueue();
        };
        // What JUCE tells a listener of the tracks after two clicks on `on`
        const auto doubleClick = [&](Component& listener, Component& on, ModifierKeys buttons = ModifierKeys::leftButtonModifier) {
            listener.mouseDoubleClick(mouseEventFor(on, {10.0f, 5.0f}, {10.0f, 5.0f}, buttons));
            TestHelpers::flushMessageQueue();
        };
        const int dividerHeight = EditStackLayout::dividerHeight;

        beginTest("Studio: Track Devices keep the bottom 300 px, and there is no clip editor until a clip is opened");
        {
            EditComponent studio(*edit, view, {});
            studio.setSize(1000, 800);
            TestHelpers::flushMessageQueue();
            view.zoom.setRange({0_tp, 8_td});
            TestHelpers::flushMessageQueue();
            auto* devices = findChild<TrackDevicesPanel>(studio);
            expect(devices != nullptr && devices->isVisible());
            if (devices == nullptr)
                return;
            expect(devices->getBounds() == Rectangle<int>(0, 500, 1000, 300), devices->getBounds().toString());
            expect(findChild<ClipEditorPanel>(studio) == nullptr);
            expectEquals(findChild<ScrollBar>(studio)->getBottom(), 500, "the tracks reach the devices");

            auto* body = findDescendant<PsgClipComponent>(studio);
            auto* header = findDescendant<PsgClipHeader>(studio);
            auto* audioBody = findDescendant<AudioClipComponent>(studio);
            expect(body != nullptr && header != nullptr && audioBody != nullptr);
            if (body == nullptr || header == nullptr || audioBody == nullptr)
                return;

            beginTest("A double-click on a PSG clip's body or header opens the clip between the tracks and the devices");
            doubleClick(studio, *audioBody);
            expect(isOpen({}), "an audio clip has no editor, and does not open");
            expect(findChild<ClipEditorPanel>(studio) == nullptr);
            view.clipEditorClip = audio->itemID;  // as a project made by a later version may have it
            TestHelpers::flushMessageQueue();
            expect(findChild<ClipEditorPanel>(studio) == nullptr && findChild<ClipEditorDivider>(studio) == nullptr,
                   "the id of a clip the editor has nothing for shows no editor");
            closeEditor();
            doubleClick(studio, *body, ModifierKeys::rightButtonModifier);
            expect(isOpen({}), "the right button opens the clip's menu, twice too");
            doubleClick(studio, *body, ModifierKeys::leftButtonModifier | ModifierKeys::popupMenuClickModifier);
            expect(isOpen({}), "and so does the left one with what makes it the menu's click");
           #if JUCE_MAC
            doubleClick(studio, *body, ModifierKeys::leftButtonModifier | ModifierKeys::ctrlModifier);
            expect(isOpen({}), "on a Mac that is Ctrl");
           #endif
            expect(selectionManager.getNumObjectsSelected() == 0, "what does not open is not selected either");

            // Opening selects the clip, so Track Devices go from the track selected before to the clip's
            selectionManager.selectOnly(audioTrack);
            selectionManager.dispatchPendingMessages();
            expect(devices->getCurrentTrack() == audioTrack);
            doubleClick(studio, *body);
            expect(isOpen(psgID), "the body");
            expect(selectionManager.isSelected(psg.get()) && selectionManager.getNumObjectsSelected() == 1,
                   "the open clip is the selected one");
            selectionManager.dispatchPendingMessages();
            expect(devices->getCurrentTrack() == track, "and Track Devices show its track");
            auto* panel = findChild<ClipEditorPanel>(studio);
            expect(panel != nullptr && panel->isVisible());
            if (panel == nullptr)
                return;
            expectEquals(panel->getHeight(), view.clipEditorHeight.get());
            expectEquals(panel->getBottom(), devices->getY(), "it stands on the devices");
            expectEquals(panel->getWidth(), 1000);
            expect(devices->getBounds() == Rectangle<int>(0, 500, 1000, 300), "which keep their place");
            expectEquals(findChild<ScrollBar>(studio)->getBottom(), panel->getY() - dividerHeight,
                         "the tracks end above it, a divider apart");
            auto* divider = findChild<ClipEditorDivider>(studio);
            expect(divider != nullptr && divider->isVisible());
            if (divider != nullptr)
                expect(divider->getBounds() == Rectangle<int>(0, panel->getY() - dividerHeight, 1000, dividerHeight),
                       "the divider lies on the panel's top edge: " + divider->getBounds().toString());
            expectEquals(findChild<PlayheadComponent>(studio)->getBottom(), findChild<ScrollBar>(studio)->getY(),
                         "and the timeline's playhead stays over them");
            auto* curves = findDescendant<PsgParamEditorComponent>(*panel);
            expect(curves != nullptr && curves->hasClip(), "the clip's parameter curves");

            // Its header says which clip: the columns of pixels its name's text is drawn in, between the close
            // button and the editor's ruler, which starts where the timeline does
            const auto nameInHeader = [&] {
                const auto image = studio.createComponentSnapshot(studio.getLocalBounds(), true, 1.0f);
                const int nameEnd = view.getTimelineLeft() - 2;  // in the margin the name leaves before the ruler
                String columns;
                for (int x = 30; x < nameEnd; ++x) {
                    bool text = false;
                    for (int y = panel->getY(); y < panel->getY() + ClipEditorPanel::headerHeight; ++y)
                        text = text || image.getPixelAt(x, y) != image.getPixelAt(nameEnd, y);
                    columns += text ? "#" : ".";
                }
                return columns;
            };
            const auto reopen = [&] {
                closeEditor();
                doubleClick(studio, *body);
                panel = findChild<ClipEditorPanel>(studio);
                return panel != nullptr;
            };
            const auto textWidth = [](const String& columns) { return columns.retainCharacters("#").length(); };
            const auto firstName = nameInHeader();
            expect(textWidth(firstName) > 10 && textWidth(firstName) < 90, "the clip's name is in the panel's header");
            psg->setName("A name much longer than the first");
            expect(reopen());
            if (panel == nullptr)
                return;
            expect(textWidth(nameInHeader()) > textWidth(firstName) + 20,
                   "it is the open clip's name: a longer one takes more of the header, up to the ruler");
            psg->setName("Lead 1");
            expect(reopen());
            if (panel == nullptr)
                return;
            expect(nameInHeader() == firstName, "and the first name is drawn as it was");
            undo.clearUndoHistory();  // of the two names

            view.clipEditorClip = audio->itemID;
            TestHelpers::flushMessageQueue();
            expect(findChild<ClipEditorPanel>(studio) == nullptr, "open on a clip, the id of one it has nothing for closes it");

            closeEditor();
            expect(findChild<ClipEditorPanel>(studio) == nullptr && findChild<ClipEditorDivider>(studio) == nullptr);
            expectEquals(findChild<ScrollBar>(studio)->getBottom(), 500, "closed, the tracks take its room back");
            doubleClick(studio, *header);
            expect(isOpen(psgID), "the header");
            expect(findChild<ClipEditorPanel>(studio) != nullptr);

            beginTest("The second click of a double-click often lands on the playhead the first one moved: the clip under it opens");
            closeEditor();
            auto* playhead = findChild<PlayheadComponent>(studio);
            const auto onBody = playhead->getLocalPoint(body, Point<int>(10, 5)).toFloat();
            playhead->mouseDoubleClick(mouseEventFor(*playhead, onBody, onBody, ModifierKeys::leftButtonModifier));
            expect(isOpen(psgID), "over the clip's body");
            closeEditor();
            const auto onRuler = Point<float>(onBody.x, 5.0f);
            playhead->mouseDoubleClick(mouseEventFor(*playhead, onRuler, onRuler, ModifierKeys::leftButtonModifier));
            expect(isOpen({}), "over the ruler there is no clip");

            // A press on the line stops the tune, to scrub it. The second press of a double-click is no such
            // grab: the tune plays on while its clip opens
            auto& transport = edit->getTransport();
            const auto playsOnAfterPress = [&](PlayheadComponent& line, int clicks) {
                transport.play(false);
                expect(transport.isPlaying());
                line.mouseDown(mouseEventFor(line, onBody, onBody, ModifierKeys::leftButtonModifier, clicks));
                line.mouseUp(mouseEventFor(line, onBody, onBody, {}, clicks));
                const bool playing = transport.isPlaying();
                transport.stop(false, false);
                return playing;
            };
            expect(! playsOnAfterPress(*playhead, 1), "one press on the line stops the tune");
            expect(playsOnAfterPress(*playhead, 2), "the second press of a double-click does not");

            // The hand may tremble in that second press, and may drag the line away after it
            const auto leftDown = ModifierKeys(ModifierKeys::leftButtonModifier);
            const auto seconds = [&] { return transport.getPosition().inSeconds(); };
            transport.setPosition(te::TimePosition::fromSeconds(1.0));
            transport.play(false);
            playhead->mouseDown(mouseEventFor(*playhead, onBody, onBody, leftDown, 2));
            playhead->mouseDrag(mouseEventFor(*playhead, onBody, onBody, leftDown, 2));
            expect(transport.isPlaying() && ! transport.isUserDragging(), "a move too small to be a drag leaves the tune playing");
            const auto away = onBody.translated(60.0f, 0.0f);
            playhead->mouseDrag(mouseEventFor(*playhead, away, onBody, leftDown));
            expect(! transport.isPlaying() && transport.isUserDragging(), "a drag grabs the line: the tune stops, to scrub");
            expectWithinAbsoluteError(seconds(), view.zoom.xToTime(roundToInt(away.x)).inSeconds(), 0.2, "and the line follows the pointer");
            playhead->mouseUp(mouseEventFor(*playhead, away, onBody, {}));
            expect(! transport.isUserDragging(), "until the release");
            playhead->mouseDown(mouseEventFor(*playhead, away, away, leftDown));
            expect(transport.isUserDragging(), "and the next press grabs it as any press");
            playhead->mouseUp(mouseEventFor(*playhead, away, away, {}));
            transport.setPosition({});

            beginTest("Real clicks through the window: single clicks seek and select as before, the second one opens the clip");
            runWindowClickTests(studio, view, *psg);
            closeEditor();

            beginTest("The clip editor's close button closes it, and takes no keyboard focus");
            doubleClick(studio, *body);
            panel = findChild<ClipEditorPanel>(studio);
            expect(panel != nullptr);
            if (panel == nullptr)
                return;
            auto* closeButton = findChild<Button>(*panel);
            expect(closeButton != nullptr && closeButton->isVisible() && ! closeButton->getBounds().isEmpty());
            for (auto* c : KeyboardFocusTraverser().getAllComponents(&studio)) {
                expect(dynamic_cast<Button*>(c) == nullptr, "a button: " + c->getName());
                expect(dynamic_cast<Viewport*>(c) == nullptr && dynamic_cast<ListBox*>(c) == nullptr, "a list or viewport");
            }
            // The parameter chosen in the list stays chosen while the editor is closed
            const auto shownParameter = [&] {
                auto* shown = findDescendant<PsgParamEditorComponent>(studio);
                auto* list = findDescendant<ListBox>(studio);
                expect(shown != nullptr && list != nullptr);
                if (shown == nullptr || list == nullptr)
                    return String("none");
                return String(std::string(shown->getCurrentParam().getLabel())) + " in row "
                       + String(list->getSelectedRow());
            };
            const auto wasShown = shownParameter();
            if (auto* parameters = findDescendant<PsgParamEditorWrapper>(*panel)) {
                expect(wasShown != "A: Volume in row 0", "the list starts on another row: " + wasShown);
                findDescendant<ListBox>(*panel)->selectRow(0);
                parameters->listBoxItemClicked(0, mouseEventFor(*parameters));
            }
            expectEquals(shownParameter(), String("A: Volume in row 0"));

            if (closeButton != nullptr)
                closeButton->onClick();
            expect(isOpen({}));
            TestHelpers::flushMessageQueue();
            expect(findChild<ClipEditorPanel>(studio) == nullptr);
            doubleClick(studio, *body);
            expect(findChild<ClipEditorPanel>(studio) != nullptr);
            expectEquals(shownParameter(), String("A: Volume in row 0"), "the parameter chosen before the editor was closed");
            closeEditor();

            beginTest("Dragging the divider resizes the clip editor, within the room the tracks and devices leave");
            doubleClick(studio, *body);
            panel = findChild<ClipEditorPanel>(studio);
            divider = findChild<ClipEditorDivider>(studio);
            expect(panel != nullptr && divider != nullptr);
            if (panel == nullptr || divider == nullptr)
                return;
            expect(! divider->getWantsKeyboardFocus() && ! panel->getWantsKeyboardFocus(),
                   "neither the divider nor the panel takes the keyboard focus");
            for (auto* c : KeyboardFocusTraverser().getAllComponents(&studio))
                expect(c != divider && ! panel->isParentOf(c), "nothing of theirs is in the focus order");
            // Pressed in the middle of the strip, the pointer then at `y` in the view. As JUCE does, each event
            // says where the press was from the strip's place at the time, and the drag moves the strip
            const float pressedY = (float) divider->getY() + (float) dividerHeight / 2.0f;
            const auto dividerEvent = [&](float y) {
                const auto top = (float) divider->getY();
                return mouseEventFor(*divider, {500.0f, y - top}, {500.0f, pressedY - top},
                                     ModifierKeys::leftButtonModifier);
            };
            divider->mouseDown(dividerEvent(pressedY));
            const auto dragDividerTo = [&](int y) {
                divider->mouseDrag(dividerEvent((float) y));
                TestHelpers::flushMessageQueue();
            };
            const int devicesTop = devices->getY();
            expectEquals(devicesTop, 500);
            dragDividerTo(200);  // the strip's bottom edge, the editor's top, is half a strip under the pointer
            expectEquals(view.clipEditorHeight.get(), devicesTop - 200 - dividerHeight / 2);
            expectEquals(panel->getHeight(), view.clipEditorHeight.get(), "the panel is as tall as asked");
            expectEquals(panel->getBottom(), devicesTop, "and still stands on the devices");
            expectEquals(divider->getBottom(), panel->getY(), "the divider went with its top edge");
            expectEquals(findChild<ScrollBar>(studio)->getBottom(), divider->getY(), "and the tracks end at it");
            dragDividerTo(203);
            expectEquals(panel->getHeight(), devicesTop - 203 - dividerHeight / 2, "it follows the pointer");

            dragDividerTo(0);
            const int most = computeEditStack(800, true, true, 800).editor;
            expectEquals(view.clipEditorHeight.get(), most, "no taller than the tracks' ruler, scroll bar and one row allow");
            expectEquals(panel->getHeight(), most);
            expectEquals(divider->getY(), EditStackLayout::minTracksHeight);
            // minTracksHeight is three heights kept elsewhere: the ruler's, a row's least and the scroll bar's
            auto* tracksView = findChild<Viewport>(studio);
            auto* ruler = findChild<RulerComponent>(studio);
            auto* timeScrollBar = findChild<ScrollBar>(studio);
            expectEquals(tracksView->getHeight(), TrackViewState(track->state).getConstrainer().getMinimumHeight(),
                         "the tracks keep one row at its least height");
            expect(ruler->getY() == 0 && ruler->getHeight() > 0 && ruler->getBottom() == tracksView->getY(),
                   "under their ruler");
            expect(timeScrollBar->getY() == tracksView->getBottom() && timeScrollBar->getHeight() > 0
                       && timeScrollBar->getBottom() == divider->getY(),
                   "and over their time scroll bar");
            dragDividerTo(790);
            expectEquals(view.clipEditorHeight.get(), EditStackLayout::minEditorHeight, "and no shorter than its minimum");
            expectEquals(panel->getHeight(), EditStackLayout::minEditorHeight);
            expect(devices->getBounds() == Rectangle<int>(0, 500, 1000, 300), "the devices never move");

            const int wanted = 200;
            dragDividerTo(devicesTop - wanted - dividerHeight / 2);
            expectEquals(view.clipEditorHeight.get(), wanted);

            beginTest("A window too short for the clip editor cuts it, then hides it, and keeps what was open and how tall");
            studio.setSize(1000, 540);
            const int room = computeEditStack(540, true, true, wanted).editor;
            expect(room >= EditStackLayout::minEditorHeight && room < wanted);
            expect(panel->isVisible() && panel->getHeight() == room, "cut to the room there is");
            expectEquals(view.clipEditorHeight.get(), wanted, "the height asked for stays");
            studio.setSize(1000, 480);
            expect(! panel->isVisible() && ! divider->isVisible());
            expect(devices->getBounds() == Rectangle<int>(0, 180, 1000, 300), "the devices keep their height");
            expectEquals(findChild<ScrollBar>(studio)->getBottom(), 180, "and the tracks the rest");
            expect(isOpen(psgID));
            expectEquals(view.clipEditorHeight.get(), wanted);
            studio.setSize(1000, 800);
            expect(panel->isVisible() && panel->getHeight() == wanted, "taller again, it is back");
            expect(divider->isVisible() && divider->getBottom() == panel->getY());

            beginTest("Opening, closing and resizing the clip editor are no edits to undo");
            expect(! undo.canUndo());

            beginTest("Deleting the open clip takes the clip editor away, and undo brings both back");
            body = nullptr;  // the row builds its clips' components again
            header = nullptr;
            psg->removeFromParent();
            psg = nullptr;
            TestHelpers::flushMessageQueue();
            expect(findChild<ClipEditorPanel>(studio) == nullptr);
            expect(isOpen(psgID), "the id stays, for the undo");
            expect(undo.undo());
            TestHelpers::flushMessageQueue();
            panel = findChild<ClipEditorPanel>(studio);
            expect(panel != nullptr && panel->isVisible());
            if (panel != nullptr) {
                curves = findDescendant<PsgParamEditorComponent>(*panel);
                expect(curves != nullptr && curves->hasClip(), "showing the clip, another object now");
            }
            psg = track->getClips().getFirst();
            undo.clearUndoHistory();

            beginTest("Deleting the open clip's track takes the clip editor away, and undo brings both back");
            psg = nullptr;
            undo.beginNewTransaction();
            edit->deleteTrack(track);
            TestHelpers::flushMessageQueue();
            expect(findChild<ClipEditorPanel>(studio) == nullptr && findChild<ClipEditorDivider>(studio) == nullptr);
            expect(isOpen(psgID));
            expect(undo.undo());
            TestHelpers::flushMessageQueue();
            track = te::getAudioTracks(*edit)[0];  // made again from its state
            psg = track->getClips().getFirst();
            expect(psg != nullptr && psg->itemID == psgID);
            panel = findChild<ClipEditorPanel>(studio);
            expect(panel != nullptr && panel->isVisible());
            if (panel != nullptr) {
                curves = findDescendant<PsgParamEditorComponent>(*panel);
                expect(curves != nullptr && curves->hasClip(), "showing the track's clip");
            }
            undo.clearUndoHistory();
        }

        beginTest("A project saved with a clip open shows the clip editor from the start");
        {
            expect(isOpen(psgID));
            EditComponent studio(*edit, view, {});
            studio.setSize(1000, 800);
            auto* panel = findChild<ClipEditorPanel>(studio);
            expectEquals(view.clipEditorHeight.get(), 200, "the height the divider was dragged to");
            expect(panel != nullptr && panel->isVisible() && panel->getHeight() == 200);
            expect(findChild<ClipEditorDivider>(studio) != nullptr);
            closeEditor();
        }

        beginTest("A project saved after its open clip was deleted reopens with no clip open: the next new clip does not open by itself");
        {
            // The newest thing in the project: once it is gone, a project opened from the file gives its id
            // to the next thing made
            te::Clip::Ptr last = PsgClip::insertTo(*track, data, {{4_tp, 2_td}, {}}, "Last");
            view.clipEditorClip = last->itemID;
            last->removeFromParent();
            last = nullptr;
            auto reopened = te::Edit::createEdit({engine, ValueTree::fromXml(edit->state.toXmlString()),
                                                  te::ProjectItemID::createNewID(te::ProjectID(0))});
            closeEditor();
            undo.clearUndoHistory();

            prepareOpenedEdit(*reopened);
            EditViewState reopenedView(*reopened, selectionManager);
            expect(reopenedView.clipEditorClip.get().isInvalid(), "the clip that is gone is no longer the open one");
            EditComponent studio(*reopened, reopenedView, {});
            studio.setSize(1000, 800);
            expect(findChild<ClipEditorPanel>(studio) == nullptr);
            te::Clip::Ptr added = PsgClip::insertTo(*te::getAudioTracks(*reopened)[0], data, {{4_tp, 2_td}, {}}, "New");
            TestHelpers::flushMessageQueue();
            expect(findChild<ClipEditorPanel>(studio) == nullptr, "a clip added to the reopened project stays closed");
            expect(findDescendant<PsgClipComponent>(studio) != nullptr);
        }

        beginTest("Track Devices show the selected track, else the selected clip's track, else the track they showed last");
        {
            selectionManager.selectOnly(audioTrack);
            EditComponent studio(*edit, view, {});
            studio.setSize(1000, 800);
            auto* devices = findChild<TrackDevicesPanel>(studio);
            expect(devices != nullptr);
            if (devices == nullptr)
                return;
            const auto showsAfter = [&](te::Track* expected, const std::function<void()>& select) {
                select();
                selectionManager.dispatchPendingMessages();
                return devices->getCurrentTrack() == expected;
            };
            expect(devices->getCurrentTrack() == audioTrack, "the track selected when the view was made");
            expect(showsAfter(track, [&] { selectionManager.selectOnly(psg.get()); }), "a selected clip's track");
            expect(showsAfter(audioTrack, [&] { selectionManager.selectOnly(audio.get()); }), "another clip's");
            expect(showsAfter(track, [&] { selectionManager.selectOnly(track); }), "a selected track");
            // A track and a clip are never selected together: the engine's selection holds one kind of thing,
            // so a clip added to a selected track's selection, as by Shift and a click on its curve, is alone in it
            expect(showsAfter(track, [&] {
                selectionManager.selectOnly(audioTrack);
                selectionManager.select(psg.get(), true);
            }), "a clip added to another track's selection");
            expect(selectionManager.getNumObjectsSelected() == 1 && selectionManager.isSelected(psg.get()));
            selectionManager.selectOnly(track);
            selectionManager.dispatchPendingMessages();
            expect(showsAfter(track, [&] { selectionManager.deselectAll(); }), "nothing selected: as before");
            te::Plugin::Ptr plugin = audioTrack->pluginList[0];
            expect(plugin != nullptr);
            expect(showsAfter(track, [&] { selectionManager.selectOnly(plugin.get()); }),
                   "neither a track nor a clip: as before");
            selectionManager.deselectAll();
            selectionManager.dispatchPendingMessages();
        }

        beginTest("Without editing panels (the Player, Viz mode, a video): no devices panel, no clip editor, and a double-click opens nothing");
        {
            view.clipEditorClip = psgID;  // as a project saved by Studio has it
            EditComponent player(*edit, view, {.showEditingPanels = false, .autoFitTrackHeights = true});
            player.setSize(1000, 800);
            TestHelpers::flushMessageQueue();
            expect(findChild<ClipEditorPanel>(player) == nullptr && findChild<ClipEditorDivider>(player) == nullptr);
            expect(findChild<TrackDevicesPanel>(player) == nullptr);
            expectEquals(findChild<ScrollBar>(player)->getBottom(), 800, "the tracks take the whole height");
            closeEditor();
            auto* body = findDescendant<PsgClipComponent>(player);
            auto* playhead = findChild<PlayheadComponent>(player);
            expect(body != nullptr && playhead != nullptr);
            if (body == nullptr || playhead == nullptr)
                return;
            doubleClick(player, *body);
            expect(isOpen({}));
            const auto onBody = playhead->getLocalPoint(body, Point<int>(10, 5)).toFloat();
            playhead->mouseDoubleClick(mouseEventFor(*playhead, onBody, onBody, ModifierKeys::leftButtonModifier));
            expect(isOpen({}));
            expect(findChild<ClipEditorPanel>(player) == nullptr);
            expect(selectionManager.getNumObjectsSelected() == 0, "and selects nothing");

            // The Player's line has no double-click to wait for: every press on it stops the tune, as before
            auto& transport = edit->getTransport();
            for (int clicks : {1, 2}) {
                transport.play(false);
                expect(transport.isPlaying());
                playhead->mouseDown(mouseEventFor(*playhead, onBody, onBody, ModifierKeys::leftButtonModifier, clicks));
                playhead->mouseUp(mouseEventFor(*playhead, onBody, onBody, {}, clicks));
                expect(! transport.isPlaying(), "press " + String(clicks));
            }
        }
        expect(! undo.canUndo());

        beginTest("A double-click on a MIDI clip opens the clip editor on its notes, and on a PSG clip swaps them for its curves");
        {
            auto* midiTrack = edit->insertNewAudioTrack(te::TrackInsertPoint::getEndOfTracks(*edit), nullptr).get();
            te::MidiClip::Ptr midi = midiTrack->insertMIDIClip("Notes", {0_tp, 2_tp}, nullptr);
            midi->getSequence().addNote(60, te::BeatPosition(), te::BeatDuration::fromBeats(1.0), 100, 0, nullptr);
            selectionManager.deselectAll();
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
            closeEditor();
            {
                EditComponent studio(*edit, view, {});
                studio.setSize(1000, 800);
                TestHelpers::flushMessageQueue();
                auto* midiBody = bodyOf(studio, *midi);
                auto* psgBody = bodyOf(studio, *psg);
                expect(midiBody != nullptr && psgBody != nullptr);
                if (midiBody == nullptr || psgBody == nullptr)
                    return;
                doubleClick(studio, *midiBody, ModifierKeys::rightButtonModifier);
                expect(isOpen({}), "not by the menu's click");
                doubleClick(studio, *midiBody);
                expect(isOpen(midi->itemID), "the MIDI clip is the open one");
                expect(selectionManager.isSelected(midi.get()) && selectionManager.getNumObjectsSelected() == 1,
                       "and the selected one");
                auto* panel = findChild<ClipEditorPanel>(studio);
                expect(panel != nullptr && panel->isVisible());
                if (panel == nullptr)
                    return;
                auto* noteEditor = findDescendant<NoteEditorComponent>(*panel);
                expect(noteEditor != nullptr && noteEditor->isVisible() && noteEditor->getHeight() > 0, "showing notes");
                expect(findDescendant<PsgParamEditorComponent>(*panel) == nullptr, "and no PSG parameters");
                if (noteEditor != nullptr) {
                    expect(noteEditor->getTrackNotes() != nullptr);
                    if (auto* notes = noteEditor->getTrackNotes())
                        expectEquals((int) notes->getNotes().size(), 1, "the clip's note");
                }

                // Track Devices follow the work: the track of the notes selected in the editor
                auto* devices = findChild<TrackDevicesPanel>(studio);
                auto* notes = noteEditor != nullptr ? noteEditor->getTrackNotes() : nullptr;
                expect(devices != nullptr && notes != nullptr);
                if (devices == nullptr || notes == nullptr)
                    return;
                selectionManager.dispatchPendingMessages();
                expect(devices->getCurrentTrack() == midiTrack, "the opened clip is selected: the devices are its track's");
                selectionManager.selectOnly(audioTrack);
                selectionManager.dispatchPendingMessages();
                expect(devices->getCurrentTrack() == audioTrack, "another track selected: its devices");
                const auto onNote = noteEditor->getNoteBounds(notes->getNotes().front()).getCentre();
                noteEditor->mouseDown(mouseEventFor(*noteEditor, onNote, onNote, ModifierKeys::leftButtonModifier));
                noteEditor->mouseUp(mouseEventFor(*noteEditor, onNote, onNote, ModifierKeys::leftButtonModifier));
                selectionManager.dispatchPendingMessages();
                expectEquals((int) notes->getSelectedNotes().size(), 1, "a click on the note selects it");
                expect(! selectionManager.isSelected(audioTrack) && ! selectionManager.isSelected(midi.get()),
                       "and nothing else is selected");
                expect(devices->getCurrentTrack() == midiTrack, "Track Devices show the track of the selected note");
                expect(isOpen(midi->itemID) && findChild<ClipEditorPanel>(studio) == panel, "in the editor that was open");
                notes->deselectAll();
                selectionManager.dispatchPendingMessages();
                expect(devices->getCurrentTrack() == midiTrack, "with nothing selected, the track they showed last");
                expect(! undo.canUndo());

                runNoteEditorWindowTests(studio, view, *noteEditor);
                TestHelpers::flushMessageQueue();
                undo.clearUndoHistory();

                doubleClick(studio, *psgBody);
                expect(isOpen(psgID) && findChild<ClipEditorPanel>(studio) == panel, "a PSG clip, in the same panel");
                auto* curves = findDescendant<PsgParamEditorComponent>(*panel);
                expect(curves != nullptr && curves->hasClip(), "which shows its parameters");
                expect(findDescendant<NoteEditorComponent>(*panel) == nullptr, "and no notes");
                closeEditor();
                expect(! undo.canUndo(), "none of it is an edit to undo");
            }
            {
                // The clip of a selected note deleted, and its deletion undone: the editor goes with the notes
                // selected in it and comes back with none, and the devices stay on their track
                EditComponent studio(*edit, view, {});
                studio.setSize(1000, 800);
                TestHelpers::flushMessageQueue();
                auto* midiBody = bodyOf(studio, *midi);
                expect(midiBody != nullptr);
                if (midiBody == nullptr)
                    return;
                doubleClick(studio, *midiBody);
                auto* panel = findChild<ClipEditorPanel>(studio);
                auto* noteEditor = panel != nullptr ? findDescendant<NoteEditorComponent>(*panel) : nullptr;
                auto* devices = findChild<TrackDevicesPanel>(studio);
                expect(noteEditor != nullptr && noteEditor->getTrackNotes() != nullptr && devices != nullptr);
                if (noteEditor == nullptr || noteEditor->getTrackNotes() == nullptr || devices == nullptr)
                    return;
                const auto onNote = noteEditor->getNoteBounds(noteEditor->getTrackNotes()->getNotes().front()).getCentre();
                noteEditor->mouseDown(mouseEventFor(*noteEditor, onNote, onNote, ModifierKeys::leftButtonModifier));
                noteEditor->mouseUp(mouseEventFor(*noteEditor, onNote, onNote, ModifierKeys::leftButtonModifier));
                selectionManager.dispatchPendingMessages();
                expect(selectionManager.getFirstItemOfType<te::SelectedMidiEvents>() != nullptr, "a note is selected");
                expect(devices->getCurrentTrack() == midiTrack);

                const auto id = midi->itemID;
                undo.beginNewTransaction();
                midi->removeFromParent();
                expect(selectionManager.getNumObjectsSelected() == 0, "the clip gone, its notes are selected no more");
                TestHelpers::flushMessageQueue();
                expect(findChild<ClipEditorPanel>(studio) == nullptr, "and the editor closes");
                expect(devices->getCurrentTrack() == midiTrack, "the devices keep the track they showed");
                selectionManager.deleteSelected();  // Delete finds nothing, and begins no step
                expect(undo.undo());
                TestHelpers::flushMessageQueue();
                midi = dynamic_cast<te::MidiClip*>(te::findClipForID(*edit, id));
                panel = findChild<ClipEditorPanel>(studio);
                noteEditor = panel != nullptr ? findDescendant<NoteEditorComponent>(*panel) : nullptr;
                expect(midi != nullptr && noteEditor != nullptr && noteEditor->getTrackNotes() != nullptr,
                       "the clip back, the editor shows its notes again");
                if (midi == nullptr || noteEditor == nullptr || noteEditor->getTrackNotes() == nullptr)
                    return;
                expectEquals((int) noteEditor->getTrackNotes()->getNotes().size(), 1);
                expect(noteEditor->getTrackNotes()->getSelectedNotes().empty() && selectionManager.getNumObjectsSelected() == 0,
                       "with none selected");
                expect(devices->getCurrentTrack() == midiTrack);
                closeEditor();
                TestHelpers::flushMessageQueue();
                undo.clearUndoHistory();
            }
            {
                // The Player draws a MIDI clip of a project made in Studio, and opens none
                EditComponent player(*edit, view, {.showEditingPanels = false, .autoFitTrackHeights = true});
                player.setSize(1000, 800);
                TestHelpers::flushMessageQueue();
                selectionManager.deselectAll();
                auto* midiBody = bodyOf(player, *midi);
                expect(midiBody != nullptr);
                if (midiBody == nullptr)
                    return;
                doubleClick(player, *midiBody);
                expect(isOpen({}), "without editing panels a double-click on a MIDI clip opens nothing");
                expect(findChild<ClipEditorPanel>(player) == nullptr && findDescendant<NoteEditorComponent>(player) == nullptr);
                expect(selectionManager.getNumObjectsSelected() == 0, "and selects nothing");
                view.clipEditorClip = midi->itemID;  // as a project saved by Studio with the clip open
                TestHelpers::flushMessageQueue();
                expect(findChild<ClipEditorPanel>(player) == nullptr, "nor does the id of an open MIDI clip show an editor");
                closeEditor();
            }
            expect(! undo.canUndo());
        }
    }

    /** The body of `clip` among the track rows under `parent`, or nullptr. */
    static ClipComponent* bodyOf(Component& parent, const te::Clip& clip) {
        for (auto* child : parent.getChildren()) {
            if (auto* body = dynamic_cast<ClipComponent*>(child); body != nullptr && &body->getClip() == &clip)
                return body;
            if (auto* body = bodyOf(*child, clip))
                return body;
        }
        return nullptr;
    }

    /** Presses and keys that JUCE itself routes to the note editor, from a window on the desktop: where there
        is a display, and the window gets them. `studio` has a MIDI clip open in `noteEditor`, with one note.

        CI's Linux job runs the tests without a display, so this runs on its macOS and Windows runners, and
        here under xvfb-run. That a press gives the editor the keyboard focus, and that a key goes through the
        window to it and past it, is said nowhere else: the tests without a window call keyPressed themselves. */
    void runNoteEditorWindowTests(EditComponent& studio, EditViewState& view, NoteEditorComponent& noteEditor) {
        if (Desktop::getInstance().getDisplays().getPrimaryDisplay() == nullptr) {
            logMessage("no display: skipping");
            return;
        }
        auto* panel = findChild<ClipEditorPanel>(studio);
        auto* line = panel != nullptr ? findChild<PlayheadComponent>(*panel) : nullptr;
        auto* notes = noteEditor.getTrackNotes();
        expect(line != nullptr && notes != nullptr && notes->getNotes().size() == 1);
        if (line == nullptr || notes == nullptr || notes->getNotes().size() != 1)
            return;
        auto& transport = view.edit.getTransport();
        auto& undo = view.edit.getUndoManager();
        auto& selection = view.selectionManager;
        const auto note = notes->getNotes().front();
        const auto inStudio = [&](Point<float> inEditor) { return studio.getLocalPoint(&noteEditor, inEditor.roundToInt()); };
        // Clicks seconds apart, so that two pairs at one place are not a triple click
        int64 time = Time::currentTimeMillis();
        const auto click = [&](Point<int> pos, bool again = false) {
            time += again ? 0 : 5000;
            clickThroughWindow(studio, pos, time);
        };
        // Stands where the app's window has its commands' keys: after everything the focus is in
        struct Keys : KeyListener
        {
            bool keyPressed(const KeyPress& key, Component*) override {
                got.add(key);
                return true;
            }
            Array<KeyPress> got;
        } keys;

        selection.deselectAll();
        const auto middle = note.time.getStart() + note.time.getLength() / 2.0;
        transport.setPosition(middle);  // the playhead's line crosses the note
        studio.addToDesktop(0);
        studio.setTopLeftPosition(60, 80);  // clear of a menu bar
        studio.setVisible(true);
        studio.addKeyListener(&keys);
        const ScopeGuard offDesktop {[&] {
            studio.removeKeyListener(&keys);
            studio.removeFromDesktop();
            studio.setVisible(false);
            studio.setTopLeftPosition(0, 0);
        }};

        // A note under the playhead's line: the press is the note's, and the tune plays on
        const auto bounds = noteEditor.getNoteBounds(note);
        const auto onNote = inStudio(bounds.getCentre());
        const auto onLane = onNote.translated(0, 2 * MidiPitchAxis::defaultKeyHeight);
        expect(studio.getComponentAt(onNote) == &noteEditor, "the note takes a press on the line");
        expect(studio.getComponentAt(onLane) == &noteEditor, "and beside the note the lane does");
        // Whether a window can have the keyboard focus here at all: asked before the press that is to give it
        // to the editor
        auto* peer = studio.getPeer();
        if (peer != nullptr)
            peer->grabFocus();
        const bool focusable = peer != nullptr && peer->isFocused();
        expect(! noteEditor.hasKeyboardFocus(false));
        time += 5000;
        if (! windowGetsClicks(studio, time)) {
            logMessage("the window got no click (it is behind another?): skipping");
            return;
        }
        transport.play(false);
        click(onNote);
        expectEquals((int) notes->getSelectedNotes().size(), 1, "the click selects the note");
        expect(transport.isPlaying() && ! transport.isUserDragging(), "a click on a note under the line: the tune plays on");
        transport.stop(false, false);
        transport.setPosition(middle);

        // The focus is the editor's after the press, and the keys it has no use for reach the window
        const bool focused = focusable && noteEditor.hasKeyboardFocus(false);
        if (! focusable) {
            logMessage("the window has no keyboard focus here: skipping the keys");
        } else {
            expect(focused, "the press gave the note editor the keyboard focus");
            const Array<KeyPress> sent {KeyPress(KeyPress::spaceKey), KeyPress(KeyPress::deleteKey),
                                        KeyPress(KeyPress::backspaceKey),
                                        KeyPress(KeyPress::leftKey, ModifierKeys::commandModifier, 0),
                                        KeyPress('z', ModifierKeys::commandModifier, 0), KeyPress(KeyPress::escapeKey)};
            for (const auto& key : sent)
                peer->handleKeyPress(key);
            expect(keys.got == sent, "with the focus on the notes, the commands' keys go on to the window: "
                                         + String(keys.got.size()) + " of " + String(sent.size()));
            expectEquals((int) notes->getSelectedNotes().size(), 1, "and change nothing here");
            keys.got.clear();

            // An arrow key is the editor's while a note is selected, and moves it; with none selected it goes on
            // to the window too
            const int keyBefore = notes->getNotes().front().key;
            peer->handleKeyPress(KeyPress(KeyPress::upKey));
            expect(keys.got.isEmpty(), "an arrow with a note selected is the editor's");
            expectEquals(notes->getNotes().front().key, keyBefore + 1, "and moves the note");
            expectEquals(undo.getUndoDescription(), String("Move Notes"));
            expect(undo.undo() && ! undo.canUndo(), "one undo step");
            notes->deselectAll();
            const Array<KeyPress> arrows {KeyPress(KeyPress::upKey), KeyPress(KeyPress::leftKey),
                                          KeyPress(KeyPress::rightKey, ModifierKeys::shiftModifier, 0)};
            for (const auto& key : arrows)
                peer->handleKeyPress(key);
            expect(keys.got == arrows, "with no note selected the arrows go on to the window");
            expectEquals(notes->getNotes().front().key, keyBefore);
            keys.got.clear();
        }

        // A rectangle dragged from an empty lane over the note; Esc gives it up, and is not the window's then
        selection.deselectAll();
        // From the lane over the note's start to the one under its end, clear of the playhead's line
        const auto from = inStudio(bounds.getTopLeft().translated(8.0f, -18.0f));
        const auto to = inStudio(bounds.getBottomRight().translated(-4.0f, 18.0f));
        expect(studio.getComponentAt(from) == &noteEditor);
        time += 5000;
        mouseThroughWindow(studio, from, ModifierKeys::leftButtonModifier, time);
        mouseThroughWindow(studio, to, ModifierKeys::leftButtonModifier, time + 100);
        expect(notes->getSelectedNotes().empty() && selection.getNumObjectsSelected() == 0, "dragged, nothing is selected yet");
        if (focused) {
            peer->handleKeyPress(KeyPress(KeyPress::escapeKey));
            expect(keys.got.isEmpty(), "Esc with the button down is the editor's");
            mouseThroughWindow(studio, to, {}, time + 200);
            expect(notes->getSelectedNotes().empty(), "and the rectangle it gave up selects nothing");
            time += 5000;
            mouseThroughWindow(studio, from, ModifierKeys::leftButtonModifier, time);
            mouseThroughWindow(studio, to, ModifierKeys::leftButtonModifier, time + 100);
        }
        mouseThroughWindow(studio, to, {}, time + 200);
        expectEquals((int) notes->getSelectedNotes().size(), 1, "let go, the note in the rectangle is selected");
        expect(std::abs((transport.getPosition() - middle).inSeconds()) < 1.0e-6, "and the playhead stayed");

        // A click on an empty lane moves the playhead under the pointer, where the next press is the lane's too:
        // a rectangle starts there
        view.setSnapPlayheadToGrid(false);
        const auto lane = onLane.translated(30, 0);
        expect(studio.getComponentAt(lane) == &noteEditor);
        click(lane);
        expect(notes->getSelectedNotes().empty(), "a click on an empty lane clears the selection");
        expect(std::abs(panel->getX() + line->getX() + roundToInt(panel->getZoom().timeToX(transport.getPosition())) - lane.x) <= 1,
               "and moves the playhead there");
        expect(studio.getComponentAt(lane) == &noteEditor, "under the line the lane has the press");
        time += 5000;
        mouseThroughWindow(studio, lane, ModifierKeys::leftButtonModifier, time);
        mouseThroughWindow(studio, inStudio(bounds.getCentre()), ModifierKeys::leftButtonModifier, time + 100);
        expect(! transport.isUserDragging(), "a drag from the line scrubs nothing");
        mouseThroughWindow(studio, inStudio(bounds.getCentre()), {}, time + 200);
        expectEquals((int) notes->getSelectedNotes().size(), 1, "and its rectangle selects the note");
        notes->deselectAll();
        view.setSnapPlayheadToGrid(true);

        // A double-click on the note under the line deletes it
        transport.setPosition(middle);
        expect(studio.getComponentAt(onNote) == &noteEditor);
        click(onNote);
        click(onNote, true);
        TestHelpers::flushMessageQueue();
        expect(notes->getNotes().empty(), "a double-click on a note under the line deletes it");
        expectEquals(undo.getUndoDescription(), String("Delete Notes"));
        expect(undo.undo());
        TestHelpers::flushMessageQueue();
        expectEquals((int) notes->getNotes().size(), 1, "one undo step");
        expect(! undo.canUndo());

        // A double-click on an empty lane adds a note. Its first click moves the playhead: off the grid the
        // line is under the pointer then, and leaves the second click to the lane; on the grid the line may
        // stand beside the pointer
        for (const bool onGrid : {false, true}) {
            const String where = onGrid ? ", the playhead on the grid" : ", the playhead's line under the pointer";
            view.setSnapPlayheadToGrid(onGrid);
            transport.setPosition(middle);
            click(lane);
            expect(studio.getComponentAt(lane) == &noteEditor);
            transport.play(false);
            click(lane, true);
            expect(transport.isPlaying() && ! transport.isUserDragging(), "the second click scrubs nothing" + where);
            transport.stop(false, false);
            TestHelpers::flushMessageQueue();
            expectEquals((int) notes->getNotes().size(), 2, "a double-click on an empty lane adds a note" + where);
            expectEquals(undo.getUndoDescription(), String("Add Note"));
            expectEquals((int) notes->getSelectedNotes().size(), 1, "which is selected alone");
            expect(undo.undo());
            TestHelpers::flushMessageQueue();
            expectEquals((int) notes->getNotes().size(), 1, "one undo step");
            expect(! undo.canUndo());
        }
        view.setSnapPlayheadToGrid(true);
        transport.setPosition(middle);

        // The cursor over the note's end is the one for resizing. A drag from the note moves it and one from
        // its end changes its length, when the button is let go; Esc gives either up
        const auto row = [&] { return notes->getNotes().front(); };
        const auto grab = inStudio(bounds.getTopLeft().translated(4.0f, 6.0f));
        const auto onEnd = inStudio(bounds.getTopRight().translated(-3.0f, 6.0f));
        expect(bounds.getWidth() > 60.0f && studio.getComponentAt(grab) == &noteEditor && studio.getComponentAt(onEnd) == &noteEditor);
        time += 5000;
        mouseThroughWindow(studio, onEnd, {}, time);
        expect(noteEditor.getMouseCursor() == MouseCursor::LeftRightResizeCursor, "over a note's end the cursor is the one for resizing");
        mouseThroughWindow(studio, grab, {}, time + 50);
        expect(noteEditor.getMouseCursor() == MouseCursor::NormalCursor, "and over the rest of the note the usual one");

        const int key = row().key;
        const double length = row().beats.getLength().inBeats();
        const auto twoLanesUp = grab.translated(0, -2 * MidiPitchAxis::defaultKeyHeight);
        const auto longer = onEnd.translated(50, 0);
        // Pressed and dragged, with the button still down
        const auto dragThroughWindow = [&](Point<int> pressAt, Point<int> dragTo) {
            time += 5000;
            mouseThroughWindow(studio, pressAt, ModifierKeys::leftButtonModifier, time);
            mouseThroughWindow(studio, dragTo, ModifierKeys::leftButtonModifier, time + 100);
        };
        dragThroughWindow(grab, twoLanesUp);
        expect(row().key == key && ! undo.canUndo(), "dragged, nothing is written");
        if (focused) {
            peer->handleKeyPress(KeyPress(KeyPress::escapeKey));
            expect(keys.got.isEmpty(), "Esc with a note dragged is the editor's");
            mouseThroughWindow(studio, twoLanesUp, {}, time + 200);
            expect(row().key == key && ! undo.canUndo(), "and the drag it gave up moves nothing");
            dragThroughWindow(grab, twoLanesUp);
        }
        mouseThroughWindow(studio, twoLanesUp, {}, time + 200);
        expectEquals(row().key, key + 2, "let go, the note is on the key of the lane it was dragged to");
        expectEquals(undo.getUndoDescription(), String("Move Notes"));
        expect(undo.undo());
        expect(row().key == key && ! undo.canUndo(), "one undo step");

        dragThroughWindow(onEnd, longer);
        expect(row().beats.getLength().inBeats() < length + 1.0e-9 && ! undo.canUndo(), "an end dragged writes nothing either");
        mouseThroughWindow(studio, longer, {}, time + 200);
        expectGreaterThan(row().beats.getLength().inBeats(), length + 1.0e-9, "let go, the note is longer");
        expect(row().key == key, "on its key");
        expectEquals(undo.getUndoDescription(), String("Resize Notes"));
        expect(undo.undo());
        expect(row().beats.getLength().inBeats() < length + 1.0e-9 && ! undo.canUndo(), "one undo step");
        TestHelpers::flushMessageQueue();

        // The velocity lane under the notes. A click on a bar selects the bar's note, under the playhead's
        // line too, and the keys are the note editor's after it: an arrow key moves the note, Delete goes on
        // to its command, and Esc with the button down on a bar gives that press up
        auto* velocityLane = findChild<VelocityLaneComponent>(*panel);
        expect(velocityLane != nullptr && velocityLane->getHeight() > 0, "the lane shows under the notes");
        if (velocityLane == nullptr || velocityLane->getHeight() == 0)
            return;
        notes->deselectAll();
        transport.setPosition(row().time.getStart());  // the line on the note's bar
        const int velocity = row().velocity;
        expect(velocity > 30, "a velocity with room under it");
        const auto bar = velocityLane->getBarBounds(row());
        const auto onBar = studio.getLocalPoint(velocityLane, Point<int>(roundToInt(bar.getX()) + 1, 12));
        expect(studio.getComponentAt(onBar) == velocityLane, "the lane takes a press on the line");
        Component::unfocusAllComponents();
        expect(! noteEditor.hasKeyboardFocus(false));
        transport.play(false);
        click(onBar);
        expect(notes->getSelectedNotes() == std::vector<ValueTree> {row().state}, "a click on a bar selects its note");
        expect(transport.isPlaying() && ! transport.isUserDragging(), "and the tune plays on");
        transport.stop(false, false);
        transport.setPosition(row().time.getStart());
        if (focusable) {
            expect(noteEditor.hasKeyboardFocus(false) && ! velocityLane->hasKeyboardFocus(true),
                   "the press on the lane gave the note editor the keyboard focus");
            peer->handleKeyPress(KeyPress(KeyPress::upKey));
            expect(keys.got.isEmpty() && row().key == key + 1, "an arrow key moves the note of the bar");
            expect(undo.undo() && ! undo.canUndo());
            peer->handleKeyPress(KeyPress(KeyPress::deleteKey));
            expect(keys.got == Array<KeyPress> {KeyPress(KeyPress::deleteKey)}, "Delete goes on to the window, for its command");
            keys.got.clear();
            selection.deleteSelected();  // what the command does
            TestHelpers::flushMessageQueue();
            expect(notes->getNotes().empty(), "which deletes the note of the bar");
            expect(undo.undo());
            TestHelpers::flushMessageQueue();
            expect(notes->getNotes().size() == 1 && ! undo.canUndo());

            notes->deselectAll();
            time += 5000;
            mouseThroughWindow(studio, onBar, ModifierKeys::leftButtonModifier, time);
            expectEquals((int) notes->getSelectedNotes().size(), 1);
            peer->handleKeyPress(KeyPress(KeyPress::escapeKey));
            expect(keys.got.isEmpty(), "Esc with the button down on a bar is the lane's: the panel gives it the key");
            mouseThroughWindow(studio, onBar, {}, time + 200);
            peer->handleKeyPress(KeyPress(KeyPress::escapeKey));
            expect(keys.got == Array<KeyPress> {KeyPress(KeyPress::escapeKey)}, "and with no button down it goes on to the window");
            keys.got.clear();

            // A bar dragged down, and the drag given up
            dragThroughWindow(onBar, onBar.translated(0, 10));
            expectEquals(velocityLane->getLabelText(), String(velocity - 26), "dragged, the lane reads what the drag asks for");
            peer->handleKeyPress(KeyPress(KeyPress::escapeKey));
            expect(keys.got.isEmpty(), "Esc with a bar dragged is the lane's");
            mouseThroughWindow(studio, onBar.translated(0, 10), {}, time + 200);
            expect(row().velocity == velocity && ! undo.canUndo(), "and the drag it gave up changes nothing");
        }
        // A bar dragged 10 px down the lane: its note is 26 units of velocity quieter when the button is let go
        dragThroughWindow(onBar, onBar.translated(0, 10));
        expect(row().velocity == velocity && ! undo.canUndo(), "dragged, nothing is written");
        mouseThroughWindow(studio, onBar.translated(0, 10), {}, time + 200);
        expectEquals(row().velocity, velocity - 26, "let go, the velocity is changed");
        expectEquals(undo.getUndoDescription(), String("Change Velocity"));
        expect(undo.undo());
        expect(row().velocity == velocity && ! undo.canUndo(), "one undo step");
        // Two clicks on a bar are two clicks: no note is deleted, as by two on the note, nor added
        click(onBar);
        click(onBar, true);
        TestHelpers::flushMessageQueue();
        expect(notes->getNotes().size() == 1 && ! undo.canUndo(), "a double-click on a bar adds no note and deletes none");
        notes->deselectAll();
        TestHelpers::flushMessageQueue();
    }

    /** Clicks that JUCE itself routes, from a window on the desktop: where there is a display, and the window
        gets them. `studio` shows `openable`, a PSG clip at 0 s, which the clip editor can open. */
    void runWindowClickTests(EditComponent& studio, EditViewState& view, te::Clip& openable) {
        if (Desktop::getInstance().getDisplays().getPrimaryDisplay() == nullptr) {
            logMessage("no display: skipping");
            return;
        }
        auto& transport = view.edit.getTransport();
        auto& selection = view.selectionManager;
        auto* clip = &openable;
        const auto isOpen = [&] { return view.clipEditorClip.get() == openable.itemID; };
        const auto closeEditor = [&] {
            view.clipEditorClip = te::EditItemID();
            TestHelpers::flushMessageQueue();
        };
        // Clicks seconds apart, so that two pairs at one place are not a triple click
        int64 time = Time::currentTimeMillis();
        const auto click = [&](Point<int> pos, bool again = false) {
            time += again ? 0 : 5000;
            clickThroughWindow(studio, pos, time);
        };
        const auto inStudio = [&](Component& c, Point<int> pos) { return studio.getLocalPoint(&c, pos); };
        const auto playheadX = [&] {
            return findChild<RulerComponent>(studio)->getX() + roundToInt(view.zoom.timeToX(transport.getPosition()));
        };
        const auto playheadIsAt = [&](te::TimePosition time_) {
            return std::abs((transport.getPosition() - time_).inSeconds()) < 1.0e-6;
        };

        selection.deselectAll();
        transport.setPosition(3_tp);  // away from the clip
        studio.addToDesktop(0);
        studio.setTopLeftPosition(60, 80);  // clear of a menu bar
        studio.setVisible(true);
        const ScopeGuard offDesktop {[&] {
            studio.removeFromDesktop();
            studio.setVisible(false);
            studio.setTopLeftPosition(0, 0);
        }};
        auto* header = findDescendant<PsgClipHeader>(studio);
        auto* body = findDescendant<PsgClipComponent>(studio);
        expect(header != nullptr && body != nullptr);
        if (header == nullptr || body == nullptr)
            return;

        time += 5000;
        if (! windowGetsClicks(studio, time)) {
            logMessage("the window got no click (it is behind another?): skipping");
            return;
        }

        // The header: a click selects the clip and leaves the playhead; a second opens the clip
        const auto onHeader = inStudio(*header, {30, 9});
        click(onHeader);
        expect(selection.isSelected(clip), "one click selects the clip");
        expect(! isOpen(), "one click opens nothing");
        expect(playheadIsAt(3_tp), "a click on the header leaves the playhead");
        click(onHeader, true);
        TestHelpers::flushMessageQueue();
        expect(isOpen(), "a double-click on the header");
        expect(selection.isSelected(clip) && playheadIsAt(3_tp));
        closeEditor();
        selection.deselectAll();

        // The body, snapping to a grid line the pointer is not on: both clicks are the clip's
        view.setSnapPlayheadToGrid(true);
        TimelineGrid grid(view);
        const int bodyLeft = body->getX();  // in its track, where x is the timeline's
        const auto distanceToLine = [&](int x) {
            return std::abs(roundToInt(view.zoom.timeToX(grid.playheadTimeAtX(bodyLeft + x, {}))) - (bodyLeft + x));
        };
        int x = 8;
        while (x < body->getWidth() - 8 && distanceToLine(x) < 6)
            ++x;
        expect(distanceToLine(x) >= 6, "the grid has a gap to click in");
        auto onBody = inStudio(*body, {x, 20});
        const auto snapped = grid.playheadTimeAtX(bodyLeft + x, {});
        click(onBody);
        expect(playheadIsAt(snapped), "a click on the body moves the playhead, to the grid");
        expect(! isOpen() && ! selection.isSelected(clip), "and neither opens nor selects");
        click(onBody, true);
        TestHelpers::flushMessageQueue();
        expect(isOpen(), "a double-click on the body");
        expect(playheadIsAt(snapped), "leaves the playhead where the first click put it");
        expect(selection.isSelected(clip), "and selects the clip it opens");
        closeEditor();
        selection.deselectAll();

        // The body without snapping: the first click brings the playhead under the pointer, and the second
        // click is the playhead's
        view.setSnapPlayheadToGrid(false);
        transport.setPosition(3_tp);
        onBody.x += 30;
        click(onBody);
        expect(std::abs(playheadX() - onBody.x) <= 3, "the playhead is under the pointer");
        expect(studio.getComponentAt(onBody) == findChild<PlayheadComponent>(studio), "and takes the next click");
        const auto sought = transport.getPosition();
        expect(! isOpen());
        click(onBody, true);
        TestHelpers::flushMessageQueue();
        expect(isOpen(), "a double-click on the body, the second on the playhead");
        expect(playheadIsAt(sought));
        expect(selection.isSelected(clip));

        // The same while the tune plays: the press on the playhead's line is the double-click's, and play goes on
        closeEditor();
        selection.deselectAll();
        onBody.x += 30;
        transport.play(false);
        click(onBody);
        expect(transport.isPlaying(), "a click in a clip's body moves the playhead of a playing tune");
        expect(studio.getComponentAt(onBody) == findChild<PlayheadComponent>(studio), "under the pointer");
        click(onBody, true);
        TestHelpers::flushMessageQueue();
        expect(isOpen(), "a double-click on the body while playing");
        expect(transport.isPlaying(), "and the tune plays on");
        transport.stop(false, false);
        view.setSnapPlayheadToGrid(true);

        // The divider above the open editor: pressed, moved and released, it resizes the editor
        auto* divider = findChild<ClipEditorDivider>(studio);
        auto* panel = findChild<ClipEditorPanel>(studio);
        expect(divider != nullptr && panel != nullptr);
        if (divider == nullptr || panel == nullptr)
            return;
        const int before = view.clipEditorHeight.get();
        expectEquals(panel->getHeight(), before);
        const auto grip = divider->getBounds().getCentre();
        time += 5000;
        mouseThroughWindow(studio, grip, ModifierKeys::leftButtonModifier, time);
        expectEquals(view.clipEditorHeight.get(), before, "a press changes nothing");
        mouseThroughWindow(studio, grip.translated(0, -20), ModifierKeys::leftButtonModifier, time + 100);
        TestHelpers::flushMessageQueue();  // the strip is laid out again before the next move, as in the app
        expectEquals(view.clipEditorHeight.get(), before + 20, "dragged up, the editor is taller");
        expectEquals(divider->getBounds().getCentreY(), grip.y - 20, "the strip stays under the pointer");
        mouseThroughWindow(studio, grip.translated(0, -40), ModifierKeys::leftButtonModifier, time + 200);
        TestHelpers::flushMessageQueue();
        expectEquals(view.clipEditorHeight.get(), before + 40, "by as much as the pointer went, however many moves it took");
        expectEquals(panel->getHeight(), before + 40);
        expectEquals(divider->getBounds().getCentreY(), grip.y - 40);
        mouseThroughWindow(studio, grip.translated(0, -40), {}, time + 300);
        TestHelpers::flushMessageQueue();
        expectEquals(view.clipEditorHeight.get(), before + 40, "and stays so after the release");
        view.clipEditorHeight = before;
        TestHelpers::flushMessageQueue();
    }

    void runAddMidiClipTests(te::Engine& engine) {
        beginTest("Add > MIDI Clip opens the new clip in the clip editor, selected, with all of it in view");
        auto edit = te::Edit::createSingleTrackEdit(engine);
        auto* track = te::getAudioTracks(*edit)[0];
        te::SelectionManager selectionManager(engine);
        EditViewState view(*edit, selectionManager);
        EditComponent studio(*edit, view, {});
        studio.setSize(1000, 800);
        TestHelpers::flushMessageQueue();
        auto& undo = edit->getUndoManager();
        auto& transport = edit->getTransport();
        undo.clearUndoHistory();

        // Four bars from the playhead on the selected track: 8 s at 120 bpm
        transport.setPosition(te::TimePosition::fromSeconds(8.0));
        selectionManager.selectOnly(track);
        const auto first = ClipEditor::addMidiClip(view);
        TestHelpers::flushMessageQueue();
        expect(first != nullptr && track->getClips().size() == 1, "the command's clip");
        if (first == nullptr)
            return;
        expect(view.clipEditorClip.get() == first->itemID, "is the open one");
        expect(selectionManager.isSelected(first.get()) && selectionManager.getNumObjectsSelected() == 1, "and the selected one");
        auto* panel = findChild<ClipEditorPanel>(studio);
        expect(panel != nullptr && panel->isVisible() && findDescendant<NoteEditorComponent>(studio) != nullptr,
               "in the clip editor, on its lanes");
        if (panel == nullptr)
            return;
        expect(! view.clipEditorFitRequested, "what was asked of the editor is done");

        // The editor has a view by now, of the first clip. A clip added elsewhere is fitted all the same: its
        // start and its end 16 px in from the edges of the editor's time axis
        const auto inView = [&](te::TimeRange extent) {
            const auto& zoom = panel->getZoom();
            return std::abs(zoom.timeToX(extent.getStart()) - (float) ClipEditorPanel::fitMargin) < 1.0f
                   && std::abs(zoom.timeToX(extent.getEnd()) - (float) (zoom.getViewWidthPx() - ClipEditorPanel::fitMargin)) < 1.0f;
        };
        expect(inView(first->getEditTimeRange()), "all of it in the editor's view");
        transport.setPosition(te::TimePosition::fromSeconds(32.0));
        selectionManager.selectOnly(track);
        const auto second = ClipEditor::addMidiClip(view);
        TestHelpers::flushMessageQueue();
        expect(second != nullptr && second != first);
        if (second == nullptr)
            return;
        expectWithinAbsoluteError(second->getPosition().getStart().inSeconds(), 32.0, 1.0e-6);
        expect(view.clipEditorClip.get() == second->itemID && selectionManager.isSelected(second.get()));
        expect(findChild<ClipEditorPanel>(studio) == panel, "the next one, in the editor that is open");
        expect(inView(second->getEditTimeRange()), "which goes to it");
        expect(! inView(first->getEditTimeRange()));

        // One step to undo, which takes the clip and closes its editor
        expectEquals(undo.getUndoDescription(), String("Add MIDI Clip"));
        expect(undo.undo());
        TestHelpers::flushMessageQueue();
        expectEquals(track->getClips().size(), 1);
        expect(findChild<ClipEditorPanel>(studio) == nullptr, "undone, the clip and its editor go");
        expectEquals(undo.getUndoDescription(), String("Add MIDI Clip"), "the first clip's step is the next");

        // Where no clip is added nothing opens: the first clip is in the way at the playhead
        transport.setPosition(te::TimePosition::fromSeconds(10.0));
        selectionManager.selectOnly(track);
        expect(! Helpers::canAddMidiClip(*edit, selectionManager));
        const auto open = view.clipEditorClip.get();
        expect(ClipEditor::addMidiClip(view) == nullptr);
        TestHelpers::flushMessageQueue();
        expect(view.clipEditorClip.get() == open && ! view.clipEditorFitRequested && selectionManager.isSelected(track));
        expectEquals(track->getClips().size(), 1);
    }

    void runLoopLinesTests(te::Engine& engine) {
        auto edit = te::Edit::createSingleTrackEdit(engine);
        te::getAudioTracks(*edit)[0]->insertMIDIClip({0_tp, 10_tp}, nullptr);
        te::SelectionManager selectionManager(engine);
        EditViewState view(*edit, selectionManager);
        EditComponent component(*edit, view, {.showEditingPanels = false, .autoFitTrackHeights = true});
        component.setSize(view.getTrackHeaderWidth() + 1000, 300);
        TestHelpers::flushMessageQueue();
        auto& transport = edit->getTransport();
        transport.setLoopRange({2_tp, 4_tp});
        transport.looping = false;
        view.zoom.setRange({0_tp, 10_td});

        auto* lines = findChild<LoopLinesComponent>(component);
        auto* ruler = findChild<RulerComponent>(component);
        auto* tracks = findChild<Viewport>(component);

        beginTest("Loop lines run down the tracks, under the ruler's loop strip");
        expect(lines != nullptr && lines->isVisible());
        expectEquals(lines->getX(), ruler->getX());
        expectEquals(lines->getRight(), ruler->getRight());
        expectEquals(lines->getY(), ruler->getBottom());
        expectEquals(lines->getBottom(), tracks->getBottom());

        beginTest("A line at each end of the loop range, over the clips: grey, and in the loop's colour while looping");
        const auto pixelAt = [&](te::TimePosition time) {  // of the whole view, as drawn
            return component.createComponentSnapshot(component.getLocalBounds(), false, 1.0f)
                .getPixelAt(lines->getX() + roundToInt(view.zoom.timeToX(time)), lines->getBounds().getCentreY());
        };
        const auto isLine = [](Colour c) {
            return c == Colors::Timeline::loopEndOn || c == Colors::Timeline::loopEndOff;
        };
        expect(pixelAt(2_tp) == Colors::Timeline::loopEndOff);
        expect(pixelAt(4_tp) == Colors::Timeline::loopEndOff);
        expect(! isLine(pixelAt(3_tp)), "nothing between them");
        transport.looping = true;
        expect(pixelAt(2_tp) == Colors::Timeline::loopEndOn);
        expect(pixelAt(4_tp) == Colors::Timeline::loopEndOn);
        transport.setLoopRange({2_tp, 6_tp});
        expect(pixelAt(6_tp) == Colors::Timeline::loopEndOn && ! isLine(pixelAt(4_tp)), "they follow the range");

        beginTest("The loop strip on the ruler ends on the pixels of the loop lines, not beside them");
        {
            // Ends between grid lines, so no tick is drawn over them, and between pixels
            const auto start = te::TimePosition::fromSeconds(2.033), end = te::TimePosition::fromSeconds(4.067);
            transport.setLoopRange({start, end});
            const auto image = component.createComponentSnapshot(component.getLocalBounds(), false, 1.0f);
            const int startX = lines->getX() + roundToInt(view.zoom.timeToX(start));
            const int endX = lines->getX() + roundToInt(view.zoom.timeToX(end));
            const int strip = ruler->getY() + ruler->getHeight() * 3 / 4, tracksY = lines->getBounds().getCentreY();
            expect(image.getPixelAt(startX, tracksY) == Colors::Timeline::loopEndOn, "the start line");
            expect(image.getPixelAt(startX, strip) == Colors::Timeline::loopEndOn, "the strip starts on its pixel");
            expect(image.getPixelAt(startX - 1, strip) == Colors::Theme::background, "and not before it");
            expect(image.getPixelAt(endX, tracksY) == Colors::Timeline::loopEndOn, "the end line");
            expect(image.getPixelAt(endX, strip) == Colors::Timeline::loopEndOn, "the strip ends on its pixel");
            expect(image.getPixelAt(endX + 1, strip) == Colors::Theme::background, "and not after it");
        }

        auto* playhead = findChild<PlayheadComponent>(component);

        beginTest("The playhead line is grabbed on the upper ruler and the tracks, but not on the loop strip");
        {
            // Where a click puts it, so the second click of a double-click on the strip is the ruler's too,
            // and so is a press on a loop edge the line is on
            component.setVisible(true);  // getComponentAt finds nothing in a hidden component
            transport.setPosition(3_tp);
            view.zoom.setRange({1_tp, 8_td});
            TestHelpers::flushMessageQueue();
            const int x = ruler->getX() + roundToInt(view.zoom.timeToX(3_tp));
            const int upperHalf = ruler->getY() + ruler->getHeight() / 4;
            const int strip = ruler->getY() + ruler->getHeight() * 3 / 4;
            expect(component.getComponentAt(x, upperHalf) == playhead, "upper half of the ruler");
            expect(component.getComponentAt(x, strip) == ruler, "loop strip");
            expect(component.getComponentAt(x, lines->getBounds().getCentreY()) == playhead, "tracks");
        }

        beginTest("The loop lines let the mouse through, and the playhead line still passes a swipe to the tracks");
        const auto overTracks = lines->getBounds().getCentre();
        expect(component.getComponentAt(overTracks) != lines);
        const auto onPlayhead = playhead->getLocalPoint(&component, overTracks).toFloat();
        view.zoom.setRange({4_tp, 2_td});
        playhead->mouseWheelMove(mouseEventFor(*playhead, onPlayhead, onPlayhead), wheel(0.5f, 0.0f));
        expect(view.zoom.getStart() != 4_tp, "the timeline scrolled");
    }

    void runVizModeTests(te::Engine& engine) {
        beginTest("Viz mode: no ruler or scrollbar, and each track row ends in its chip's scopes");
        auto edit = te::Edit::createSingleTrackEdit(engine);
        auto* track = te::getAudioTracks(*edit)[0];
        Helpers::ensureAYPluginOnTrack(*track);
        track->insertMIDIClip({te::TimePosition(), te::TimeDuration::fromSeconds(1.0)}, nullptr);
        te::SelectionManager selectionManager(engine);
        EditViewState vizView(*edit, selectionManager);
        vizView.showAsPlayer(true, {});
        EditComponent viz(*edit, vizView, {.showEditingPanels = false, .autoFitTrackHeights = true});
        viz.setSize(1000, 400);
        TestHelpers::flushMessageQueue();

        expect(! findChild<RulerComponent>(viz)->isVisible(), "no ruler");
        expect(! findChild<LoopLinesComponent>(viz)->isVisible(), "no loop lines");
        expect(! findChild<ScrollBar>(viz)->isVisible(), "no scrollbar");
        expect(findChild<Viewport>(viz)->getBounds() == viz.getLocalBounds(), "the tracks fill the view");
        auto* row = findDescendant<TrackRowComponent>(viz);
        expect(row != nullptr && dynamic_cast<uZX::AYScopes*>(row->footer.get()) != nullptr, "scopes");
        expect(findDescendant<uZX::AYPluginUI>(viz) == nullptr, "no chip controls");

        vizView.vizScopesWidth = 400;  // what dragging the gap before the scopes does
        TestHelpers::flushMessageQueue();
        if (row != nullptr && row->footer != nullptr) {
            expectEquals(row->body.getRight(), row->getWidth() - 400, "the notes end where the scopes' column starts");
            expectEquals(row->footer->getX(), row->getWidth() - 400 + TrackRowComponent::footerPadding.getLeft(),
                         "the scopes start after the gap");
        }

        beginTest("Viz mode leaves out tracks without clips, and shows one once it gets a clip");
        {
            auto* empty = edit->insertNewAudioTrack(te::TrackInsertPoint::getEndOfTracks(*edit), nullptr).get();
            TestHelpers::flushMessageQueue();
            expectEquals(countDescendants<TrackRowComponent>(viz), 1, "the empty track is left out");
            EditViewState studioView(*edit, selectionManager);
            EditComponent studio(*edit, studioView, {});
            TestHelpers::flushMessageQueue();
            expectEquals(countDescendants<TrackRowComponent>(studio), 2, "outside Viz mode it is shown");
            empty->insertMIDIClip({te::TimePosition(), te::TimeDuration::fromSeconds(1.0)}, nullptr);
            TestHelpers::flushMessageQueue();
            expectEquals(countDescendants<TrackRowComponent>(viz), 2, "with a clip it is shown");
            edit->deleteTrack(empty);
            TestHelpers::flushMessageQueue();
        }

        beginTest("Viz mode showing the notes alone: no scopes and no gap, the notes fill the row");
        {
            EditViewState notesView(*edit, selectionManager);
            notesView.showAsPlayer(true, {VizOptions::Layout::notes});
            EditComponent notes(*edit, notesView, {.showEditingPanels = false, .autoFitTrackHeights = true});
            notes.setSize(1000, 400);
            TestHelpers::flushMessageQueue();
            auto* notesRow = findDescendant<TrackRowComponent>(notes);
            expect(notesRow != nullptr && notesRow->footer == nullptr, "no scopes");
            if (notesRow != nullptr)
                expectEquals(notesRow->body.getRight(), notesRow->getWidth(), "the notes reach the right edge");
            expect(findDescendant<TrackFooterOverlayComponent>(notes) == nullptr, "no gap to drag");
        }

        beginTest("Viz mode showing the scopes alone: they fill the row, with no notes, playhead or legend");
        {
            EditViewState scopesView(*edit, selectionManager);
            scopesView.showAsPlayer(true, {VizOptions::Layout::scopes});
            EditComponent scopes(*edit, scopesView, {.showEditingPanels = false, .autoFitTrackHeights = true});
            scopes.setSize(1000, 400);
            TestHelpers::flushMessageQueue();
            auto* scopesRow = findDescendant<TrackRowComponent>(scopes);
            expect(scopesRow != nullptr && scopesRow->footer != nullptr && ! scopesRow->body.isVisible(),
                   "scopes only");
            if (scopesRow != nullptr && scopesRow->footer != nullptr) {
                const auto& pad = TrackRowComponent::footerPadding;
                expectEquals(scopesRow->footer->getX(), pad.getLeft(), "from the left");
                expectEquals(scopesRow->footer->getRight(), scopesRow->getWidth() - pad.getRight(), "to the right");
            }
            expect(findDescendant<TrackFooterOverlayComponent>(scopes) == nullptr, "no gap to drag");
            expect(! findChild<PlayheadComponent>(scopes)->isVisible(), "no playhead");
            expect(findChild<PsgLegendComponent>(scopes) == nullptr, "no legend");
        }

        beginTest("Scopes side by side: under each row's notes, A | B | C, the notes across the whole width");
        {
            EditViewState bandView(*edit, selectionManager);
            bandView.showAsPlayer(true, {.scopes = VizOptions::Scopes::sideBySide});
            bandView.vizScopesShare = 40;
            EditComponent band(*edit, bandView, {.showEditingPanels = false, .autoFitTrackHeights = true});
            band.setSize(1000, 400);
            TestHelpers::flushMessageQueue();
            auto* bandRow = findDescendant<TrackRowComponent>(band);
            expect(bandRow != nullptr && bandRow->footer != nullptr, "scopes");
            if (bandRow != nullptr && bandRow->footer != nullptr) {
                expectEquals(bandRow->body.getRight(), bandRow->getWidth(), "the notes reach the right edge");
                expect(bandRow->footer->getY() > bandRow->body.getBottom(), "the scopes under the notes");
                expectEquals(bandRow->footer->getRight(), bandRow->getWidth() - 8, "apart from the window edge");
                const auto& scopes = bandRow->footer->getChildren();
                expect(scopes.size() == 3 && scopes[0]->getY() == scopes[2]->getY()
                           && scopes[0]->getRight() < scopes[1]->getX(), "A | B | C");

                const int scopesTop = bandRow->footer->getY();
                bandView.vizScopesShare = 60;  // what dragging the gap above the scopes does
                expect(bandRow->footer->getY() < scopesTop, "a bigger share raises the scopes");
            }
            expect(findDescendant<TrackFooterOverlayComponent>(band) == nullptr, "no column gap");
            expect(findChild<PlayheadComponent>(band)->getCoveredAreas != nullptr, "the playhead keeps off the scopes");
        }

        beginTest("Classic colours: the scopes are drawn on black");
        {
            EditViewState classicView(*edit, selectionManager);
            classicView.showAsPlayer(true, {VizOptions::Layout::scopes, VizOptions::Colours::classic});
            EditComponent classic(*edit, classicView, {.showEditingPanels = false, .autoFitTrackHeights = true});
            classic.setSize(1000, 400);
            TestHelpers::flushMessageQueue();
            auto* scope = findDescendant<uZX::WaveformDisplay>(classic);
            expect(scope != nullptr, "a scope");
            if (scope != nullptr) {
                const auto image = scope->createComponentSnapshot(scope->getLocalBounds(), true, 1.0f);
                const auto pixel = image.getPixelAt(image.getWidth() - 1, image.getHeight() - 1);
                expect(pixel == Colours::black, pixel.toDisplayString(true));
            }
        }
    }

    void runMinimumHeightTests(te::Engine& engine) {
        beginTest("Fitted rows share the height in proportion, none below its minimum");
        {
            using Heights = Array<int>;
            const auto fit = TracksContainerComponent::fitHeights;
            expect(fit({100, 300}, {50, 50}, 800) == Heights({200, 600}), "in proportion");
            expect(fit({100, 300}, {250, 250}, 600) == Heights({250, 350}), "held at the minimum");
            expect(fit({0, 0, 0}, {10, 10, 10}, 100) == Heights({33, 33, 34}), "the last takes the rounding");
        }

        beginTest("Player rows keep the AY panel's minimum height and scroll when the view is shorter");
        auto edit = te::Edit::createSingleTrackEdit(engine);
        edit->ensureNumberOfAudioTracks(2);
        for (auto* track : te::getAudioTracks(*edit))
            Helpers::ensureAYPluginOnTrack(*track);
        te::SelectionManager selectionManager(engine);
        EditViewState playerView(*edit, selectionManager);
        playerView.showHeaders = false;
        playerView.showFooters = true;
        EditComponent player(*edit, playerView, {.showEditingPanels = false, .autoFitTrackHeights = true});
        player.setSize(1000, 1000);
        TestHelpers::flushMessageQueue();

        auto* row = findDescendant<TrackRowComponent>(player);
        auto* devices = row != nullptr ? row->footer.get() : nullptr;
        expect(devices != nullptr);
        if (devices == nullptr)
            return;
        auto* chip = findDescendant<uZX::AYPluginUI>(*devices);
        expect(chip != nullptr && chip->getMinimumHeight() > 0);
        const int minimum = row->getMinimumHeight();
        expectEquals(minimum, chip->getMinimumHeight() + TrackRowComponent::playerDividerHeight,
                     "the chip at the track's full height, then the divider: the first of two rows");

        player.setSize(1000, 300);  // two rows can't fit
        TestHelpers::flushMessageQueue();
        auto* tracks = findChild<Viewport>(player);
        expect(tracks->getVerticalScrollBar().isVisible(), "tracks scroll");
        expect(row->getHeight() >= minimum, "rows keep their minimum");
        expectEquals(findChild<RulerComponent>(player)->getRight(),
                     1000 - EditViewState::footerWidth - player.getLookAndFeel().getDefaultScrollbarWidth(),
                     "the scrollbar takes the right edge from the timeline");

        player.setSize(1000, 1000);
        TestHelpers::flushMessageQueue();
        expect(! tracks->getVerticalScrollBar().isVisible(), "tracks fit again");

        beginTest("A wider Player footer gives its width to the AY chip, and is never narrower than its minimum");
        playerView.footersWidth = 400;  // what dragging the gap before the devices does
        TestHelpers::flushMessageQueue();
        expectEquals(row->footer->getWidth(), 400);
        constexpr int padding = 8, spacing = 8, meter = 16;
        // found again: the devices may have been rebuilt meanwhile
        auto chipWidth = [&] { return findDescendant<uZX::AYPluginUI>(*row->footer)->getWidth(); };
        expect(findDescendant<LevelMeterUI>(*row->footer) != nullptr,
               "the level meter has its own UI: every device UI is linked in, on Linux too");
        expectEquals(chipWidth(), 400 - 2 * padding - spacing - meter, "the chip takes the rest");

        playerView.footersWidth = 100;
        TestHelpers::flushMessageQueue();
        expectEquals(row->footer->getWidth(), EditViewState::footerWidth);
        expectEquals(chipWidth(), EditViewState::footerWidth - 2 * padding - spacing - meter);
    }

    void runPlayerOverlayTests(te::Engine& engine) {
        beginTest("Without clip headers the notes start at the top, with one legend");
        auto edit = te::Edit::createSingleTrackEdit(engine);
        edit->ensureNumberOfAudioTracks(2);
        for (auto* track : te::getAudioTracks(*edit)) {
            const uZX::PsgRegsFrame tone {{uZX::PsgRegType::Mixer, 0x3e}, {uZX::PsgRegType::TonePeriodFineA, 0xfc},
                                          {uZX::PsgRegType::VolumeA, 15}};
            uZX::PsgData data {std::vector<uZX::PsgRegsFrame>(50, tone), {50.0, 1}};
            PsgClip::insertTo(*track, data, {{0_tp, 1_td}, {}}, "PSG");
        }
        te::SelectionManager selectionManager(engine);
        EditViewState playerView(*edit, selectionManager);
        playerView.showHeaders = false;
        playerView.showFooters = true;
        playerView.showClipHeaders = false;
        EditComponent player(*edit, playerView, {.showEditingPanels = false, .autoFitTrackHeights = true});
        player.setSize(1000, 1000);
        TestHelpers::flushMessageQueue();

        expect(findDescendant<ClipHeader>(player) == nullptr, "no clip headers");
        auto* notes = findDescendant<PsgClipComponent>(player);
        expect(notes != nullptr && notes->getY() == ClipComponent::ringWidth, "notes at the top of the track");
        int legends = 0;
        for (auto* child : player.getChildren())
            legends += dynamic_cast<PsgLegendComponent*>(child) != nullptr ? 1 : 0;
        expectEquals(legends, 1);

        auto* hint = findChild<Label>(player);
        expect(hint != nullptr && ! hint->isVisible(), "no hint to open a file while there is a tune");

        beginTest("With nothing to play, the Player says how to open a tune, and shows no legend until then");
        {
            auto empty = te::Edit::createSingleTrackEdit(engine);
            EditViewState emptyView(*empty, selectionManager);
            emptyView.showHeaders = false;
            emptyView.showClipHeaders = false;
            EditComponent emptyPlayer(*empty, emptyView, {.showEditingPanels = false, .autoFitTrackHeights = true});
            emptyPlayer.setSize(1000, 600);
            TestHelpers::flushMessageQueue();

            auto* emptyHint = findChild<Label>(emptyPlayer);
            auto* legend = findChild<PsgLegendComponent>(emptyPlayer);
            expect(emptyHint != nullptr && emptyHint->isVisible());
            expect(emptyHint != nullptr && emptyHint->getText().contains("Drop"));
            expect(emptyHint != nullptr && ! emptyHint->getBounds().isEmpty());
            expect(legend != nullptr && ! legend->isVisible());

            const uZX::PsgRegsFrame tone {{uZX::PsgRegType::Mixer, 0x3e}, {uZX::PsgRegType::VolumeA, 15}};
            uZX::PsgData data {std::vector<uZX::PsgRegsFrame>(50, tone), {50.0, 1}};
            PsgClip::insertTo(*te::getAudioTracks(*empty)[0], data, {{0_tp, 1_td}, {}}, "PSG");
            TestHelpers::flushMessageQueue();
            expect(! emptyHint->isVisible(), "the hint goes once a tune is open");
            expect(legend->isVisible(), "and the legend comes");
        }
    }
};

static EditComponentTests editComponentTests;

}  // namespace MoTool::Tests
