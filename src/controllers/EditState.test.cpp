#include "EditState.h"

#include "../gui/timeline/NoteLanes.h"
#include "../models/EditUtilities.h"
#include "../models/PsgClip.h"
#include "../util/TestHelpers.h"

namespace MoTool {

class TrackViewStateTest : public UnitTest
{
public:
    TrackViewStateTest() : UnitTest("TrackViewState", "MoTool") {}

    void runTest() override {
        TrackViewState view {ValueTree(te::IDs::TRACK)};
        Component container;
        Component row;
        container.setSize(800, 1000);
        container.addChildComponent(row);
        row.setBounds(0, 100, 800, 160);

        auto resizeHeight = [&](int height) {
            view.getConstrainer().setBoundsForComponent(&row, row.getBounds().withHeight(height),
                                                       false, false, true, false);
        };

        beginTest("Track can grow beyond 600 pixels within its container");
        resizeHeight(700);
        expectEquals(row.getHeight(), 700);

        beginTest("Bottom-edge drag stops at the container bottom without moving the top");
        resizeHeight(2000);
        expectEquals(row.getY(), 100);
        expectEquals(row.getBottom(), container.getHeight());

        beginTest("Resize limit follows container size changes");
        container.setSize(800, 1200);
        resizeHeight(2000);
        expectEquals(row.getHeight(), 1100);

        beginTest("Scrolled rows keep their top position and bottom edge visible");
        row.setTopLeftPosition(0, -200);
        resizeHeight(2000);
        expectEquals(row.getY(), -200);
        expectEquals(row.getBottom(), container.getHeight());

        beginTest("Minimum track height remains enforced");
        resizeHeight(1);
        expectEquals(row.getHeight(), 56);

        beginTest("A track's PSG clips show notes until it is set to registers, which is not an edit to undo");
        using PsgView = TrackViewState::PsgView;
        auto edit = te::Edit::createSingleTrackEdit(*te::Engine::getEngines()[0]);
        auto trackState = te::getAudioTracks(*edit)[0]->state;
        expect(TrackViewState::getPsgView(trackState) == PsgView::notes);
        edit->getUndoManager().clearUndoHistory();
        TrackViewState::setPsgView(trackState, PsgView::registers);
        expect(TrackViewState::getPsgView(trackState) == PsgView::registers);
        expect(! edit->getUndoManager().canUndo());
        TrackViewState::setPsgView(trackState, PsgView::notes);
        expect(TrackViewState::getPsgView(trackState) == PsgView::notes);
    }
};

static TrackViewStateTest trackViewStateTest;

//==============================================================================
class VizOptionsTest : public UnitTest
{
public:
    VizOptionsTest() : UnitTest("VizOptions", "MoTool") {}

    void runTest() override {
        using Layout = VizOptions::Layout;
        TemporaryFile file;
        PropertiesFile settings(file.getFile(), {});

        beginTest("Notes and scopes in Slate until chosen otherwise, and a choice is remembered");
        expect(VizOptions::load(settings) == VizOptions{});
        const VizOptions chosen{Layout::scopes, VizOptions::Colours::classic, VizOptions::Scopes::sideBySide,
                                VizOptions::Decorations::always};
        chosen.save(settings);
        expect(VizOptions::load(settings) == chosen);

        beginTest("A setting from a newer build, out of range, keeps the default");
        settings.setValue("vizLayout", 7);
        expect(VizOptions::load(settings).layout == Layout::notesAndScopes);

        beginTest("The scopes switch between stacked and side by side");
        VizOptions scopes;
        scopes.scopes = scopes.otherScopes();
        expect(scopes.areScopesSideBySide());
        scopes.scopes = scopes.otherScopes();
        expect(! scopes.areScopesSideBySide());

        beginTest("Next layout goes round all three");
        VizOptions o;
        for (auto expected : {Layout::notes, Layout::scopes, Layout::notesAndScopes}) {
            o.layout = o.nextLayout();
            expect(o.layout == expected);
        }

        beginTest("The Player's view shows the scopes' column only in a layout with both notes and scopes");
        auto edit = te::Edit::createSingleTrackEdit(*te::Engine::getEngines()[0]);
        te::SelectionManager selectionManager(edit->engine);
        EditViewState view(*edit, selectionManager);
        view.showAsPlayer(false, {Layout::notes});
        expect(view.showFooters && view.showsNotes() && ! view.isVizClassic(), "out of Viz mode: the devices");
        view.showAsPlayer(true, {Layout::notes, VizOptions::Colours::classic});
        expect(! view.showFooters && view.getTrackFooterWidth() == 0 && view.isVizClassic(), "notes");
        view.showAsPlayer(true, {Layout::scopes});
        expect(view.showFooters && ! view.showsNotes() && ! view.isVizClassic(), "scopes");

        beginTest("Always decorations hold only in Viz mode");
        view.showAsPlayer(false, {.decorations = VizOptions::Decorations::always});
        expect(! view.areVizDecorationsAlways(), "the timeline decides by zoom");
        view.showAsPlayer(true, {.decorations = VizOptions::Decorations::always});
        expect(view.areVizDecorationsAlways());

        beginTest("Scopes side by side go under the notes, taking a share of the row");
        view.showAsPlayer(true, {.scopes = VizOptions::Scopes::sideBySide});
        expect(view.areVizScopesUnderNotes() && view.getTrackFooterWidth() == 0, "no column at the right");
        view.vizScopesShare = 50;
        expectEquals(view.getVizScopesHeight(200), 100);
        view.vizScopesShare = 99;  // as an edited file could hold
        expectEquals(view.getVizScopesHeight(200), 200 * EditViewState::maxVizScopesShare / 100);
        view.showAsPlayer(true, {Layout::scopes, VizOptions::Colours::slate, VizOptions::Scopes::sideBySide});
        expect(! view.areVizScopesUnderNotes(), "the scopes alone take the whole row");
    }
};

static VizOptionsTest vizOptionsTest;

//==============================================================================
/** The column of keys between the track headers and the timeline: its mode, the lanes', and where the timeline
    starts. */
class TrackKeysWidthTest : public UnitTest
{
public:
    TrackKeysWidthTest() : UnitTest("TrackKeysWidth", "MoTool") {}

    void runTest() override {
        auto& engine = *te::Engine::getEngines()[0];
        auto edit = te::Edit::createSingleTrackEdit(engine);
        edit->ensureNumberOfAudioTracks(2);
        const auto tracks = te::getAudioTracks(*edit);
        te::SelectionManager selectionManager(engine);
        EditViewState view(*edit, selectionManager);
        auto& settings = engine.getPropertyStorage().getPropertiesFile();
        const char* const oldSwitch = "noteLanesAsPianoKeys";  // Piano Keys on or off, before the modes
        const char* const oldLanesSwitch = "showNoteLanes";    // the lanes on or off, before their modes
        StringPairArray stored;
        for (const auto* key : {"noteKeys", oldSwitch, "noteLanes", oldLanesSwitch})
            if (settings.containsKey(key))
                stored.set(key, settings.getValue(key));

        beginTest("The keys' mode: blocks until set, kept as a name in the settings");
        settings.removeValue("noteKeys");
        settings.removeValue(oldSwitch);
        expect(getNoteKeys(engine) == NoteKeys::blocks);
        for (const auto keys : {NoteKeys::piano, NoteKeys::hidden, NoteKeys::blocks}) {
            setNoteKeys(engine, keys);
            expect(getNoteKeys(engine) == keys);
        }
        expectEquals(settings.getValue("noteKeys"), String("blocks"));
        settings.setValue("noteKeys", "names");
        expect(getNoteKeys(engine) == NoteKeys::blocks, "a mode this version has not: the default");

        beginTest("The Piano Keys switch of earlier versions carries over until a mode is chosen");
        settings.removeValue("noteKeys");
        settings.setValue(oldSwitch, true);
        expect(getNoteKeys(engine) == NoteKeys::piano);
        settings.setValue(oldSwitch, false);
        expect(getNoteKeys(engine) == NoteKeys::blocks, "the lanes' names it meant are the blocks now");
        settings.setValue(oldSwitch, true);
        setNoteKeys(engine, NoteKeys::hidden);
        expect(getNoteKeys(engine) == NoteKeys::hidden, "the mode chosen since wins");
        settings.removeValue(oldSwitch);

        beginTest("The lanes' mode: the piano pattern until set, kept as a name in the settings");
        settings.removeValue("noteLanes");
        settings.removeValue(oldLanesSwitch);
        expect(getNoteLanes(engine) == NoteLanes::piano);
        for (const auto lanes : {NoteLanes::scale, NoteLanes::grid, NoteLanes::hidden, NoteLanes::piano}) {
            setNoteLanes(engine, lanes);
            expect(getNoteLanes(engine) == lanes);
        }
        expectEquals(settings.getValue("noteLanes"), String("piano"));
        setNoteLanes(engine, NoteLanes::scale);
        expectEquals(settings.getValue("noteLanes"), String("scale"));
        settings.setValue("noteLanes", "stripes");
        expect(getNoteLanes(engine) == NoteLanes::piano, "a mode this version has not: the default");

        beginTest("The Note Lanes switch of earlier versions carries over until a mode is chosen");
        settings.removeValue("noteLanes");
        settings.setValue(oldLanesSwitch, false);
        expect(getNoteLanes(engine) == NoteLanes::hidden, "lanes off: hidden");
        settings.setValue(oldLanesSwitch, true);
        expect(getNoteLanes(engine) == NoteLanes::piano, "lanes on: the piano pattern");
        settings.setValue(oldLanesSwitch, false);
        setNoteLanes(engine, NoteLanes::scale);
        expect(getNoteLanes(engine) == NoteLanes::scale, "the mode chosen since wins");
        settings.removeValue(oldLanesSwitch);

        beginTest("Viz mode draws shaded lanes as Grid Only, and hidden lanes hidden");
        for (const auto lanes : {NoteLanes::piano, NoteLanes::scale, NoteLanes::grid, NoteLanes::hidden}) {
            setNoteLanes(engine, lanes);
            expect(getNoteLanes(view) == lanes, "off Viz mode: as chosen");
            view.vizMode = true;
            expect(getNoteLanes(view) == (lanes == NoteLanes::hidden ? NoteLanes::hidden : NoteLanes::grid));
            expect(getNoteLanes(engine) == lanes, "the choice itself stays");
            view.vizMode = false;
        }

        setNoteLanes(engine, NoteLanes::piano);
        setNoteKeys(engine, NoteKeys::piano);
        const auto insertPsg = [](te::AudioTrack& track) {
            const uZX::PsgRegsFrame tone {{uZX::PsgRegType::VolumeA, 15}};
            uZX::PsgData data {std::vector<uZX::PsgRegsFrame>(50, tone), {50.0, 1}};
            PsgClip::insertTo(track, data, {{te::TimePosition(), te::TimeDuration::fromSeconds(1.0)}, {}}, "PSG");
        };
        using PsgView = TrackViewState::PsgView;

        beginTest("No column without a PSG clip: the timeline starts after the track headers");
        tracks[0]->insertMIDIClip({te::TimePosition(), te::TimePosition::fromSeconds(1.0)}, nullptr);
        expectEquals(view.getTrackKeysWidth(), 0);
        expectEquals(view.getTimelineLeft(), view.getTrackHeaderWidth());

        beginTest("With a PSG clip shown as notes: as wide as the keys, of either kind, with the lanes on or off");
        insertPsg(*tracks[1]);
        expectEquals(view.getTrackKeysWidth(), 40);
        expectEquals(view.getTimelineLeft(), view.getTrackHeaderWidth() + 40);
        setNoteKeys(engine, NoteKeys::blocks);
        expectEquals(view.getTrackKeysWidth(), 40);
        setNoteLanes(engine, NoteLanes::hidden);
        expectEquals(view.getTrackKeysWidth(), 40, "the keys don't need the lanes");
        setNoteKeys(engine, NoteKeys::piano);
        expectEquals(view.getTrackKeysWidth(), 40);
        setNoteLanes(engine, NoteLanes::piano);

        beginTest("No column when the keys are hidden, or when no track shows its PSG clips as notes");
        setNoteKeys(engine, NoteKeys::hidden);
        expectEquals(view.getTrackKeysWidth(), 0);
        expectEquals(view.getTimelineLeft(), view.getTrackHeaderWidth());
        setNoteKeys(engine, NoteKeys::piano);
        TrackViewState::setPsgView(tracks[1]->state, PsgView::registers);
        expectEquals(view.getTrackKeysWidth(), 0, "registers have no pitch axis");
        insertPsg(*tracks[0]);
        expectEquals(view.getTrackKeysWidth(), 40, "another track shows notes");
        TrackViewState::setPsgView(tracks[1]->state, PsgView::notes);

        beginTest("The Player has no track headers: its timeline starts after the keys");
        view.showAsPlayer(false, {});
        expectEquals(view.getTimelineLeft(), 40);
        view.showAsPlayer(true, {VizOptions::Layout::scopes});
        expectEquals(view.getTimelineLeft(), 0, "the scopes alone: no notes, no keys");

        for (const auto* key : {"noteKeys", oldSwitch, "noteLanes", oldLanesSwitch})
            stored.containsKey(key) ? settings.setValue(key, stored[key]) : settings.removeValue(key);
    }
};

static TrackKeysWidthTest trackKeysWidthTest;

//==============================================================================
/** What Studio's clip editor keeps with the edit: the clip it has open, its height, and its own time view. */
class ClipEditorStateTest : public UnitTest
{
public:
    ClipEditorStateTest() : UnitTest("ClipEditorState", "MoTool") {}

    void runTest() override {
        using namespace tracktion::literals;
        auto& engine = *tracktion::Engine::getEngines()[0];
        auto edit = tracktion::Edit::createSingleTrackEdit(engine);
        auto clip = tracktion::getAudioTracks(*edit)[0]->insertMIDIClip("opened", {1_tp, 2_td}, nullptr);
        const auto clipID = clip->itemID;
        tracktion::SelectionManager selectionManager(engine);
        EditViewState view(*edit, selectionManager);
        auto& undo = edit->getUndoManager();
        TestHelpers::flushMessageQueue();  // what inserting the clip queued, which can be undone
        undo.clearUndoHistory();
        const auto openClip = [](const EditViewState& v) {
            return tracktion::findClipForID(v.edit, v.clipEditorClip.get());
        };

        beginTest("A new edit has no clip open");
        expect(view.clipEditorClip.get().isInvalid());
        expect(openClip(view) == nullptr);
        expect(view.clipEditorHeight.get() > 0);

        beginTest("The open clip and the editor's height are not edits to undo, nor changes to save by themselves");
        TestHelpers::flushMessageQueue();  // the edit hears of its undo history, and is changed by it
        edit->resetChangedStatus();
        view.clipEditorClip = clipID;
        view.clipEditorHeight = 321;
        expect(openClip(view) == clip.get());
        expect(! undo.canUndo());
        TestHelpers::flushMessageQueue();
        expect(! edit->hasChangedSinceSaved(), "like the zoom: a project's file is not written for them alone");

        beginTest("Both are saved with the edit, and the id finds its clip in the edit opened from the file");
        {
            // A file holds every value as text
            auto reopened = tracktion::Edit::createEdit({engine, ValueTree::fromXml(edit->state.toXmlString()),
                                                         tracktion::ProjectItemID::createNewID(tracktion::ProjectID(0))});
            EditViewState reopenedView(*reopened, selectionManager);
            expectEquals(reopenedView.clipEditorHeight.get(), 321);
            expect(reopenedView.clipEditorClip.get() == clipID);
            auto* found = openClip(reopenedView);
            expect(found != nullptr && found->getName() == "opened");
        }

        beginTest("The id finds no clip once its clip is deleted, and finds it again when that is undone");
        tracktion::SafeSelectable<tracktion::Clip> deleted(*clip);
        undo.beginNewTransaction();
        clip->removeFromParent();
        clip = nullptr;
        expect(openClip(view) == nullptr);
        expect(view.clipEditorClip.get() == clipID, "the id stays");
        expect(deleted.get() == nullptr, "nothing else held the clip's object");
        expect(undo.undo());
        {
            auto* restored = openClip(view);
            expect(restored != nullptr && restored->getName() == "opened", "another object, made from the state");
        }

        beginTest("An invalid id closes the editor, and is no edit to undo either");
        view.clipEditorClip = tracktion::EditItemID();
        expect(openClip(view) == nullptr);
        expect(! undo.canUndo());
        expectEquals(view.clipEditorHeight.get(), 321, "the height stays for the next clip");

        beginTest("An edit opened from a file forgets an open clip that is gone, and keeps one that is there");
        {
            const auto reopen = [&] {
                auto reopened = tracktion::Edit::createEdit({engine, ValueTree::fromXml(edit->state.toXmlString()),
                                                             tracktion::ProjectItemID::createNewID(tracktion::ProjectID(0))});
                EditViewState::forgetMissingOpenClip(*reopened);
                return reopened;
            };
            view.clipEditorClip = clipID;  // the clip the undo above brought back
            {
                auto reopened = reopen();
                EditViewState reopenedView(*reopened, selectionManager);
                expect(reopenedView.clipEditorClip.get() == clipID, "a clip that is there stays open");
            }
            tracktion::getAudioTracks(*edit)[0]->getClips().getFirst()->removeFromParent();
            {
                auto reopened = reopen();
                EditViewState reopenedView(*reopened, selectionManager);
                expect(reopenedView.clipEditorClip.get().isInvalid(), "no undo of the reopened edit brings the clip back");
                // The engine numbers what is made next from the last id in the file: the deleted clip's is free
                auto next = tracktion::getAudioTracks(*reopened)[0]->insertMIDIClip("next", {1_tp, 2_td}, nullptr);
                expect(next != nullptr && openClip(reopenedView) == nullptr, "so the next clip is not taken for the open one");
            }
            expect(view.clipEditorClip.get() == clipID, "the edit the clip was deleted in keeps the id, for the undo");
            view.clipEditorClip = tracktion::EditItemID();
            undo.clearUndoHistory();

            auto empty = tracktion::Edit::createSingleTrackEdit(engine);
            EditViewState::forgetMissingOpenClip(*empty);  // nothing to forget, and no view settings yet
            expect(! empty->state.getChildWithName(IDs::EDITVIEWSTATE).isValid(), "it adds nothing to the edit");
        }

        beginTest("The editor's own time view has a place in the view settings, made when first asked for");
        {
            const auto settings = edit->state.getChildWithName(IDs::EDITVIEWSTATE);
            expect(settings == view.state);
            expect(! settings.getChildWithName(IDs::CLIPEDITORZOOM).isValid(), "a view state alone makes none");
            const int editsOwnChildren = edit->state.getNumChildren();
            auto place = view.getClipEditorZoomState();
            expect(place.hasType(IDs::CLIPEDITORZOOM) && place.getParent() == settings, "a child of EDITVIEWSTATE");
            expectEquals(edit->state.getNumChildren(), editsOwnChildren,
                         "not of the edit's state, where the order of the children takes part in undo");
            expect(view.getClipEditorZoomState() == place, "the same one each time");
            expectEquals(settings.getNumChildren(), 1);
            expect(! undo.canUndo(), "making it is no edit");

            // A zoom on it scrolls and zooms apart from the arrangement's
            TestHelpers::flushMessageQueue();
            edit->resetChangedStatus();
            const auto arrangement = view.zoom.getRange();
            {
                ZoomViewState editorZoom(*edit, place);
                editorZoom.setViewWidthPx(500);
                editorZoom.setRange({4_tp, 2_td});
                expect(view.zoom.getRange() == arrangement, "the arrangement stays");
                view.zoom.setStart(arrangement.getStart() + 1_td);
                expect(editorZoom.getStart() == 4_tp, "and the reverse");
                view.zoom.setStart(arrangement.getStart());
            }
            expect(! undo.canUndo(), "its range is no edit to undo");
            TestHelpers::flushMessageQueue();
            expect(! edit->hasChangedSinceSaved(), "nor a change to save by itself");
            {
                auto reopened = tracktion::Edit::createEdit({engine, ValueTree::fromXml(edit->state.toXmlString()),
                                                             tracktion::ProjectItemID::createNewID(tracktion::ProjectID(0))});
                EditViewState reopenedView(*reopened, selectionManager);
                ZoomViewState editorZoom(*reopened, reopenedView.getClipEditorZoomState());
                editorZoom.setViewWidthPx(500);
                expectWithinAbsoluteError(editorZoom.getStart().inSeconds(), 4.0, 1.0e-9, "saved with the edit");
                expectWithinAbsoluteError(editorZoom.getViewSpan().inSeconds(), 2.0, 1.0e-9);
            }
            {
                // A detached view, as the one a video is rendered from, has a copy
                EditViewState detached(*edit, selectionManager, true);
                auto copy = detached.getClipEditorZoomState();
                expect(copy != place && copy.isEquivalentTo(place));
                copy.setProperty(IDs::viewStartTime, 9.0, nullptr);
                expectWithinAbsoluteError((double) place[IDs::viewStartTime], 4.0, 1.0e-9, "what it does there stays there");
            }
        }
    }
};

static ClipEditorStateTest clipEditorStateTest;

//==============================================================================
class ZoomViewStateTest : public UnitTest
{
public:
    ZoomViewStateTest() : UnitTest("ZoomViewState", "MoTool") {}

    void runTest() override {
        using namespace tracktion::literals;
        auto edit = te::Edit::createSingleTrackEdit(*te::Engine::getEngines()[0]);
        ZoomViewState zoom {*edit, edit->state.getOrCreateChildWithName(IDs::ZOOMVIEWSTATE, nullptr)};
        auto& undo = edit->getUndoManager();
        undo.clearUndoHistory();

        beginTest("Scrolling and zooming stay out of the undo history");
        zoom.setStart(5_tp);
        zoom.setRange({1_tp, 2_td});
        expect(!undo.canUndo());

        beginTest("A drag locks to the axis it starts along: sideways scrolls, up or down zooms, diagonally both");
        zoom.setViewWidthPx(1000);
        zoom.setRange({10_tp, 10_td});  // 10 ms per pixel
        zoom.beginDrag();
        zoom.dragBy(500, 5, 5);  // too short to tell which way
        expectEquals(zoom.getStart().inSeconds(), 10.0);
        zoom.dragBy(500, 100, 20);
        zoom.dragBy(500, 100, 100);  // up and down no longer zoom
        expectWithinAbsoluteError(zoom.getStart().inSeconds(), 9.0, 1e-9);
        expectWithinAbsoluteError(zoom.getViewSpan().inSeconds(), 10.0, 1e-9);
        zoom.endDrag();

        zoom.setRange({10_tp, 10_td});
        zoom.beginDrag();
        zoom.dragBy(500, 20, 100);   // down zooms out 2x around the time under x = 500
        zoom.dragBy(500, 100, 100);  // sideways no longer scrolls
        expectWithinAbsoluteError(zoom.getViewSpan().inSeconds(), 20.0, 1e-9);
        expectWithinAbsoluteError(zoom.xToTime(500).inSeconds(), 15.0, 1e-9);
        zoom.endDrag();

        zoom.setRange({10_tp, 10_td});
        zoom.beginDrag();
        zoom.dragBy(500, 100, 100);  // the anchor time zooms and moves with the pointer
        expectWithinAbsoluteError(zoom.getViewSpan().inSeconds(), 20.0, 1e-9);
        expectWithinAbsoluteError(zoom.xToTime(600).inSeconds(), 15.0, 1e-9);
        zoom.endDrag();

        beginTest("Playback does not scroll the view while the user drags it, and follows again on release");
        auto& transport = edit->getTransport();
        transport.play(false);
        zoom.setRange({100_tp, 10_td});
        zoom.beginDrag();
        transport.setPosition(1_tp);
        expectEquals(zoom.getStart().inSeconds(), 100.0);
        zoom.endDrag();
        transport.setPosition(2_tp);
        expectLessThan(zoom.getStart().inSeconds(), 2.0);
        transport.stop(false, false);

        beginTest("A saved scale that can show nothing is dropped, and the view is as one made new");
        {
            ValueTree fresh(IDs::ZOOMVIEWSTATE);
            ZoomViewState made {*edit, fresh};
            expect(! made.hasSavedView(), "a tree made new holds no scale");
            const auto standard = made.getTimePerPixel();
            expectWithinAbsoluteError(made.getViewSpan().inSeconds(), 60.0, 1.0e-9, "it shows a minute");
            made.setRange({2_tp, 12_tp});
            expect(made.hasSavedView() && fresh.hasProperty(IDs::viewTimePerPixel), "given a range, it has one");

            for (const char* scale : {"0", "-0.01", "nan", "inf"}) {
                ValueTree damaged(IDs::ZOOMVIEWSTATE);
                damaged.setProperty(IDs::viewStartTime, 3.0, nullptr);
                damaged.setProperty(IDs::viewTimePerPixel, scale, nullptr);
                ZoomViewState loaded {*edit, damaged};
                expect(! loaded.hasSavedView() && ! damaged.hasProperty(IDs::viewTimePerPixel), String("dropped: ") + scale);
                expect(loaded.getTimePerPixel() == standard, String("the scale of a new view, for ") + scale);
                expectWithinAbsoluteError(loaded.getStart().inSeconds(), 3.0, 1.0e-9, "where it starts is kept");
            }
            ValueTree saved(IDs::ZOOMVIEWSTATE);
            saved.setProperty(IDs::viewTimePerPixel, "0.02", nullptr);
            ZoomViewState loaded {*edit, saved};
            expect(loaded.hasSavedView(), "a scale that shows time is kept");
            expectWithinAbsoluteError(loaded.getTimePerPixel().inSeconds(), 0.02, 1.0e-12);
            expect(! edit->getUndoManager().canUndo());
        }

        beginTest("Where a view stands on its other axis is saved with it, is no edit, and tells no listener");
        {
            ValueTree fresh(IDs::ZOOMVIEWSTATE);
            ZoomViewState made {*edit, fresh};
            expect(! made.hasViewY(), "a tree made new holds none");
            expectEquals(made.getViewY(), 0.0);
            struct RangeCounter : ZoomViewState::Listener {
                void viewRangeChanged() override { ++count; }
                int count = 0;
            } heard;
            made.addListener(&heard);
            TestHelpers::flushMessageQueue();
            edit->resetChangedStatus();
            made.setViewY(48.5);
            expect(made.hasViewY());
            expectEquals(made.getViewY(), 48.5);
            expectEquals((double) fresh[IDs::viewY], 48.5, "in the view's tree");
            made.setViewY(0.0);
            expect(made.hasViewY() && fresh.hasProperty(IDs::viewY), "set to what a new view has, it is still set");
            made.setViewY(48.5);
            expectEquals(made.getUnitHeight(), 0.0, "for the view's own default");
            made.setUnitHeight(17.25);
            TestHelpers::flushMessageQueue();
            expectEquals(heard.count, 0, "the time range did not change");
            expect(! made.hasSavedView(), "nor is it a scale to keep");
            expect(! edit->getUndoManager().canUndo());
            expect(! edit->hasChangedSinceSaved(), "like the range: no change to save by itself");
            made.removeListener(&heard);

            ZoomViewState loaded {*edit, ValueTree::fromXml(fresh.toXmlString())};
            expect(loaded.hasViewY(), "read back from a saved tree");
            expectEquals(loaded.getViewY(), 48.5);
            expectEquals(loaded.getUnitHeight(), 17.25);
        }

        beginTest("Zooming past the limits stops at them");
        zoom.setRange({0_tp, ZoomViewState::MaxTimePerPixel * 500.0});
        zoom.zoomAroundX(-1.0, 0);  // 32x out
        expectEquals(zoom.getTimePerPixel().inSeconds(), ZoomViewState::MaxTimePerPixel.inSeconds());

        beginTest("Pinch zooms around the anchor");
        zoom.setRange({10_tp, 10_td});
        zoom.magnifyAroundX(2.0f, 500);
        expectWithinAbsoluteError(zoom.getViewSpan().inSeconds(), 5.0, 1e-9);
        expectWithinAbsoluteError(zoom.xToTime(500).inSeconds(), 15.0, 1e-9);

        beginTest("While following the playhead, wheel zoom keeps the playhead where it is");
        zoom.setRange({0_tp, 10_td});
        transport.play(false);
        expect(transport.isPlaying(), "precondition: playing");
        transport.setPosition(3_tp);  // 300 px, inside the followed first third
        zoom.zoomAroundX(0.2, 900);   // zoom in 2x, the mouse elsewhere
        expectWithinAbsoluteError(zoom.getViewSpan().inSeconds(), 5.0, 1e-9);
        expectWithinAbsoluteError(zoom.timeToX(3_tp), 300.0f, 0.5f);

        beginTest("A wheel scroll during playback suspends following, with Follow on, until a jump");
        MouseWheelDetails wheel {};
        wheel.deltaY = -0.5f;  // 100 px later
        zoom.setRange({100_tp, 10_td});
        zoom.scrollByWheel(wheel);
        expectWithinAbsoluteError(zoom.getStart().inSeconds(), 101.0, 1e-9);
        expect(zoom.isFollowSuspended());
        expect(!zoom.isFollowingPlayhead(), "however long it has been");
        transport.setPosition(2_tp);  // a seek, as is a loop wrap
        expect(!zoom.isFollowSuspended());
        expectLessThan(zoom.getStart().inSeconds(), 2.0);

        beginTest("A view drag suspends following; resuming, or stopping, follows again");
        zoom.beginDrag();
        zoom.dragBy(500, 100, 0);
        zoom.endDrag();
        expect(zoom.isFollowSuspended());
        zoom.resumeFollow();  // the Follow button
        expect(zoom.isFollowingPlayhead());
        zoom.scrollByWheel(wheel);
        transport.stop(false, false);
        expect(!zoom.isFollowSuspended());
        zoom.scrollByWheel(wheel);
        expect(!zoom.isFollowSuspended(), "stopped, there is nothing to suspend");
        transport.play(false);

        beginTest("With Follow off, playback leaves the view alone unless Viz mode forces it; on again, it follows");
        expect(zoom.followsPlayback(), "on by default");
        zoom.setFollowsPlayback(false);
        zoom.setRange({100_tp, 10_td});
        transport.setPosition(1_tp);
        expect(! zoom.isFollowingPlayhead());
        expectEquals(zoom.getStart().inSeconds(), 100.0);
        zoom.setFollowForced(true);  // Viz mode
        transport.setPosition(2_tp);
        expectLessThan(zoom.getStart().inSeconds(), 2.0, "forced, it follows with Follow off");
        zoom.setFollowsPlayback(true);
        zoom.scrollByWheel(wheel);
        expect(zoom.isFollowingPlayhead(), "forced, it follows while suspended");
        zoom.setFollowForced(false);
        zoom.setFollowsPlayback(true);
        zoom.setRange({100_tp, 10_td});
        transport.setPosition(3_tp);
        expectLessThan(zoom.getStart().inSeconds(), 3.0);

        beginTest("By page, the view stays until the playhead passes its edge, then starts at it; Viz mode scrolls");
        zoom.setFollowsByPage(true);
        zoom.setRange({0_tp, 10_td});  // 10 ms a pixel
        transport.setPosition(5_tp);
        expectEquals(zoom.getStart().inSeconds(), 0.0, "on the page; by scroll it would keep a third");
        transport.setPosition(10.5_tp);
        expectWithinAbsoluteError(zoom.getStart().inSeconds(), 10.5, 0.011);
        transport.setPosition(2_tp);  // back before the view, as a loop wrap
        expectWithinAbsoluteError(zoom.getStart().inSeconds(), 2.0, 0.011);
        zoom.setFollowForced(true);
        transport.setPosition(8_tp);
        expectWithinAbsoluteError(zoom.getStart().inSeconds(), 8.0 - 10.0 / 3.0, 0.011);
        zoom.setFollowForced(false);
        zoom.setFollowsByPage(false);  // an app setting: leave it as found
        transport.stop(false, false);

        beginTest("Paging to a time turns whole pages, either way, and stops at zero");
        zoom.setRange({10_tp, 4_td});
        zoom.pageToPosition(13_tp);
        expectEquals(zoom.getStart().inSeconds(), 10.0, "in view: stays");
        zoom.pageToPosition(14.1_tp);
        expectWithinAbsoluteError(zoom.getStart().inSeconds(), 14.0, 1e-9, "just past the right edge: next page");
        zoom.pageToPosition(18_tp);
        expectWithinAbsoluteError(zoom.getStart().inSeconds(), 18.0, 1e-9, "on the right border: next page");
        zoom.pageToPosition(17.9_tp);
        expectWithinAbsoluteError(zoom.getStart().inSeconds(), 14.0, 1e-9, "just before the left edge: page back");
        zoom.pageToPosition(31_tp);
        expectWithinAbsoluteError(zoom.getStart().inSeconds(), 30.0, 1e-9, "far off: the page that holds it");
        zoom.pageToPosition(1_tp);
        expectEquals(zoom.getStart().inSeconds(), 0.0, "never before zero");

        beginTest("Stopped, the view goes to a playhead moved out of it, unless told not to jump");
        zoom.setRange({10_tp, 4_td});
        transport.setPosition(12_tp);
        expectEquals(zoom.getStart().inSeconds(), 10.0, "in view: stays");
        transport.setPosition(30_tp);
        expectWithinAbsoluteError(zoom.getStart().inSeconds(), 28.0, 1e-9, "out of view: the playhead comes to the middle");
        {
            // A second view of the edit, as the clip editor's
            ZoomViewState second {*edit, ValueTree(IDs::ZOOMVIEWSTATE)};
            struct Probe : ZoomViewState::Listener {
                void viewRangeChanged() override {}
                void playheadMoved() override { ++moves; }
                int moves = 0;
            } probe;
            second.addListener(&probe);
            second.setJumpsToStoppedPlayhead(false);
            second.setRange({10_tp, 4_td});
            transport.setPosition(50_tp);
            expectEquals(second.getStart().inSeconds(), 10.0, "told not to jump, it stays");
            expectGreaterThan(probe.moves, 0, "and still hears of the playhead, to draw it");
            expect(zoom.getRange().contains(50_tp), "the first view goes on jumping");

            transport.play(false);
            transport.setPosition(60_tp);
            expect(second.getRange().contains(60_tp), "playing, it follows as any view does");
            transport.stop(false, false);
            second.setRange({10_tp, 4_td});
            transport.setPosition(70_tp);
            expectEquals(second.getStart().inSeconds(), 10.0, "stopped again, it stays again");

            second.setJumpsToStoppedPlayhead(true);
            transport.setPosition(80_tp);
            expectWithinAbsoluteError(second.getStart().inSeconds(), 78.0, 1e-9, "told to jump, it does");
            second.removeListener(&probe);
        }
    }
};

static ZoomViewStateTest zoomViewStateTest;

//==============================================================================
class ZoomNavigationTest : public UnitTest
{
public:
    ZoomNavigationTest() : UnitTest("ZoomNavigation", "MoTool") {}

    void runTest() override {
        using namespace tracktion::literals;
        using Level = ZoomViewState::ZoomLevel;
        auto edit = te::Edit::createSingleTrackEdit(*te::Engine::getEngines()[0]);
        ZoomViewState zoom{*edit, ValueTree(IDs::ZOOMVIEWSTATE)};
        zoom.setViewWidthPx(1000);
        auto& transport = edit->getTransport();
        auto& tempo = *edit->tempoSequence.getTempo(0);
        tempo.setBpm(120.0);
        Helpers::setProjectFps(*edit, 50.0);

        auto expectView = [&](double start, double timePerPixel) {
            expectWithinAbsoluteError(zoom.getStart().inSeconds(), start, 1e-9);
            expectWithinAbsoluteError(zoom.getTimePerPixel().inSeconds(), timePerPixel, 1e-12);
        };
        auto clearHistory = [&] {
            while (zoom.canZoomBack())
                zoom.zoomBack();
        };

        beginTest("A zoom level chosen again with the playhead in view leaves the view where it is");
        {
            transport.setPosition(20_tp);
            const auto before = zoom.getTimePerPixel().inSeconds();
            zoom.zoomToLevel(Level::beats);
            const auto moved = zoom.getStart() + 1_td;  // followed the playhead since, which is still in view
            zoom.setStart(moved);
            zoom.zoomToLevel(Level::beats);
            expectEquals(zoom.getStart().inSeconds(), moved.inSeconds(), "not re-centred on the playhead");
            zoom.zoomBack();
            expectEquals(zoom.getTimePerPixel().inSeconds(), before, "one step in the zoom history: the first press");
            expect(! zoom.canZoomBack());
            transport.setPosition(0_tp);
        }

        beginTest("Four musical scales are identical in all timecode modes");
        for (auto mode :
             {TimecodeDisplayMode::barsBeatsFrames, TimecodeDisplayMode::seconds, TimecodeDisplayMode::framesOnly}) {
            Helpers::setTimecodeDisplayMode(*edit, mode);
            for (auto level : {Level::frames, Level::rows, Level::beats, Level::bars}) {
                // 25 frames a beat: rows of 5 frames, the default groove
                const double intervals[]{0.02, 0.1, 0.5, 2.0}, pixels[]{16.0, 32.0, 16.0, 16.0};
                zoom.zoomToLevel(level);
                expectWithinAbsoluteError(zoom.getTimePerPixel().inSeconds(),
                                          intervals[(int) level] / pixels[(int) level], 1e-12);
                expect(Helpers::getTimecodeDisplayMode(*edit) == mode, "zoom does not change the ruler format");
            }
        }

        beginTest("Uneven groove rows use their average duration");
        Helpers::setGridSubdivisionPattern(*edit, {6, 6, 6, 7});
        zoom.zoomToLevel(Level::rows);
        expectWithinAbsoluteError(zoom.getTimePerPixel().inSeconds(), 0.125 / 32.0, 1e-12);
        Helpers::setGridSubdivisionPattern(*edit, {12, 13});
        zoom.zoomToLevel(Level::rows);
        expectWithinAbsoluteError(zoom.getTimePerPixel().inSeconds(), 0.25 / 32.0, 1e-12);

        beginTest("Frames follow FPS; beats and bars follow the local tempo and meter");
        Helpers::setProjectFps(*edit, 60.0);
        zoom.zoomToLevel(Level::frames);
        expectWithinAbsoluteError(zoom.getTimePerPixel().inSeconds(), 1.0 / 60.0 / 16.0, 1e-12);
        edit->tempoSequence.insertTempo(te::BeatPosition::fromBeats(8.0), 60.0, 1.0f);
        edit->tempoSequence.getTimeSig(0)->numerator = 3;
        transport.setPosition(10_tp);
        zoom.zoomToLevel(Level::beats);
        expectWithinAbsoluteError(zoom.getTimePerPixel().inSeconds(), 1.0 / 16.0, 1e-12);
        zoom.zoomToLevel(Level::bars);
        expectWithinAbsoluteError(zoom.getTimePerPixel().inSeconds(), 3.0 / 16.0, 1e-12);

        beginTest("Zoom back restores nested views and stays out of edit undo");
        clearHistory();
        edit->getUndoManager().clearUndoHistory();
        zoom.setRange({2_tp, 10_td});
        zoom.zoomToLevel(Level::frames);
        const auto framesStart = zoom.getStart().inSeconds();
        const auto framesScale = zoom.getTimePerPixel().inSeconds();
        zoom.zoomToRange({20_tp, 5_td});
        zoom.setViewWidthPx(800);  // restore scale, not the old window's duration
        zoom.zoomBack();
        expectView(framesStart, framesScale);
        zoom.zoomBack();
        expectView(2.0, 0.01);
        expect(!zoom.canZoomBack());
        expect(!edit->getUndoManager().canUndo());
        expectWithinAbsoluteError(transport.getPosition().inSeconds(), 10.0, 1e-9);

        beginTest("Fit still shows the whole range beyond the manual zoom limits");
        zoom.zoomToRange({0_tp, 10000_td});
        expectWithinAbsoluteError(zoom.getViewSpan().inSeconds(), 10000.0, 1e-9);
        zoom.zoomBack();
        expectView(2.0, 0.01);

        beginTest("Repeating a preset does not add a history entry");
        zoom.zoomToLevel(Level::frames);
        zoom.zoomToLevel(Level::frames);
        zoom.zoomBack();
        expectView(2.0, 0.01);
        expect(!zoom.canZoomBack());

        beginTest("Wheel and pinch events are coalesced; scrolling separates gestures");
        zoom.setViewWidthPx(1000);
        zoom.setRange({2_tp, 10_td});
        zoom.zoomAroundX(0.1, 100);
        zoom.zoomAroundX(0.1, 100);
        zoom.magnifyAroundX(1.2f, 100);
        zoom.zoomBack();
        expectView(2.0, 0.01);
        expect(!zoom.canZoomBack());
        zoom.zoomAroundX(0.1, 100);
        zoom.scrollBy(20.0);
        const auto scrolledStart = zoom.getStart().inSeconds();
        const auto scrolledScale = zoom.getTimePerPixel().inSeconds();
        zoom.zoomAroundX(0.1, 100);
        zoom.zoomBack();
        expectView(scrolledStart, scrolledScale);
        zoom.zoomBack();
        expectView(2.0, 0.01);
        expect(!zoom.canZoomBack());

        beginTest("A held zoom key is one step; a preset repeated off-screen recentres on the playhead");
        zoom.zoomHorizontally(0.5);
        zoom.zoomHorizontally(0.5);
        zoom.zoomBack();
        expectView(2.0, 0.01);
        expect(!zoom.canZoomBack());
        zoom.zoomToLevel(Level::beats);
        const auto beatsStart = zoom.getStart().inSeconds();
        zoom.scrollBy(5000.0);
        zoom.zoomToLevel(Level::beats);
        expectWithinAbsoluteError(zoom.getStart().inSeconds(), beatsStart, 1e-9);
        clearHistory();
        zoom.setRange({2_tp, 10_td});

        beginTest("A zooming drag records its original view once, a sideways one none");
        zoom.beginDrag();
        zoom.dragBy(500, 100, 0);
        zoom.dragBy(500, 100, 50);
        zoom.endDrag();
        expect(!zoom.canZoomBack());
        zoom.setRange({2_tp, 10_td});
        zoom.beginDrag();
        zoom.dragBy(500, 100, 50);
        zoom.dragBy(500, 200, 100);
        zoom.endDrag();
        zoom.zoomBack();
        expectView(2.0, 0.01);
        expect(!zoom.canZoomBack());

        beginTest("Empty fits, neutral gestures and zoom limits do not create history");
        zoom.zoomToRange({2_tp, 0_td});
        zoom.zoomAroundX(0.0, 100);
        zoom.magnifyAroundX(1.0f, 100);
        expect(!zoom.canZoomBack());
        zoom.setRange({0_tp, ZoomViewState::MinTimePerPixel * 1000.0});
        zoom.zoomAroundX(1.0, 0);
        expect(!zoom.canZoomBack());

        beginTest("Autoscrolling does not add history and back suspends following without seeking");
        zoom.setRange({100_tp, 10_td});
        zoom.zoomToRange({0_tp, 2_td});
        transport.play(false);
        transport.setPosition(20_tp);
        zoom.zoomBack();
        expectView(100.0, 0.01);
        expect(!zoom.canZoomBack());
        expect(zoom.isFollowSuspended());
        expectEquals(transport.getPosition().inSeconds(), 20.0);
        transport.stop(false, false);

        beginTest("History belongs to a view, not to the saved project");
        ZoomViewState other{*edit, ValueTree(IDs::ZOOMVIEWSTATE)};
        expect(!other.canZoomBack());
    }
};

static ZoomNavigationTest zoomNavigationTest;

//==============================================================================
/** Plays through a hosted device that reports 0.25 s of output latency and checks the
    playhead follows what is heard, not what the transport has already rendered. */
class PlayheadPositionTest : public UnitTest
{
public:
    PlayheadPositionTest() : UnitTest("PlayheadPosition", "MoTool") {}

    void runTest() override {
        using namespace tracktion::literals;
        auto& engine = *te::Engine::getEngines()[0];
        ScopedOutputLatency deviceLatency {engine, 11025};

        auto edit = te::Edit::createSingleTrackEdit(engine);
        auto& transport = edit->getTransport();
        ZoomViewState zoom {*edit, edit->state.getOrCreateChildWithName(IDs::ZOOMVIEWSTATE, nullptr)};
        const auto playhead = [&] { return zoom.getPlayheadPosition().inSeconds(); };
        const auto heard = [&] { return transport.getPosition().inSeconds() - 0.25; };

        // The transport takes playhead updates on a 50 Hz message-thread timer, and ignores them
        // for 200 ms after a seek, so wait until it has caught up rather than for a fixed time.
        const auto play = [&](int numBlocks) {
            TestHelpers::processBlocks(engine, numBlocks);
            const auto heardByDevice = transport.getCurrentPlaybackContext()->getAudibleTimelineTime();
            for (int i = 0; i < 200 && transport.getPosition() != heardByDevice; ++i)
                MessageManager::getInstance()->runDispatchLoopUntil(10);
        };
        const auto seek = [&](te::TimePosition t) {
            transport.setPosition(t);
            TestHelpers::processBlocks(engine, 1);  // the audio thread takes the jump
            MessageManager::getInstance()->runDispatchLoopUntil(250);
        };

        beginTest("Stopped: the playhead is at the transport position");
        expectWithinAbsoluteError(engine.getDeviceManager().getOutputLatencySeconds(), 0.25, 1.0e-6,
                                  "precondition: the device reports its output latency");
        transport.setPosition(1_tp);
        expectEquals(playhead(), 1.0);

        beginTest("Playback start: the playhead waits at the start until it is heard");
        transport.play(false);
        MessageManager::getInstance()->runDispatchLoopUntil(250);
        play(10);
        expectGreaterThan(transport.getPosition().inSeconds(), 1.1);
        expectEquals(playhead(), 1.0);

        beginTest("Playing: the playhead trails the transport by the output latency");
        play(40);
        expectWithinAbsoluteError(playhead(), heard(), 1.0e-9);

        beginTest("Frames: each latches one playhead near what is heard, follows it and tells listeners at once");
        {
            PosListener listener;
            zoom.addListener(&listener);
            zoom.setViewWidthPx(1000);
            zoom.setRange({100_tp, 10_td});
            zoom.advanceFrame(1.0);
            const auto latched = playhead();
            expectGreaterOrEqual(latched, heard() - 0.02);
            // Ahead by a frame for the display, and by the wall time since the last report: the clock runs on
            // for up to maxExtrapolationMs, while this test renders the audio by hand, not in real time
            expectLessThan(latched, heard() + PlayheadClock::maxExtrapolationMs / 1000.0
                                        + ZoomViewState::frameLead / 60.0 + 0.01);
            expectGreaterThan(listener.calls, 0, "dispatched inside the frame, not later");
            expectLessThan(zoom.getStart().inSeconds(), latched, "the view follows the frame's playhead");
            TestHelpers::processBlocks(engine, 2);
            expectEquals(playhead(), latched, "the same position for the whole frame");
            zoom.removeListener(&listener);

            Thread::sleep(150);  // no more frames: back to the transport
            expectWithinAbsoluteError(playhead(), heard(), 1.0e-9);
        }

        beginTest("Seek while playing: the playhead lands on the target and waits there");
        zoom.advanceFrame(2.0);  // even right after a frame
        transport.setPosition(5_tp);
        expectEquals(playhead(), 5.0);
        seek(5_tp);
        play(5);
        expectGreaterThan(transport.getPosition().inSeconds(), 5.0);
        expectEquals(playhead(), 5.0);
        play(40);
        expectWithinAbsoluteError(playhead(), heard(), 1.0e-9);

        beginTest("A view made while the tune plays has the playhead where it is heard, from its first frame");
        {
            // As the clip editor's view, made when a clip is opened: the transport tells it nothing before its first frame
            ZoomViewState second {*edit, ValueTree(IDs::CLIPEDITORZOOM)};
            second.setViewWidthPx(1000);
            const auto start = te::TimePosition::fromSeconds(heard() - 1.0);
            second.setRange({start, 10_td});  // the playhead in its left third: Follow has nothing to scroll
            expect(second.isFollowingPlayhead());
            second.advanceFrame(3.0);
            const auto latched = second.getPlayheadPosition().inSeconds();
            expectGreaterOrEqual(latched, heard() - 0.02, "not at the project's start");
            expectLessThan(latched, heard() + PlayheadClock::maxExtrapolationMs / 1000.0
                                        + ZoomViewState::frameLead / 60.0 + 0.01);
            expect(second.getStart() == start, "and its view stays: " + String(second.getStart().inSeconds()));
        }

        beginTest("Stop: the playhead returns to the transport position and is redrawn");
        PosListener listener;
        zoom.addListener(&listener);
        transport.stop(false, false);
        TestHelpers::flushMessageQueue();
        expectGreaterThan(listener.calls, 0);
        expectEquals(playhead(), transport.getPosition().inSeconds());
        zoom.removeListener(&listener);

        beginTest("Loop wrap: the playhead restarts from the loop start, not from where play began");
        transport.setLoopRange({1_tp, 2_tp});
        transport.looping = true;
        seek(1.5_tp);
        transport.play(false);
        MessageManager::getInstance()->runDispatchLoopUntil(250);
        play(40);  // just before the loop end
        play(10);  // wrapped
        expectLessThan(transport.getPosition().inSeconds(), 1.5);
        expectGreaterOrEqual(playhead(), 1.0);
        expectLessThan(playhead(), 1.5);

        beginTest("Past the loop: frames show the playhead playing on, not held at the loop end");
        transport.stop(false, false);
        seek(2.5_tp);
        transport.play(false);
        MessageManager::getInstance()->runDispatchLoopUntil(250);
        play(40);
        zoom.advanceFrame(3.0);
        expectGreaterThan(playhead(), 2.5);

        transport.stop(false, false);
        transport.looping = false;
    }

private:
    /** Swaps the test engine's hosted audio device for one that reports (and adds) output latency. */
    struct ScopedOutputLatency
    {
        ScopedOutputLatency(te::Engine& e, int numSamples) : engine(e) { reset(numSamples); }
        ~ScopedOutputLatency() { reset(0); }

        void reset(int numSamples) {
            auto& dm = engine.getDeviceManager();
            dm.deviceManager.closeAudioDevice();
            dm.removeHostedAudioDeviceInterface();  // a re-initialised device would keep its delay line
            te::HostedAudioDeviceInterface::Parameters params;
            params.outputLatencyNumSamples = numSamples;
            auto& audioIO = dm.getHostedAudioDeviceInterface();
            audioIO.initialise(params);
            audioIO.prepareToPlay(params.sampleRate, params.blockSize);
            dm.dispatchPendingUpdates();
            TestHelpers::flushMessageQueue();  // the device manager reads the latency asynchronously
        }

        te::Engine& engine;
    };

    struct PosListener : ZoomViewState::Listener
    {
        int calls = 0;
        void viewRangeChanged() override {}
        void playheadMoved() override { ++calls; }
    };
};

static PlayheadPositionTest playheadPositionTest;

}  // namespace MoTool
