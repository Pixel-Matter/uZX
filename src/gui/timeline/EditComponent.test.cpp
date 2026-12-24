#include <JuceHeader.h>

#include "EditComponent.h"
#include "../devices/TrackDevicesPanel.h"
#include "../devices/LevelMeterUI.h"
#include "../../plugins/uZX/aychip/AYPluginEditor.h"
#include "PlayheadComponent.h"
#include "PsgClipComponent.h"
#include "PsgParamEditorComponent.h"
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

        beginTest("Studio's clip parameter editor starts at the timeline's left edge, and follows it");
        {
            EditViewState view(*edit, selectionManager);
            EditComponent studio(*edit, view, {});
            studio.setSize(1000, 800);
            TestHelpers::flushMessageQueue();
            auto* editor = findDescendant<PsgParamEditorComponent>(studio);
            expect(editor != nullptr);
            if (editor == nullptr)
                return;
            const auto editorX = [&] { return studio.getLocalArea(editor, editor->getLocalBounds()).getX(); };
            expectEquals(editorX(), view.getTrackHeaderWidth() + keysWidth);
            setNoteKeys(engine, NoteKeys::hidden);
            TestHelpers::flushMessageQueue();
            expectEquals(editorX(), view.getTrackHeaderWidth());
            setNoteKeys(engine, NoteKeys::piano);

            expect(! editor->hasClip());
            selectionManager.selectOnly(track->getClips().getFirst());
            selectionManager.dispatchPendingMessages();
            expect(editor->hasClip(), "it shows the selected PSG clip");
            selectionManager.selectOnly(track);
            selectionManager.dispatchPendingMessages();
            expect(editor->hasClip(), "and keeps it while a track is selected");
            selectionManager.deselectAll();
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

    template <typename T>
    static T* findDescendant(Component& parent) {
        for (auto* child : parent.getChildren()) {
            if (auto* c = dynamic_cast<T*>(child))
                return c;
            if (auto* c = findDescendant<T>(*child))
                return c;
        }
        return nullptr;
    }

    template <typename T>
    static int countDescendants(Component& parent) {
        int count = 0;
        for (auto* child : parent.getChildren())
            count += (dynamic_cast<T*>(child) != nullptr ? 1 : 0) + countDescendants<T>(*child);
        return count;
    }

    template <typename T>
    static T* findChild(Component& parent) {
        for (auto* child : parent.getChildren())
            if (auto* c = dynamic_cast<T*>(child))
                return c;
        return nullptr;
    }

    static MouseEvent mouseEventFor(Component& c, Point<float> pos = {10.0f, 10.0f},
                                    Point<float> downPos = {10.0f, 10.0f}, ModifierKeys mods = {}) {
        const auto now = Time::getCurrentTime();
        return {Desktop::getInstance().getMainMouseSource(), pos, mods,
                MouseInputSource::defaultPressure, MouseInputSource::defaultOrientation,
                MouseInputSource::defaultRotation, MouseInputSource::defaultTiltX, MouseInputSource::defaultTiltY,
                &c, &c, now, downPos, now, 1, pos != downPos};
    }

    static MouseWheelDetails wheel(float deltaX, float deltaY) {
        MouseWheelDetails w {};
        w.deltaX = deltaX;
        w.deltaY = deltaY;
        return w;
    }
};

static EditComponentTests editComponentTests;

}  // namespace MoTool::Tests
