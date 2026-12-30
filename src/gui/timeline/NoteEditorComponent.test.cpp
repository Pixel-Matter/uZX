#include <JuceHeader.h>

#include "ClipEditorContent.h"
#include "ComponentTestHelpers.h"
#include "NoteEditorComponent.h"
#include "../common/LookAndFeel.h"
#include "../../models/EditUtilities.h"
#include "../../models/PsgClip.h"
#include "../../util/TestHelpers.h"

#include <functional>
#include <utility>

namespace MoTool::Tests {

using namespace tracktion::literals;

//==============================================================================
/** The note editor by itself, as the clip editor's panel holds it: on a time axis 400 px wide that shows the
    project's first eight seconds, 50 px a second, right of a keys' column of 60 px. Its notes' area is 240 px
    tall, twenty keys. The project plays 120 beats a minute, two a second.

    The track has the MIDI clips Verse, over the first four seconds, and Chorus, from 6 to 8 s. Verse has C4
    over its first half second and E4 from 1 to 2 s; Chorus has G4 from 6.5 to 7 s. */
class NoteEditorComponentTests : public juce::UnitTest
{
public:
    NoteEditorComponentTests() : UnitTest("NoteEditorComponent", "MoTool") {}

    /** Stands for the panel: counts what the editor leaves to it. */
    struct Holder : Component
    {
        void mouseWheelMove(const MouseEvent&, const MouseWheelDetails& details) override {
            ++wheels;
            lastWheel = details;
        }
        void mouseMagnify(const MouseEvent&, float) override { ++pinches; }

        int wheels = 0, pinches = 0;
        MouseWheelDetails lastWheel {};
    };

    static constexpr int keysWidth = 60, axisWidth = 400, height = 240;

    static tracktion::BeatPosition at(double beat) { return tracktion::BeatPosition::fromBeats(beat); }
    static tracktion::BeatDuration beats(double count) { return tracktion::BeatDuration::fromBeats(count); }

    static ValueTree put(tracktion::MidiClip& clip, int key, double start, double length) {
        return clip.getSequence().addNote(key, at(start), beats(length), 100, 0, nullptr)->state;
    }

    void runTest() override {
        auto& engine = *tracktion::Engine::getEngines()[0];
        auto edit = tracktion::Edit::createSingleTrackEdit(engine);
        auto* track = tracktion::getAudioTracks(*edit)[0];
        tracktion::MidiClip::Ptr verse = track->insertMIDIClip("Verse", {0_tp, 4_tp}, nullptr);
        tracktion::MidiClip::Ptr chorus = track->insertMIDIClip("Chorus", {6_tp, 8_tp}, nullptr);
        const auto c4 = put(*verse, 60, 0.0, 1.0);
        const auto e4 = put(*verse, 64, 2.0, 2.0);
        const auto g4 = put(*chorus, 67, 1.0, 1.0);
        tracktion::SelectionManager selection(engine);
        TestHelpers::flushMessageQueue();
        auto& undo = edit->getUndoManager();
        undo.clearUndoHistory();

        EditViewState view(*edit, selection);
        // As the pictures below have them, whatever a test before this one or the user chose
        const auto wereKeys = getNoteKeys(engine);
        const auto wereLanes = getNoteLanes(engine);
        setNoteKeys(engine, NoteKeys::piano);
        setNoteLanes(engine, NoteLanes::piano);
        const ScopeGuard restoreLook {[&] {
            setNoteKeys(engine, wereKeys);
            setNoteLanes(engine, wereLanes);
        }};
        const auto light = Colors::Theme::light, primary = Colors::Theme::primary;
        const auto noteOf = [](TrackNotes& notes, const ValueTree& state) {
            for (const auto& note : notes.getNotes())
                if (note.state == state)
                    return note;
            return TrackNotes::Note {};
        };

        beginTest("Without a clip there are no notes, and it paints");
        {
            ZoomViewState zoom {*edit, ValueTree(IDs::ZOOMVIEWSTATE)};
            TimelineGrid grid(view, zoom);
            NoteEditorComponent editor(view, grid);
            editor.setLeftColumnWidth(keysWidth);
            editor.setSize(keysWidth + axisWidth, height);
            expect(editor.getTrackNotes() == nullptr);
            expect(! zoom.hasViewY(), "nothing to centre: the edit gets no pitch scroll");
            expect(! snapshotOf(editor).getPixelAt(200, 100).isTransparent());
            editor.setClip(verse.get());
            expect(editor.getTrackNotes() != nullptr);
            editor.setClip(nullptr);
            expect(editor.getTrackNotes() == nullptr, "nor after its clip is taken away");
            expect(snapshotOf(editor).getPixelAt(135, 96) != light);
        }

        beginTest("A clip opened in an edit that has no pitch scroll has its notes in the middle of the keys shown");
        {
            ZoomViewState zoom {*edit, ValueTree(IDs::ZOOMVIEWSTATE)};
            TimelineGrid grid(view, zoom);
            NoteEditorComponent editor(view, grid);
            editor.setLeftColumnWidth(keysWidth);
            editor.setClip(verse.get());
            expect(! zoom.hasViewY(), "not before there is a height to centre them in");
            editor.setSize(keysWidth + axisWidth, height);
            expect(zoom.hasViewY(), "the edit has a pitch scroll from now on");
            const auto axis = editor.getPitchAxis();
            expectEquals(axis.getViewHeight(), height);
            expectEquals(zoom.getViewY(), 52.5, "C4 to E4, five lanes of twenty: seven and a half under them");
            expectEquals(axis.getBottomKey(), 52.5);
            expectEquals(axis.yOfKey(64), 90.0f, "as far from the top");
            expectEquals(static_cast<float>(height) - (axis.yOfKey(60) + MidiPitchAxis::defaultKeyHeight), 90.0f,
                         "as from the bottom");
            expect(! undo.canUndo(), "which is no edit to undo");

            // The other clip's notes are not what is centred, and a scroll once there stays
            editor.setClip(chorus.get());
            expectEquals(zoom.getViewY(), 52.5, "another clip opened later keeps the scroll");
        }
        {
            ZoomViewState zoom {*edit, ValueTree(IDs::ZOOMVIEWSTATE)};
            TimelineGrid grid(view, zoom);
            NoteEditorComponent editor(view, grid);
            editor.setSize(keysWidth + axisWidth, height);
            editor.setClip(chorus.get());
            expectEquals(zoom.getViewY(), 57.5, "Chorus alone: G4's lane in the middle, not Verse's notes");
        }
        {
            tracktion::MidiClip::Ptr empty = track->insertMIDIClip("Empty", {4_tp, 5_tp}, nullptr);
            ZoomViewState zoom {*edit, ValueTree(IDs::ZOOMVIEWSTATE)};
            TimelineGrid grid(view, zoom);
            NoteEditorComponent editor(view, grid);
            editor.setSize(keysWidth + axisWidth, height);
            editor.setClip(empty.get());
            expectEquals(zoom.getViewY(), 50.5, "a clip without notes: middle C's lane in the middle");
            expectEquals(editor.getPitchAxis().yOfKey(MidiPitchAxis::middleC), 114.0f);
            empty->removeFromParent();
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
        }
        {
            ValueTree saved(IDs::ZOOMVIEWSTATE);
            saved.setProperty(IDs::viewY, 30.0, nullptr);
            ZoomViewState zoom {*edit, saved};
            TimelineGrid grid(view, zoom);
            NoteEditorComponent editor(view, grid);
            editor.setSize(keysWidth + axisWidth, height);
            editor.setClip(verse.get());
            expectEquals(zoom.getViewY(), 30.0, "a pitch scroll saved with the edit is kept, wherever the notes are");
            expectEquals(editor.getPitchAxis().getBottomKey(), 30.0);
        }

        // The editor the rest is about, in what stands for its panel
        ValueTree zoomState(IDs::ZOOMVIEWSTATE);
        ZoomViewState zoom {*edit, zoomState};
        zoom.setViewWidthPx(axisWidth);
        zoom.setRange({0_tp, 8_tp});
        TimelineGrid grid(view, zoom);
        Holder holder;
        NoteEditorComponent editor(view, grid);
        holder.addAndMakeVisible(editor);
        holder.setSize(keysWidth + axisWidth, height);
        editor.setLeftColumnWidth(keysWidth);
        editor.setBounds(holder.getLocalBounds());
        editor.setClip(verse.get());
        TestHelpers::flushMessageQueue();
        auto& notes = *editor.getTrackNotes();
        expectEquals(zoom.getViewY(), 52.5);

        beginTest("A note's rectangle is at its time in the project by the editor's zoom, and in its key's lane");
        {
            const auto bounds = editor.getNoteBounds(noteOf(notes, e4));
            expect(bounds == Rectangle<float>(110.0f, 90.0f, 50.0f, 12.0f), bounds.toString());
            expect(editor.getNoteBounds(noteOf(notes, c4)) == Rectangle<float>(60.0f, 138.0f, 25.0f, 12.0f),
                   "a note at the project's start begins where the keys end");
            expect(editor.getNoteBounds(noteOf(notes, g4)) == Rectangle<float>(385.0f, 54.0f, 25.0f, 12.0f),
                   "a note of another clip of the track, at its own time in the project");

            const auto image = snapshotOf(editor);
            expect(image.getPixelAt(135, 96) == light,
                   "E4 is drawn there, lit: " + image.getPixelAt(135, 96).toString());
            expect(image.getPixelAt(112, 100) == light && image.getPixelAt(157, 92) == light, "from end to end");
            expect(image.getPixelAt(72, 144) == light, "and C4");
            expect(image.getPixelAt(105, 96) != light && image.getPixelAt(165, 96) != light, "no further");
            expect(image.getPixelAt(135, 84) != light && image.getPixelAt(135, 108) != light,
                   "nor in the lanes next to its own");
            expect(image.getPixelAt(135, 90) != light, "the line over its lane stays");

            // Zoomed in to two seconds from 1.5 s: 200 px a second, E4 from before the view's start to 100 px
            zoom.setRange({tracktion::TimePosition::fromSeconds(1.5), tracktion::TimePosition::fromSeconds(3.5)});
            const auto zoomed = editor.getNoteBounds(noteOf(notes, e4));
            expect(zoomed == Rectangle<float>(-40.0f, 90.0f, 200.0f, 12.0f), zoomed.toString());
            const auto closeUp = snapshotOf(editor);
            expect(closeUp.getPixelAt(100, 96) == light && closeUp.getPixelAt(155, 96) == light
                   && closeUp.getPixelAt(165, 96) != light);
            expect(closeUp.getPixelAt(62, 96) == light, "from the notes' left edge");
            expect(closeUp.getPixelAt(58, 96) != light && closeUp.getPixelAt(30, 96) != light,
                   "a note that starts before the view is not drawn over the keys");
            zoom.setRange({0_tp, 8_tp});
        }

        beginTest("The notes of every MIDI clip of the track are drawn: the open clip's lit, the others' dimmer");
        {
            // Each note beside its own lane, between the grid's lines: E4 in Verse, G4 in Chorus
            const auto isDim = [&](const Image& image, int x, int laneX, int y) {
                const float note = image.getPixelAt(x, y).getBrightness();
                return note > image.getPixelAt(laneX, y).getBrightness() + 0.1f && note < light.getBrightness() - 0.1f;
            };
            const auto image = snapshotOf(editor);
            expect(image.getPixelAt(141, 96) == light, "Verse's E4 is lit");
            expect(image.getPixelAt(397, 60) != light, "Chorus's G4 is not");
            expect(isDim(image, 397, 430, 60), "it is drawn, dimmer: " + image.getPixelAt(397, 60).toString());

            editor.setClip(chorus.get());
            const auto other = snapshotOf(editor);
            expect(other.getPixelAt(397, 60) == light, "Chorus opened, its note is the lit one");
            expect(isDim(other, 141, 180, 96), "and Verse's are dim: " + other.getPixelAt(141, 96).toString());
            expectEquals(zoom.getViewY(), 52.5, "the keys stay where they were");
            editor.setClip(verse.get());
        }

        beginTest("A selected note has a colour of its own, in the open clip and in another");
        {
            notes.selectOnly(e4);
            auto image = snapshotOf(editor);
            expect(image.getPixelAt(135, 96) == primary, image.getPixelAt(135, 96).toString());
            expect(image.getPixelAt(72, 144) == light, "the others keep theirs");
            const auto dim = image.getPixelAt(397, 60);
            notes.toggle(g4);
            image = snapshotOf(editor);
            const auto selectedDim = image.getPixelAt(397, 60);
            expect(selectedDim != dim && selectedDim != primary
                       && selectedDim.getSaturation() > dim.getSaturation() + 0.2f,
                   "a selected note of another clip, in that colour and dim: " + selectedDim.toString());
            expect(image.getPixelAt(135, 96) == primary, "both are selected");
            notes.deselectAll();
            image = snapshotOf(editor);
            expect(image.getPixelAt(135, 96) == light);
            TestHelpers::flushMessageQueue();
        }

        beginTest("Each clip of the track has its extent marked under the notes, and one without notes here is named");
        {
            const auto image = snapshotOf(editor);
            // Rows of one lane, between the grid's lines: in Verse, in the gap, in Chorus and after it
            const auto inVerse = image.getPixelAt(232, 200), inGap = image.getPixelAt(307, 200);
            const auto inChorus = image.getPixelAt(432, 200);
            expect(inVerse == inGap && inChorus == inGap, "no clip's colour over the lanes");
            expect(image.getPixelAt(60, 200) != image.getPixelAt(62, 200), "an edge where Verse starts");
            expect(image.getPixelAt(259, 200) != image.getPixelAt(257, 200), "and where it ends");

            // In the same place a PSG clip, then a MIDI clip of the same name: only the first is named
            const uZX::PsgRegsFrame tone {{uZX::PsgRegType::VolumeA, 15}};
            uZX::PsgData data {std::vector<uZX::PsgRegsFrame>(50, tone), {50.0, 1}};
            tracktion::Clip::Ptr tune = PsgClip::insertTo(*track, data, {{4_tp, 5_tp}, {}}, "Tune");
            TestHelpers::flushMessageQueue();
            const auto withTune = snapshotOf(editor);
            tune->removeFromParent();
            tune = track->insertMIDIClip("Tune", {4_tp, 5_tp}, nullptr);
            TestHelpers::flushMessageQueue();
            const auto withNotes = snapshotOf(editor);
            // Inside the clip's edges: the rows in the middle, where a name is written lighter than any lane or
            // line, and the rows under them
            const Rectangle<int> nameRows(262, 110, 46, 20), otherRows(262, 140, 46, 100);
            const auto lightest = [](const Image& in, Rectangle<int> area) {
                float most = 0.0f;
                for (int y = area.getY(); y < area.getBottom(); ++y)
                    for (int x = area.getX(); x < area.getRight(); ++x)
                        most = jmax(most, in.getPixelAt(x, y).getBrightness());
                return most;
            };
            expect(withTune.getPixelAt(309, 200) != inGap && withNotes.getPixelAt(309, 200) != inGap,
                   "the end of either is marked");
            expect(lightest(withTune, nameRows) > lightest(withTune, otherRows) + 0.2f, "the PSG clip has its name");
            expect(lightest(withNotes, nameRows) < lightest(withNotes, otherRows) + 0.1f, "the MIDI clip has none");
            expect(! differIn(withTune, withNotes, Rectangle<int>(0, 0, 260, height)), "nothing else differs");
            tune->removeFromParent();
            tune = nullptr;
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
        }

        beginTest("The keys stand at the notes' left edge, as wide as the timeline's, a lane's height each");
        {
            const auto image = snapshotOf(editor);
            constexpr int keysLeft = keysWidth - EditViewState::pianoKeysWidth;
            expect(image.getPixelAt(keysLeft - 1, 144) == Colors::Theme::backgroundAlt, "nothing left of them");
            // The lanes of C4 (138 to 150) and C#4 above it: a white key, and a black one over the column's left
            expect(image.getPixelAt(keysLeft + 4, 144).getBrightness() > 0.75f, "C4 is a white key");
            expect(image.getPixelAt(keysLeft + 4, 132).getBrightness() < 0.35f, "C#4 a black one");
            expect(image.getPixelAt(keysLeft + 4, 96).getBrightness() > 0.75f, "E4 a white one, beside its note's lane");
            expect(image.getPixelAt(keysWidth - 1, 120).getBrightness() > 0.75f, "D4's reaches the column's edge");
            expect(image.getPixelAt(keysWidth + 2, 120).getBrightness() < 0.5f, "and the lanes start there");

            editor.setLeftColumnWidth(100);
            expectEquals(editor.getNoteBounds(noteOf(notes, c4)).getX(), 100.0f, "a wider column moves the notes");
            expect(snapshotOf(editor).getPixelAt(99, 120).getBrightness() > 0.75f);
            editor.setLeftColumnWidth(keysWidth);
        }

        beginTest("The keys and the lanes look as the timeline's do, in the project's key, and a right click has their menu");
        {
            editor.setBufferedToImage(true);  // what was painted last shows until the editor asks to be painted
            const auto shown = [&] {
                TestHelpers::flushMessageQueue();
                return holder.createComponentSnapshot(holder.getLocalBounds(), false, 1.0f);
            };
            const Rectangle<int> keysArea(keysWidth - EditViewState::pianoKeysWidth, 0, EditViewState::pianoKeysWidth, height);
            const Rectangle<int> lanesArea(keysWidth, 0, axisWidth, height);
            const auto piano = shown();
            const int blackEnd = keysWidth - 4;  // right of a piano's black key, in the lane of C#4
            expect(piano.getPixelAt(blackEnd, 129).getBrightness() > 0.75f);

            setNoteKeys(engine, NoteKeys::blocks);
            const auto blocks = shown();
            expect(blocks.getPixelAt(blackEnd, 129).getBrightness() < 0.35f, "a block is as wide as the column");
            expect(! differIn(piano, blocks, lanesArea));

            setNoteLanes(engine, NoteLanes::scale);
            const auto inC = shown();
            expect(! differIn(blocks, inC, lanesArea), "C major's rows are the piano's");
            const auto project = Helpers::getProjectTuning(*edit);
            auto inEb = project;
            inEb.tonic = Scale::Tonic(3);
            Helpers::setProjectTuning(*edit, inEb);
            const auto inOtherKey = shown();
            expect(differIn(inC, inOtherKey, lanesArea) && differIn(inC, inOtherKey, keysArea), "another key's are not");
            Helpers::setProjectTuning(*edit, project);
            expect(! differIn(inC, shown(), holder.getLocalBounds()), "and back");

            setNoteLanes(engine, NoteLanes::hidden);
            const auto noLanes = shown();
            expect(differIn(inC, noLanes, lanesArea));
            expect(noLanes.getPixelAt(135, 96) == light, "the notes stay without their lanes");
            setNoteKeys(engine, NoteKeys::hidden);
            expect(shown().getPixelAt(keysWidth - 4, 144) == Colors::Theme::backgroundAlt, "no keys");

            int menus = 0;
            const auto showMenu = std::exchange(editor.showMenu, [&](PopupMenu menu) {
                ++menus;
                expect(menu.containsAnyActiveItems());
            });
            for (const Point<float> point : {Point<float> {5.0f, 100.0f}, Point<float> {253.0f, 200.0f}}) {
                const auto e = mouseEventFor(editor, point, point, ModifierKeys(ModifierKeys::rightButtonModifier));
                editor.mouseDown(e);
                editor.mouseUp(e);
            }
            expectEquals(menus, 2, "over the left column, with the keys hidden too, and over the lanes");
            editor.showMenu = showMenu;

            setNoteKeys(engine, NoteKeys::piano);
            setNoteLanes(engine, NoteLanes::piano);
            expect(! differIn(piano, shown(), holder.getLocalBounds()));
            editor.setBufferedToImage(false);
            undo.clearUndoHistory();
        }

        beginTest("A wheel turned up or down scrolls the keys, over the notes and over the keys' column");
        {
            const auto start = zoom.getStart();
            const auto scale = zoom.getTimePerPixel();
            const auto turn = [&](Point<float> point, float deltaX, float deltaY, ModifierKeys mods = {}) {
                editor.mouseWheelMove(mouseEventFor(editor, point, point, mods), wheel(deltaX, deltaY));
            };
            edit->resetChangedStatus();
            turn({200.0f, 100.0f}, 0.0f, 0.12f);  // 24 px
            expectWithinAbsoluteError(zoom.getViewY(), 54.5, 1.0e-6, "up, towards the higher keys: two lanes");
            expectEquals(editor.getPitchAxis().yOfKey(64), 114.0f, "E4 is two lanes lower in the view");
            expect(editor.getNoteBounds(noteOf(notes, e4)) == Rectangle<float>(110.0f, 114.0f, 50.0f, 12.0f));
            expect(snapshotOf(editor).getPixelAt(135, 120) == light && snapshotOf(editor).getPixelAt(135, 96) != light,
                   "and so is its note");
            turn({10.0f, 100.0f}, 0.0f, -0.12f);
            expectWithinAbsoluteError(zoom.getViewY(), 52.5, 1.0e-6, "down again, over the keys");
            turn({200.0f, 100.0f}, 0.05f, -0.06f);
            expectWithinAbsoluteError(zoom.getViewY(), 51.5, 1.0e-6, "a turn more down than sideways is down");
            expectWithinAbsoluteError((double) zoomState[IDs::viewY], 51.5, 1.0e-6, "kept with the editor's zoom");
            expect(zoom.getStart() == start && zoom.getTimePerPixel() == scale, "time stays where it is");
            expectEquals(holder.wheels, 0, "none of it is left to the panel");

            turn({200.0f, 100.0f}, 0.0f, 100.0f);
            expectEquals(zoom.getViewY(), 108.0, "no further than the highest key at the top");
            expectEquals(editor.getPitchAxis().yOfKey(127), 0.0f);
            turn({200.0f, 100.0f}, 0.0f, -100.0f);
            expectEquals(zoom.getViewY(), 0.0, "nor than the lowest at the bottom");
            expectEquals(editor.getPitchAxis().yOfKey(0), static_cast<float>(height - MidiPitchAxis::defaultKeyHeight));
            expect(! undo.canUndo(), "scrolling the keys is no edit to undo");
            TestHelpers::flushMessageQueue();
            expect(! edit->hasChangedSinceSaved(), "nor a change to save by itself");

            beginTest("With the lowest key's lane in view it paints, and so does a view taller than all the keys");
            auto image = snapshotOf(editor);
            constexpr int onKeys = keysWidth - EditViewState::pianoKeysWidth + 4;
            expect(image.getPixelAt(onKeys, height - 6).getBrightness() > 0.75f, "the lowest key, a C, at the bottom");
            expect(! image.getPixelAt(200, height - 6).isTransparent());
            holder.setSize(keysWidth + axisWidth, 1600);
            editor.setBounds(holder.getLocalBounds());
            image = snapshotOf(editor);
            const int top = 1600 - MidiPitchAxis::numKeys * MidiPitchAxis::defaultKeyHeight;  // of the highest key's lane
            expectEquals(editor.getPitchAxis().yOfKey(127), static_cast<float>(top));
            expect(image.getPixelAt(onKeys, top + 6).getBrightness() > 0.75f, "the highest key, a G");
            expect(image.getPixelAt(onKeys, top - 6).getBrightness() < 0.5f, "above it no key");
            expect(image.getPixelAt(onKeys, top - 6) == Colors::Theme::backgroundAlt
                       && image.getPixelAt(200, top - 6) == image.getPixelAt(259, 6),
                   "nor a lane, a grid line or a clip's edge: the background");
            expect(image.getPixelAt(onKeys, 1594).getBrightness() > 0.75f, "the lowest at the bottom still");
            holder.setSize(keysWidth + axisWidth, height);
            editor.setBounds(holder.getLocalBounds());
            zoom.setViewY(52.5);

            beginTest("Turned sideways, or with Shift or Cmd, a wheel is the panel's, and so is a pinch");
            turn({200.0f, 100.0f}, 0.3f, 0.0f);
            expectEquals(holder.wheels, 1, "sideways");
            expectEquals(holder.lastWheel.deltaX, 0.3f);
            turn({200.0f, 100.0f}, 0.3f, 0.2f);
            expectEquals(holder.wheels, 2, "more sideways than up");
            turn({200.0f, 100.0f}, 0.0f, 0.3f, ModifierKeys::shiftModifier);
            expectEquals(holder.wheels, 3, "Shift");
            expectEquals(holder.lastWheel.deltaY, 0.3f, "as it was turned");
            turn({200.0f, 100.0f}, 0.0f, 0.3f, ModifierKeys::commandModifier);
            expectEquals(holder.wheels, 4, "Cmd");
            turn({10.0f, 100.0f}, 0.0f, 0.3f, ModifierKeys::commandModifier);
            expectEquals(holder.wheels, 5, "over the keys too: what the panel does with it there is the panel's");
            expectEquals(zoom.getViewY(), 52.5, "none of them scrolls the keys");
            editor.mouseMagnify(mouseEventFor(editor, {200.0f, 100.0f}, {200.0f, 100.0f}), 2.0f);
            expectEquals(holder.pinches, 1);
            expectEquals(zoom.getViewY(), 52.5);
        }

        beginTest("Resized, the editor keeps the key at its bottom edge");
        {
            const auto resize = [&](int newHeight) {
                holder.setSize(keysWidth + axisWidth, newHeight);
                editor.setBounds(holder.getLocalBounds());
            };
            resize(360);
            expectEquals(editor.getPitchAxis().getBottomKey(), 52.5);
            expectEquals(editor.getPitchAxis().yOfKey(64), 210.0f, "E4 as far above the bottom edge as before");
            resize(120);
            expectEquals(editor.getPitchAxis().getBottomKey(), 52.5);
            expectEquals(zoom.getViewY(), 52.5);

            // Scrolled to the top, then taller than the keys above its bottom edge: it shows the highest key at
            // its top, and what was saved comes back with the height
            resize(height);
            zoom.setViewY(108.0);
            resize(480);
            expectEquals(editor.getPitchAxis().getBottomKey(), 88.0, "forty lanes down from the top");
            expectEquals(zoom.getViewY(), 108.0, "the saved scroll is not rewritten by a resize");
            resize(height);
            expectEquals(editor.getPitchAxis().getBottomKey(), 108.0);
            zoom.setViewY(52.5);
        }

        beginTest("It is drawn again when a note, the selection, the zoom, the grid, the scroll or a clip changes");
        {
            // Buffered: what the editor painted last is shown until it asks to be painted again
            editor.setBufferedToImage(true);
            const auto shown = [&] { return holder.createComponentSnapshot(holder.getLocalBounds(), false, 1.0f); };
            expect(shown().getPixelAt(135, 96) == light);

            notes.selectOnly(e4);
            TestHelpers::flushMessageQueue();
            expect(shown().getPixelAt(135, 96) == primary, "a note selected");
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
            expect(shown().getPixelAt(135, 96) == light, "and not");

            const auto added = put(*verse, 62, 4.0, 1.0);  // D4 from 2 to 2.5 s: 160 to 185 px, its lane from 114
            TestHelpers::flushMessageQueue();
            expect(shown().getPixelAt(172, 120) == light, "a note added");
            verse->getSequence().removeNote(*verse->getSequence().getNoteFor(added), nullptr);
            TestHelpers::flushMessageQueue();
            expect(shown().getPixelAt(172, 120) != light, "and removed");

            zoom.setRange({1_tp, 9_tp});
            TestHelpers::flushMessageQueue();
            expect(shown().getPixelAt(85, 96) == light && shown().getPixelAt(135, 96) != light,
                   "the zoom moved: a second earlier");
            zoom.setRange({0_tp, 8_tp});
            TestHelpers::flushMessageQueue();
            expect(shown().getPixelAt(135, 96) == light, "and back");

            editor.mouseWheelMove(mouseEventFor(editor, {200.0f, 100.0f}, {200.0f, 100.0f}), wheel(0.0f, 0.12f));
            expect(shown().getPixelAt(135, 120) == light && shown().getPixelAt(135, 96) != light, "the keys scrolled");
            zoom.setViewY(52.5);
            editor.repaint();

            // The grid's lines alone. A second across the view: at 50 frames a second a beat's fifths have
            // lines, at 60 its halves
            zoom.setRange({0_tp, 1_tp});
            TestHelpers::flushMessageQueue();
            const auto fifths = shown();
            Helpers::setProjectFps(*edit, 60.0);
            expect(differIn(fifths, shown(), Rectangle<int>(keysWidth, 0, axisWidth, height)), "the grid changed");
            Helpers::setProjectFps(*edit, 50.0);
            zoom.setRange({0_tp, 8_tp});
            TestHelpers::flushMessageQueue();
            expect(shown().getPixelAt(135, 96) == light);

            // A clip that TrackNotes knows nothing of: a PSG clip, which has its extent marked
            const uZX::PsgRegsFrame tone {{uZX::PsgRegType::VolumeA, 15}};
            uZX::PsgData data {std::vector<uZX::PsgRegsFrame>(50, tone), {50.0, 1}};
            const auto before = shown();
            tracktion::Clip::Ptr tune = PsgClip::insertTo(*track, data, {{4_tp, 5_tp}, {}}, "Tune");
            const Rectangle<int> first(262, 180, 48, 40), second(312, 180, 48, 40);  // to its end's line
            const auto withTune = shown();
            expect(differIn(before, withTune, first), "a clip added to the track");
            tune->setStart(5_tp, false, true);
            const auto moved = shown();
            expect(! differIn(before, moved, first) && differIn(before, moved, second), "moved");
            undo.beginNewTransaction();
            tune->removeFromParent();
            expect(! differIn(before, shown(), holder.getLocalBounds()), "and removed");
            tune = nullptr;
            expect(undo.undo());  // the clip's tree comes back whole: nothing of it changes after it is added
            expect(differIn(before, shown(), second), "and brought back by an undo");
            expect(undo.redo());
            expect(! differIn(before, shown(), holder.getLocalBounds()));
            TestHelpers::flushMessageQueue();
            editor.setBufferedToImage(false);
            undo.clearUndoHistory();
        }

        beginTest("It tells when its notes or the selected ones change, for what draws the same notes beside it");
        {
            int told = 0;
            editor.onNotesChange = [&told] { ++told; };
            const auto wasTold = [&] {
                TestHelpers::flushMessageQueue();
                return std::exchange(told, 0) > 0;
            };
            expect(! wasTold(), "not while nothing changes");
            notes.selectOnly(e4);
            expect(wasTold(), "a note selected");
            notes.deselectAll();
            expect(wasTold(), "and not");
            auto* note = verse->getSequence().getNoteFor(e4);
            note->setVelocity(40, nullptr);
            expect(wasTold(), "a note's velocity");
            note->setVelocity(100, nullptr);
            expect(wasTold());
            const auto added = put(*verse, 62, 4.0, 1.0);
            expect(wasTold(), "a note added");
            verse->getSequence().removeNote(*verse->getSequence().getNoteFor(added), nullptr);
            expect(wasTold(), "and removed");
            zoom.setRange({1_tp, 9_tp});
            zoom.setRange({0_tp, 8_tp});
            expect(! wasTold(), "the zoom is not the notes': who draws by it hears of it from the zoom");
            editor.onNotesChange = nullptr;
            undo.clearUndoHistory();
        }

        // Presses, as the mouse's: at points of the editor, with the left button unless said. On C4 and E4 of
        // the open clip and on Chorus's G4; and on an empty lane, 3.86 s in, a beat's line being at 4 s
        using Trees = std::vector<ValueTree>;
        const ModifierKeys left {ModifierKeys::leftButtonModifier};
        const ModifierKeys withCmd {ModifierKeys::leftButtonModifier | ModifierKeys::commandModifier};
        const ModifierKeys withShift {ModifierKeys::leftButtonModifier | ModifierKeys::shiftModifier};
        const ModifierKeys rightButton {ModifierKeys::rightButtonModifier};
        editor.showMenu = [](PopupMenu) {};  // a right click's: none on the screen
        const Point<float> onC4 {72.0f, 144.0f}, onE4 {135.0f, 96.0f}, onG4 {397.0f, 60.0f}, emptyLane {253.0f, 200.0f};
        const KeyPress esc {KeyPress::escapeKey};
        auto& transport = edit->getTransport();
        const Mouse mouse {editor};
        const auto selected = [&] { return notes.getSelectedNotes(); };
        const auto seconds = [&] { return transport.getPosition().inSeconds(); };
        // A selected note's colour under a rectangle's veil, which lightens it a little; a note that is not
        // selected is white there too
        const auto isSelectedColour = [&](Colour pixel) {
            return std::abs(pixel.getRed() - primary.getRed()) + std::abs(pixel.getGreen() - primary.getGreen())
                       + std::abs(pixel.getBlue() - primary.getBlue())
                   < 90;
        };

        beginTest("A click on a note selects it alone");
        {
            expect(editor.hasNoteAt(onE4) && editor.hasNoteAt(onC4) && editor.hasNoteAt(onG4));
            expect(! editor.hasNoteAt(emptyLane) && ! editor.hasNoteAt({30.0f, 96.0f}), "a lane, and the keys beside E4");
            transport.setPosition(1_tp);
            mouse.press(onE4);
            expect(selected() == Trees {e4}, "when the button goes down");
            mouse.release(onE4, onE4);
            expect(selected() == Trees {e4});
            expect(selection.getNumObjectsSelected() == 1
                       && selection.getFirstItemOfType<tracktion::SelectedMidiEvents>() != nullptr,
                   "in the SelectionManager, where Delete finds it");
            mouse.click(onC4);
            expect(selected() == Trees {c4}, "another, alone");
            mouse.click(onG4);
            expect(selected() == Trees {g4}, "a note of another clip of the track");

            // From the pixel of its start to the one before its end's, in its lane's rows
            mouse.click({110.0f, 90.0f});
            expect(selected() == Trees {e4}, "its first pixel");
            mouse.click(onC4);
            mouse.click({159.0f, 101.0f});
            expect(selected() == Trees {e4}, "its last");
            expectEquals(seconds(), 1.0, "a click on a note moves no playhead");

            mouse.click(onE4, rightButton);
            mouse.click({30.0f, 144.0f});
            expect(selected() == Trees {e4}, "the menu's button selects nothing, nor does a press on the keys");
            mouse.doubleClick({30.0f, 96.0f});
            expectEquals((int) notes.getNotes().size(), 3, "and the keys delete nothing");
            expectEquals(seconds(), 1.0);
            expect(! undo.canUndo(), "selecting is no edit to undo");
            notes.deselectAll();
        }

        beginTest("A note is pressed on the pixels it is drawn on");
        {
            // A view that has E4 from 109.4 to 159.4 px: it is drawn on the pixels 109 to 158. Selected, it has
            // an edge of the light colour around the accent one
            zoom.setRange({tracktion::TimePosition::fromSeconds(0.012), tracktion::TimePosition::fromSeconds(8.012)});
            const auto cursorAt = [&](Point<float> point) {
                editor.mouseMove(mouseEventFor(editor, point, point, ModifierKeys()));
                return editor.getMouseCursor();
            };
            mouse.click(onE4);
            const auto image = snapshotOf(editor);
            const auto isOfNote = [&](int x) { return image.getPixelAt(x, 96) == light || isSelectedColour(image.getPixelAt(x, 96)); };
            expect(isOfNote(109) && isOfNote(110) && isOfNote(158), "drawn from 109 to 158");
            expect(! isOfNote(108) && ! isOfNote(159), "and no further");
            expect(editor.hasNoteAt({109.0f, 96.0f}) && editor.hasNoteAt({158.9f, 96.0f}), "pressed on its first pixel and its last");
            expect(! editor.hasNoteAt({108.9f, 96.0f}) && ! editor.hasNoteAt({159.0f, 96.0f}), "and on none beside them");
            expect(cursorAt({158.0f, 96.0f}) == MouseCursor::LeftRightResizeCursor, "its last pixel is its end's");

            // A note that follows it end to end is drawn from 159: that pixel is its own, and not the first's end
            const auto next = put(*verse, 64, 4.0, 1.0);
            TestHelpers::flushMessageQueue();
            mouse.click({159.0f, 96.0f});
            expect(selected() == Trees {next}, "the first pixel of the note that follows");
            expect(cursorAt({164.0f, 96.0f}) == MouseCursor::LeftRightResizeCursor
                   && cursorAt({165.0f, 96.0f}) == MouseCursor::NormalCursor, "its first 6 are its start");
            mouse.click({158.0f, 96.0f});
            expect(selected() == Trees {e4});

            // A note narrower than a pixel is drawn on one, and is pressed and moved there
            const auto brief = put(*verse, 62, 6.0, 0.002);  // 3 s in: 209.4 px, and a twentieth of a pixel long
            TestHelpers::flushMessageQueue();
            expect(snapshotOf(editor).getPixelAt(209, 120) == light && snapshotOf(editor).getPixelAt(210, 120) != light);
            expect(editor.hasNoteAt({209.0f, 120.0f}) && ! editor.hasNoteAt({208.0f, 120.0f}) && ! editor.hasNoteAt({210.0f, 120.0f}));
            mouse.click({209.0f, 120.0f});
            expect(selected() == Trees {brief});
            expect(cursorAt({209.0f, 120.0f}) == MouseCursor::NormalCursor, "its left half moves it");
            expect(cursorAt({209.6f, 120.0f}) == MouseCursor::LeftRightResizeCursor, "and its right half is its end");

            // One two pixels wide, from 234.4 px, is drawn on 234 and 235: the first moves it, the second is its end
            const auto narrow = put(*verse, 62, 7.0, 0.08);
            TestHelpers::flushMessageQueue();
            expect(cursorAt({234.0f, 120.0f}) == MouseCursor::NormalCursor
                   && cursorAt({235.0f, 120.0f}) == MouseCursor::LeftRightResizeCursor);
            expect(! editor.hasNoteAt({236.0f, 120.0f}));

            // Of two notes that sound together on a key, the one drawn last is on top
            const auto later = put(*verse, 60, 0.5, 1.0);  // from 0.25 s, 71.9 px: half a beat into C4
            TestHelpers::flushMessageQueue();
            mouse.click({75.0f, 144.0f});
            expect(selected() == Trees {later}, "where both are");
            mouse.click({66.0f, 144.0f});
            expect(selected() == Trees {c4}, "where the first is alone");

            for (const auto& added : {next, brief, narrow, later})
                verse->getSequence().removeNote(*verse->getSequence().getNoteFor(added), nullptr);
            zoom.setRange({0_tp, 8_tp});
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
            expectEquals((int) notes.getNotes().size(), 3);
            expectEquals(seconds(), 1.0);

            // A pointer between two pixels is in the one it has passed: there a click on a lane seeks, and a
            // rectangle's edge ends
            mouse.click({253.6f, 200.0f}, withCmd);
            expectWithinAbsoluteError(seconds(), 3.86, 1.0e-9, "the frame of the pixel 253");
            mouse.dragTo({95.0f, 85.0f}, {110.6f, 110.0f});
            expect(selected().empty(), "a rectangle to E4's first pixel, 110, does not have it yet");
            mouse.dragTo({95.0f, 85.0f}, {111.0f, 110.0f});
            expect(selected() == Trees {e4});
            transport.setPosition(1_tp);
            notes.deselectAll();
            expect(! undo.canUndo());
        }

        beginTest("A press on a note selects as NotePress says: Cmd and Shift when the button goes down, a click when it is let go");
        {
            mouse.click(onC4);
            mouse.click(onE4, withShift);
            mouse.click(onG4, withCmd);
            expect(selected() == Trees {c4, e4, g4}, "added, one of another clip too");
            mouse.press(onE4, withCmd);
            expect(selected() == Trees {c4, g4}, "taken out when the button goes down");
            mouse.release(onE4, onE4, withCmd);
            expect(selected() == Trees {c4, g4}, "and the release does not select it alone");

            // A drag is for all the selected notes: here one that comes back to where it began, which moves nothing
            mouse.press(onG4);
            mouse.drag(onG4, onG4 + Point<float>(-30.0f, 0.0f));
            mouse.drag(onG4, onG4);
            mouse.release(onG4, onG4);
            expect(selected() == Trees {c4, g4}, "dragged, they all stay selected");
            mouse.dragBy(onG4, {3.0f, 0.0f});
            expect(selected() == Trees {g4}, "a hand's tremble is a click: that note alone");
            expect(! undo.canUndo());
            notes.deselectAll();
        }

        beginTest("A click on an empty lane moves the playhead there when it is let go, and no note is selected any more");
        {
            const int x = roundToInt(emptyLane.x) - keysWidth;
            const double snapped = grid.playheadTimeAtX(x, left).inSeconds();
            const double between = grid.playheadTimeAtX(x, withCmd).inSeconds();
            expectEquals(snapped, 4.0, "what a click on the tracks gives there: the grid's line next to it");
            expectWithinAbsoluteError(between, 3.86, 1.0e-9, "and with Cmd the frame under it");

            transport.setPosition(1_tp);
            mouse.click(onE4);
            mouse.press(emptyLane);
            expect(transport.getPosition() == 1_tp && selected() == Trees {e4}, "pressed, nothing yet");
            mouse.release(emptyLane, emptyLane);
            expectWithinAbsoluteError(seconds(), snapped, 1.0e-9, "let go: as a click on the tracks, on the grid");
            expect(selected().empty() && selection.getNumObjectsSelected() == 0, "and the selection is cleared");

            transport.setPosition(1_tp);
            mouse.dragTo(emptyLane, emptyLane + Point<float>(2.0f, 3.0f));
            expectWithinAbsoluteError(seconds(), snapped, 1.0e-9, "with a tremble too, to where the button went down");

            // With Shift or Cmd a press adds to what is selected: here nothing, and the notes stay
            mouse.click(onE4);
            mouse.click(emptyLane, withCmd);
            expectWithinAbsoluteError(seconds(), between, 1.0e-9, "Cmd: between the grid's lines, as on the tracks");
            expect(selected() == Trees {e4}, "and the selected note stays");
            mouse.click(emptyLane, withShift);
            expectWithinAbsoluteError(seconds(), snapped, 1.0e-9, "Shift");
            expect(selected() == Trees {e4}, "it stays too");

            selection.selectOnly(*verse);
            mouse.click(emptyLane);
            expect(selection.isSelected(verse.get()), "a selected clip stays selected: no note was");

            transport.setPosition(1_tp);
            mouse.click({30.0f, 200.0f});
            mouse.click(emptyLane, rightButton);
            expectEquals(seconds(), 1.0, "the keys and the menu's button move no playhead");
            selection.deselectAll();
            expect(! undo.canUndo());
        }

        beginTest("A drag on an empty lane selects the notes in its rectangle when it is let go, and until then nothing");
        {
            // Around E4: from the lane over it to the one under it
            const Point<float> from {100.0f, 80.0f}, to {170.0f, 110.0f};
            const Rectangle<int> leftEdge {100, 80, 1, 9}, inside {102, 82, 6, 6}, beside {90, 80, 9, 9};
            transport.setPosition(1_tp);
            notes.selectOnly(c4);
            TestHelpers::flushMessageQueue();
            const auto before = snapshotOf(editor);
            mouse.press(from);
            mouse.drag(from, to);
            expect(selected() == Trees {c4}, "dragged, the selection is as it was");
            auto dragged = snapshotOf(editor);
            expect(isSelectedColour(dragged.getPixelAt(135, 96)),
                   "the note it would select is drawn selected: " + dragged.getPixelAt(135, 96).toString());
            expect(dragged.getPixelAt(72, 144) == light, "and the one it would not, as not selected");
            expect(differIn(before, dragged, leftEdge) && differIn(before, dragged, inside), "the rectangle is drawn");
            expect(! differIn(before, dragged, beside), "from where the button went down");
            mouse.release(from, to);
            expect(selected() == Trees {e4}, "let go: the note in it, alone");
            expectEquals(seconds(), 1.0, "a drag moves no playhead");
            TestHelpers::flushMessageQueue();
            const auto after = snapshotOf(editor);
            expect(! differIn(before, after, leftEdge) && ! differIn(before, after, inside), "the rectangle is gone");

            // With Shift or Cmd it adds: what was selected is drawn selected with it, and stays
            notes.selectOnly(c4);
            mouse.press(from, withShift);
            mouse.drag(from, to, withShift);
            dragged = snapshotOf(editor);
            expect(isSelectedColour(dragged.getPixelAt(135, 96)) && dragged.getPixelAt(72, 144) == primary,
                   "drawn with the rest");
            expect(selected() == Trees {c4});
            mouse.release(from, to, withShift);
            expect(selected() == Trees {c4, e4}, "Shift adds its notes");
            mouse.dragTo({300.0f, 30.0f}, {450.0f, 80.0f}, withCmd);
            expect(selected() == Trees {c4, e4, g4}, "Cmd too, in another clip");
            mouse.dragTo({300.0f, 150.0f}, {350.0f, 200.0f}, withShift);
            expect(selected() == Trees {c4, e4, g4}, "an empty one adds nothing and takes nothing out");
            mouse.dragTo({300.0f, 150.0f}, {350.0f, 200.0f});
            expect(selected().empty(), "and without Shift it leaves none selected");

            // Exactly the notes that sound in its time on the keys of its lanes. E4 is 110 to 160 px, in the
            // lane from 90 to 102; C4 60 to 85 px, from 138; Chorus's G4 385 to 410 px, from 54
            struct Dragged
            {
                Point<float> from, to;
                Trees expected;
                String what;
            };
            const Dragged all[] {
                {{90.0f, 40.0f}, {420.0f, 160.0f}, {e4, g4}, "over two clips, C4 left of it"},
                {{420.0f, 160.0f}, {70.0f, 40.0f}, {c4, e4, g4}, "up and to the left, into C4"},
                {{200.0f, 97.0f}, {150.0f, 95.0f}, {e4}, "into a part of a note"},
                {{200.0f, 97.0f}, {161.0f, 95.0f}, {}, "up to a note's end"},
                {{200.0f, 110.0f}, {130.0f, 103.0f}, {}, "in the lane under a note"},
                {{200.0f, 110.0f}, {130.0f, 102.0f}, {}, "up to that lane's top row"},
                {{200.0f, 110.0f}, {130.0f, 101.0f}, {e4}, "up into its lane"},
                {{200.0f, 80.0f}, {130.0f, 89.0f}, {}, "in the lane over it"},
                {{200.0f, 80.0f}, {130.0f, 90.0f}, {e4}, "down into its lane"},
                {{135.0f, 80.0f}, {135.0f, 120.0f}, {e4}, "straight down across it"},
                {{100.0f, 80.0f}, {-50.0f, 300.0f}, {c4}, "out over the keys and under the editor: as far as the lanes go"},
                {{300.0f, 30.0f}, {900.0f, 60.0f}, {g4}, "out past the right edge"},
            };
            for (const auto& each : all) {
                notes.selectOnly(c4);
                mouse.dragTo(each.from, each.to);
                expect(selected() == each.expected, each.what + ": " + String((int) selected().size()) + " selected");
            }

            // The lane at the bottom edge is the last that shows. With key 52's lane the last, 228 to 240, a
            // rectangle down to the edge has its note and not key 51's under it
            zoom.setViewY(52.0);
            const auto low = put(*verse, 52, 6.0, 1.0), lower = put(*verse, 51, 6.0, 1.0);  // 3 to 3.5 s: 210 to 235 px
            TestHelpers::flushMessageQueue();
            mouse.dragTo({200.0f, 200.0f}, {250.0f, 400.0f});
            expect(selected() == Trees {low}, "the lowest lane in view, and none under it");
            for (const auto& note : {low, lower})
                verse->getSequence().removeNote(*verse->getSequence().getNoteFor(note), nullptr);
            zoom.setViewY(52.5);
            TestHelpers::flushMessageQueue();

            expectEquals(seconds(), 1.0, "none of them moved the playhead");
            expect(! undo.canUndo(), "or wrote anything");
            notes.deselectAll();
        }

        beginTest("Esc gives the press up: the selection is as it was, and the rest of the gesture does nothing");
        {
            const Point<float> from {100.0f, 80.0f}, to {170.0f, 110.0f};
            expect(! editor.keyPressed(esc), "with no button down Esc is not the editor's");
            transport.setPosition(1_tp);
            notes.selectOnly(c4);
            TestHelpers::flushMessageQueue();
            const auto before = snapshotOf(editor);
            mouse.press(from);
            for (const int code : {KeyPress::spaceKey, KeyPress::deleteKey, KeyPress::backspaceKey, KeyPress::homeKey,
                                   KeyPress::tabKey, KeyPress::returnKey})
                expect(! editor.keyPressed(KeyPress(code)), "every other key but the arrows goes on to the app's commands");
            mouse.drag(from, to);
            expect(differIn(before, snapshotOf(editor), editor.getLocalBounds()));
            expect(editor.keyPressed(esc), "with a button down the key is taken");
            expect(selected() == Trees {c4}, "the selection as it was");
            expect(! differIn(before, snapshotOf(editor), editor.getLocalBounds()), "and what is drawn");
            mouse.drag(from, {300.0f, 200.0f});
            expect(! differIn(before, snapshotOf(editor), editor.getLocalBounds()), "what follows draws no rectangle");
            mouse.release(from, {300.0f, 200.0f});
            expect(selected() == Trees {c4}, "and selects nothing");
            expectEquals(seconds(), 1.0, "nor is it a click that moves the playhead");
            expect(! editor.keyPressed(esc), "a second Esc is not taken");

            mouse.press(emptyLane);
            expect(editor.keyPressed(esc), "a press that is no drag yet is given up too");
            mouse.release(emptyLane, emptyLane);
            expect(transport.getPosition() == 1_tp && selected() == Trees {c4}, "and is no click");

            mouse.click(onE4, withCmd);
            mouse.press(onE4);
            expect(editor.keyPressed(esc));
            mouse.release(onE4, onE4);
            expect(selected() == Trees {c4, e4}, "nor does a press on a selected note then select it alone");

            // A press whose release never came is given up by the next
            mouse.press(from);
            mouse.drag(from, to);
            mouse.press(onG4, withCmd);
            expect(selected() == Trees {c4, e4, g4}, "the rectangle selected nothing, and the new press is a press");
            mouse.release(onG4, onG4, withCmd);

            selection.selectOnly(*verse);
            mouse.press(from);
            mouse.drag(from, to);
            expect(selection.isSelected(verse.get()), "a selected clip stays selected while a rectangle is dragged");
            expect(editor.keyPressed(esc));
            expect(selection.isSelected(verse.get()), "and when it is given up");
            selection.deselectAll();
            expect(! undo.canUndo());
        }

        beginTest("From a press to its end the view is held, however the press ends");
        {
            // A stopped playhead moved out of a view takes the view with it, unless the view is held
            const Point<float> from {100.0f, 80.0f}, to {170.0f, 110.0f};
            const auto isHeld = [&] {
                transport.setPosition(20_tp);
                const bool stayed = zoom.getRange() == tracktion::TimeRange(0_tp, 8_tp);
                transport.setPosition(1_tp);
                zoom.setRange({0_tp, 8_tp});
                return stayed;
            };
            expect(! isHeld(), "not before a press");
            mouse.press(from);
            expect(isHeld(), "by a press on a lane");
            mouse.drag(from, to);
            expect(isHeld(), "through its drag");
            mouse.release(from, to);
            expect(! isHeld(), "let go by the release");
            mouse.press(onE4);
            expect(isHeld(), "by a press on a note");
            mouse.release(onE4, onE4);
            expect(! isHeld());
            mouse.press(from);
            editor.keyPressed(esc);
            expect(! isHeld(), "let go by Esc");
            mouse.press({30.0f, 100.0f});
            expect(! isHeld(), "a press on the keys holds nothing");
            mouse.release({30.0f, 100.0f}, {30.0f, 100.0f});
            mouse.press(from, rightButton);
            expect(! isHeld(), "nor does the menu's button");
            mouse.release(from, from, rightButton);

            // An editor that goes, or is given another track's clip or none, with the button down
            auto* other = edit->insertNewAudioTrack(tracktion::TrackInsertPoint::getEndOfTracks(*edit), nullptr).get();
            tracktion::MidiClip::Ptr bridge = other->insertMIDIClip("Bridge", {2_tp, 4_tp}, nullptr);
            for (const int ending : {0, 1, 2}) {
                auto leaving = std::make_unique<NoteEditorComponent>(view, grid);
                leaving->setLeftColumnWidth(keysWidth);
                leaving->setSize(keysWidth + axisWidth, height);
                leaving->setClip(verse.get());
                leaving->mouseDown(mouseEventFor(*leaving, from, from, left));
                leaving->mouseDrag(mouseEventFor(*leaving, to, from, left));
                expect(isHeld());
                if (ending == 0)
                    leaving.reset();
                else
                    leaving->setClip(ending == 1 ? bridge.get() : nullptr);
                expect(! isHeld(), "let go: ending " + String(ending));
                if (leaving != nullptr) {
                    leaving->mouseDrag(mouseEventFor(*leaving, to, from, left));
                    leaving->mouseUp(mouseEventFor(*leaving, to, from, left));
                    expect(! snapshotOf(*leaving).getPixelAt(200, 100).isTransparent(), "and it paints");
                }
            }
            // The same track's other clip is no other notes: the press goes on
            mouse.press(from);
            editor.setClip(chorus.get());
            expect(isHeld(), "a press outlives another clip of the track being opened");
            mouse.drag(from, to);
            mouse.release(from, to);
            expect(selected() == Trees {e4}, "and its rectangle selects");
            editor.setClip(verse.get());
            bridge = nullptr;
            edit->deleteTrack(other);
            TestHelpers::flushMessageQueue();
            transport.setPosition(1_tp);
            undo.clearUndoHistory();
            notes.deselectAll();
        }

        beginTest("A rectangle is drawn again as it is dragged, and when its press ends");
        {
            const Point<float> from {100.0f, 80.0f}, to {170.0f, 110.0f}, further {230.0f, 170.0f};
            editor.setBufferedToImage(true);
            const auto shown = [&] { return holder.createComponentSnapshot(holder.getLocalBounds(), false, 1.0f); };
            const auto before = shown();
            mouse.press(from);
            mouse.drag(from, to);
            const auto dragged = shown();
            expect(isSelectedColour(dragged.getPixelAt(135, 96)) && differIn(before, dragged, Rectangle<int>(100, 80, 1, 9)),
                   "when the press becomes a drag");
            mouse.drag(from, further);
            expect(differIn(dragged, shown(), Rectangle<int>(180, 120, 40, 40)), "as the pointer goes on");
            expect(editor.keyPressed(esc));
            expect(! differIn(before, shown(), holder.getLocalBounds()), "given up, it is gone");
            mouse.press(from);
            mouse.drag(from, to);
            expect(isSelectedColour(shown().getPixelAt(135, 96)));
            mouse.release(from, to);
            const auto let = shown();
            expect(! differIn(before, let, Rectangle<int>(100, 80, 1, 9)), "let go, it is gone too");
            TestHelpers::flushMessageQueue();
            expect(shown().getPixelAt(135, 96) == primary, "and its note is the selected one");

            // Notes that are dragged, and their ends: E4, which the rectangle left selected
            for (const auto& grab : {onE4, Point<float>(157.0f, 96.0f)}) {
                const auto still = shown();
                mouse.press(grab);
                mouse.drag(grab, grab + Point<float>(25.0f, 0.0f));
                const auto first = shown();
                expect(first.getPixelAt(172, 96) == primary && still.getPixelAt(172, 96) != primary, "a note as it is dragged");
                mouse.drag(grab, grab + Point<float>(50.0f, 0.0f));
                expect(shown().getPixelAt(197, 96) == primary && first.getPixelAt(197, 96) != primary, "as the pointer goes on");
                expect(editor.keyPressed(esc));
                expect(! differIn(still, shown(), holder.getLocalBounds()), "and given up, it is drawn where it is");
            }
            editor.setBufferedToImage(false);
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
            expect(! undo.canUndo());
        }

        beginTest("A double-click on a note deletes it, as one undo step named as Delete's");
        {
            mouse.click(onC4);
            mouse.doubleClick(onE4);
            expectEquals((int) notes.getNotes().size(), 2);
            expect(! noteOf(notes, e4).state.isValid() && ! editor.hasNoteAt(onE4), "E4 is gone");
            expect(noteOf(notes, c4).state.isValid() && ! noteOf(notes, c4).selected, "and not the note selected before");
            expectEquals(undo.getUndoDescription(), String("Delete Notes"));
            expect(selected().empty(), "it was selected alone, and went");
            expect(undo.undo());
            expectEquals(noteOf(notes, e4).key, 64, "one step brings it back");
            expect(! undo.canUndo(), "and there was no other");
            undo.clearUndoHistory();

            // A click made soon after a double-click, near it, is a third click to JUCE, which tells of it as
            // of a double-click too. It is a click, and the fourth the second of a pair again
            mouse.doubleClick(onE4);
            mouse.clickAgain(onC4, 3);
            expect(noteOf(notes, c4).state.isValid() && selected() == Trees {c4}, "the third click selects, and deletes nothing");
            mouse.clickAgain(onC4, 4);
            expect(! noteOf(notes, c4).state.isValid(), "the fourth deletes");
            expect(undo.undo() && undo.undo());
            expectEquals((int) notes.getNotes().size(), 3);
            expect(! undo.canUndo(), "a step each");
            undo.clearUndoHistory();

            mouse.doubleClick(onE4, withCmd);
            mouse.doubleClick(onE4, withShift);
            expect(selected() == Trees {e4}, "with Cmd or Shift the two clicks select, and delete nothing");
            mouse.doubleClick(onE4, rightButton);
            expectEquals((int) notes.getNotes().size(), 3, "nor does the menu's button");
            expect(! undo.canUndo());

            // Shift held at the second press and let go before the button: the press left the other notes
            // selected, and the double-click deletes the note it is on and no other
            mouse.click(onC4);
            mouse.click(onE4, withShift);
            mouse.press(onE4, withShift, 2);
            mouse.release(onE4, onE4, ModifierKeys::leftButtonModifier, 2);
            editor.mouseDoubleClick(mouseEventFor(editor, onE4, onE4, ModifierKeys::leftButtonModifier, 2));
            expect(! noteOf(notes, e4).state.isValid(), "the note under the two clicks goes");
            expect(noteOf(notes, c4).state.isValid(), "the other selected note stays");
            expect(undo.undo() && ! undo.canUndo());
            expectEquals((int) notes.getNotes().size(), 3);
        }

        beginTest("A double-click is two clicks on one thing: a second click on something else, and every odd click of a run, is a click");
        {
            // Two notes, or a note and a lane, clicked one soon after the other and near it
            mouse.click(onC4);
            mouse.clickAgain(onE4, 2);
            expect(noteOf(notes, e4).state.isValid() && selected() == Trees {e4}, "a click on another note selects it");
            mouse.clickAgain(onE4, 3);
            expect(! noteOf(notes, e4).state.isValid(), "and one more on that note is its double-click");
            expect(undo.undo() && ! undo.canUndo());
            mouse.click(emptyLane);
            mouse.clickAgain(onE4, 2);
            expect(noteOf(notes, e4).state.isValid() && selected() == Trees {e4}, "a lane, then a note: nothing is deleted");
            mouse.click(onE4);
            mouse.clickAgain(emptyLane, 2);
            expectEquals((int) notes.getNotes().size(), 3, "a note, then a lane: nothing is added");
            expect(selected().empty() && ! undo.canUndo(), "it is a click on a lane");

            // A run of clicks at one place acts at every second click, also past the fourth, where JUCE's
            // count stops: the note is added, deleted and added again
            mouse.doubleClick(emptyLane);
            expectEquals((int) notes.getNotes().size(), 4);
            mouse.clickAgain(emptyLane, 3);
            expectEquals((int) notes.getNotes().size(), 4, "the third click is on the new note");
            mouse.clickAgain(emptyLane, 4);
            expectEquals((int) notes.getNotes().size(), 3, "the fourth deletes it");
            mouse.clickAgain(emptyLane, 4);
            expectEquals((int) notes.getNotes().size(), 3, "the fifth is a click on the lane");
            mouse.clickAgain(emptyLane, 4);
            expectEquals((int) notes.getNotes().size(), 4, "the sixth adds a note");
            mouse.clickAgain(emptyLane, 4);
            expectEquals((int) notes.getNotes().size(), 4, "and the seventh selects it");
            expectEquals((int) selected().size(), 1);
            expect(undo.undo() && undo.undo() && undo.undo() && ! undo.canUndo());

            // Two double-clicks delete two notes, and a click on a third, soon and near, deletes nothing
            mouse.doubleClick(onC4);
            mouse.clickAgain(onE4, 3);
            mouse.clickAgain(onE4, 4);
            expectEquals((int) notes.getNotes().size(), 1);
            mouse.clickAgain(onG4, 4);
            expect(noteOf(notes, g4).state.isValid() && selected() == Trees {g4}, "a click after two double-clicks");
            expect(undo.undo() && undo.undo() && ! undo.canUndo());
            expect(ClipEditor::show(view, *verse));

            // A press that is dragged, and one that is not the notes', is no click of a pair
            mouse.click(onC4);
            mouse.press(onC4, left, 2);
            mouse.drag(onC4, onC4.translated(25.0f, 0.0f));
            mouse.release(onC4, onC4.translated(25.0f, 0.0f), left, 2);
            editor.mouseDoubleClick(mouseEventFor(editor, onC4.translated(25.0f, 0.0f), onC4, left, 2));
            expectEquals((int) notes.getNotes().size(), 3, "a drag after a click moves the note, and deletes none");
            expectEquals(undo.getUndoDescription(), String("Move Notes"));
            expect(undo.undo() && ! undo.canUndo());
            mouse.dragTo(onC4, onC4.translated(25.0f, 0.0f));
            mouse.clickAgain(onC4.translated(25.0f, 0.0f), 2);
            expectEquals((int) notes.getNotes().size(), 3, "nor does a click after a drag");
            expect(undo.undo() && ! undo.canUndo());
            mouse.click(onC4);
            mouse.clickAgain(onC4, 2, rightButton);
            mouse.clickAgain(onC4, 3);
            expectEquals((int) notes.getNotes().size(), 3, "a click after the menu's is the first of a pair");
            // With Shift the pair deletes nothing, and is a pair all the same: the click after it starts the next
            mouse.clickAgain(onC4, 4, withShift);
            mouse.clickAgain(onC4, 4);
            expectEquals((int) notes.getNotes().size(), 3, "a click after a double-click with Shift");
            mouse.clickAgain(onC4, 4);
            expectEquals((int) notes.getNotes().size(), 2, "and the next is its second");
            expect(undo.undo() && ! undo.canUndo());

            // The second click of a pair on a lane, let go on a note beside it: no note is added over that one
            const Point<float> beforeE4 {108.0f, 96.0f};  // E4 starts at 110 px
            mouse.click(beforeE4);
            mouse.press(beforeE4, left, 2);
            mouse.release(beforeE4, beforeE4.translated(3.0f, 0.0f), left, 2);
            editor.mouseDoubleClick(mouseEventFor(editor, beforeE4.translated(3.0f, 0.0f), beforeE4, left, 2));
            expectEquals((int) notes.getNotes().size(), 3);
            expect(! undo.canUndo());
            transport.setPosition(1_tp);
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
        }

        // What the gestures below write: where a note starts, how long it is and its key, as the edit has it
        const auto startOf = [&](const ValueTree& note) { return noteOf(notes, note).beats.getStart().inBeats(); };
        const auto lengthOf = [&](const ValueTree& note) { return noteOf(notes, note).beats.getLength().inBeats(); };
        const auto keyOf = [&](const ValueTree& note) { return noteOf(notes, note).key; };
        // A gesture that writes nothing begins no step either: a step begun and not written would give its name
        // to whatever is written next, as to the write here
        ValueTree scratch("SCRATCH");
        int scratched = 0;
        const auto beginsNoStep = [&](const std::function<void()>& gesture) {
            undo.beginNewTransaction("Nothing");
            gesture();
            scratch.setProperty("written", ++scratched, &undo);
            const bool none = undo.getUndoDescription() == "Nothing" && undo.getNumActionsInCurrentTransaction() == 1;
            undo.undo();
            return none;
        };
        // A beat is 25 px and a lane 12: the grid's lines are a beat apart, from the keys' edge at 60 px
        const Point<float> aBeatOn {25.0f, 0.0f}, aLaneUp {0.0f, -12.0f};

        beginTest("A double-click on an empty lane inside a clip adds a note there, the grid's step long, and selects it");
        {
            expect(ClipEditor::show(view, *verse));  // as the panel's owner has it
            mouse.click(onC4);
            // 3.86 s in, in the beat from 3.5 to 4 s, in G3's lane
            mouse.doubleClick(emptyLane);
            expectEquals((int) notes.getNotes().size(), 4, "one note more");
            expectEquals((int) selected().size(), 1, "and it is the selected one, alone");
            if (selected().size() == 1) {
                const auto added = noteOf(notes, selected()[0]);
                expect(added.state != c4 && added.clip == verse, "a new note of the clip under the pointer");
                expectEquals(added.key, 55, "on the key of the lane");
                expectWithinAbsoluteError(added.beats.getStart().inBeats(), 7.0, 1.0e-9, "from the grid's line before the pointer");
                expectWithinAbsoluteError(added.beats.getLength().inBeats(), 1.0, 1.0e-9, "the grid's step long");
                expectEquals(added.velocity, NoteEdits::defaultVelocity);
                expect(editor.hasNoteAt(emptyLane));
            }
            expectEquals(undo.getUndoDescription(), String("Add Note"));
            expect(undo.undo());
            expectEquals((int) notes.getNotes().size(), 3, "one step takes it away");
            expect(! undo.canUndo(), "and there was no other");
            expect(selected().empty(), "with it goes its selection");
            expect(undo.redo());
            expectEquals((int) notes.getNotes().size(), 4);
            expect(undo.undo());
            undo.clearUndoHistory();

            // In a clip that is not the open one: the note is that clip's, and the clip the open one
            const Point<float> inChorus {420.0f, 200.0f};  // 7.2 s: Chorus's beat from 7 to 7.5 s
            mouse.doubleClick(inChorus);
            expectEquals((int) selected().size(), 1);
            if (selected().size() == 1) {
                const auto added = noteOf(notes, selected()[0]);
                expect(added.clip == chorus, "Chorus's note");
                expectWithinAbsoluteError(added.beats.getStart().inBeats(), 14.0, 1.0e-9);
                expectWithinAbsoluteError(added.beats.getLength().inBeats(), 1.0, 1.0e-9);
                expectWithinAbsoluteError(chorus->getSequence().getNoteFor(added.state)->getStartBeat().inBeats(), 2.0, 1.0e-9,
                                          "at its beat in the clip");
            }
            expect(view.clipEditorClip.get() == chorus->itemID, "and Chorus is the open clip");
            expect(undo.undo() && ! undo.canUndo());
            expect(ClipEditor::show(view, *verse));

            // Where two clips lie over each other, in the one whose notes are drawn on top: the later in the
            // track's order, also while the other is the open one
            {
                tracktion::MidiClip::Ptr bridge = track->insertMIDIClip("Bridge", {3_tp, 5_tp}, nullptr);
                TestHelpers::flushMessageQueue();
                undo.clearUndoHistory();
                expect(notes.getClips().size() == 3 && notes.getClips()[1] == bridge);
                mouse.doubleClick(emptyLane);
                expectEquals((int) selected().size(), 1);
                if (selected().size() == 1) {
                    const auto added = noteOf(notes, selected()[0]);
                    expect(added.clip == bridge, "Bridge's note, not Verse's");
                    expectWithinAbsoluteError(added.beats.getStart().inBeats(), 7.0, 1.0e-9);
                    if (const auto* inBridge = bridge->getSequence().getNoteFor(added.state))
                        expectWithinAbsoluteError(inBridge->getStartBeat().inBeats(), 1.0, 1.0e-9,
                                                  "at its beat in the clip that starts at beat 6");
                }
                expectEquals(verse->getSequence().getNumNotes(), 2);
                expect(view.clipEditorClip.get() == bridge->itemID, "and Bridge is the open clip");
                expect(undo.undo() && ! undo.canUndo());
                expect(ClipEditor::show(view, *verse));
                bridge->removeFromParent();
                TestHelpers::flushMessageQueue();
                undo.clearUndoHistory();
                expectEquals((int) notes.getClips().size(), 2);
            }

            // The third click of a run is a click on the new note, and no second note
            mouse.doubleClick(emptyLane);
            mouse.press(emptyLane, left, 3);
            mouse.release(emptyLane, emptyLane, left, 3);
            editor.mouseDoubleClick(mouseEventFor(editor, emptyLane, emptyLane, left, 3));
            expectEquals((int) notes.getNotes().size(), 4, "the third click adds nothing");
            expectEquals((int) selected().size(), 1);
            expect(undo.undo() && ! undo.canUndo());

            // With Cmd from the frame nearest the pointer, off the grid, as the playhead goes there with Cmd.
            // Shift changes nothing, and the note is selected alone with either
            mouse.click(onC4);
            mouse.doubleClick(emptyLane, withCmd);
            expectEquals((int) selected().size(), 1, "selected alone");
            if (selected().size() == 1) {
                const auto added = noteOf(notes, selected()[0]);
                expectWithinAbsoluteError(added.beats.getStart().inBeats(), 7.72, 1.0e-9, "3.86 s, where the playhead went");
                expectWithinAbsoluteError(added.beats.getEnd().inBeats(), 8.0, 1.0e-9, "what of a step is inside the clip");
            }
            expectWithinAbsoluteError(seconds(), 3.86, 1.0e-9);
            expect(undo.undo() && ! undo.canUndo());
            mouse.doubleClick(emptyLane, withShift);
            expectEquals((int) selected().size(), 1);
            if (selected().size() == 1)
                expectWithinAbsoluteError(startOf(selected()[0]), 7.0, 1.0e-9, "with Shift on the grid");
            expect(undo.undo() && ! undo.canUndo());

            // Where no clip is, in the keys' column and by the menu's button nothing is added, and no step begun
            const Point<float> betweenClips {310.0f, 200.0f};  // 5 s: Verse ends at 4 s and Chorus starts at 6 s
            expect(beginsNoStep([&] { mouse.doubleClick(betweenClips); }), "outside every clip");
            expect(beginsNoStep([&] { mouse.doubleClick({30.0f, 200.0f}); }), "on the keys");
            zoom.setRange({1_tp, 9_tp});  // a clip's time is behind the keys' column now
            expect(beginsNoStep([&] { mouse.doubleClick({30.0f, 200.0f}); }), "on the keys of a view that is scrolled");
            zoom.setRange({0_tp, 8_tp});
            expect(beginsNoStep([&] { mouse.doubleClick(emptyLane, rightButton); }), "with the menu's button");
            expectEquals((int) notes.getNotes().size(), 3);

            // A looped clip takes no note
            undo.beginNewTransaction("Loop");
            chorus->setLoopRangeBeats({at(0.0), at(2.0)});
            TestHelpers::flushMessageQueue();
            expect(beginsNoStep([&] { mouse.doubleClick(inChorus); }), "in a looped clip");
            expectEquals(chorus->getSequence().getNumNotes(), 1);
            expectEquals(undo.getUndoDescription(), String("Loop"));
            expect(undo.undo());
            expect(! chorus->isLooping());
            TestHelpers::flushMessageQueue();
            transport.setPosition(1_tp);
            notes.deselectAll();
            undo.clearUndoHistory();
        }

        beginTest("In playback the view stays where a press found it, so the two clicks of a double-click are on one place");
        {
            // Follow is on: playback keeps the playhead in the first third of the view, 2.67 s of its 8, and
            // brings the view to a playhead that jumps out of it. The lane's point is 3.86 s in
            const auto startOfView = [&] { return zoom.getRange().getStart().inSeconds(); };
            transport.setPosition(0_tp);
            transport.play(false);
            expect(zoom.followsPlayback() && zoom.isFollowingPlayhead());
            mouse.click(emptyLane);
            expectWithinAbsoluteError(seconds(), 4.0, 1.0e-9, "the click moves the playhead");
            expectEquals(startOfView(), 0.0, "and the view stays where it is");
            expect(! zoom.isFollowingPlayhead() && zoom.isFollowSuspended(), "held, as a view scrolled by hand");
            mouse.doubleClick(emptyLane);
            expectEquals(startOfView(), 0.0);
            expectEquals((int) notes.getNotes().size(), 4, "a note is added");
            expectEquals((int) selected().size(), 1);
            if (selected().size() == 1) {
                const auto added = noteOf(notes, selected()[0]);
                expectWithinAbsoluteError(added.beats.getStart().inBeats(), 7.0, 1.0e-9, "under the pointer, at the grid's line");
                expectEquals(added.key, 55);
            }
            mouse.doubleClick(emptyLane);
            expectEquals((int) notes.getNotes().size(), 3, "and a double-click on it deletes it");
            expectEquals(startOfView(), 0.0);
            expect(undo.undo() && undo.undo() && ! undo.canUndo());

            // A jump that is not the editor's lets the view follow again, as after a scroll by hand: to the
            // playhead, a third of the view in. A press on a note holds it too, and so does one that is given up
            transport.setPosition(6_tp);
            expect(zoom.isFollowingPlayhead());
            expectWithinAbsoluteError(startOfView(), 6.0 - 8.0 / 3.0, 0.02);
            zoom.setRange({0_tp, 8_tp});
            transport.setPosition(0_tp);
            expect(zoom.isFollowingPlayhead());
            mouse.click(onE4);
            expect(! zoom.isFollowingPlayhead() && zoom.isFollowSuspended(), "a click on a note");
            transport.setPosition(1_tp);
            expect(zoom.isFollowingPlayhead());
            mouse.press(emptyLane);
            mouse.drag(emptyLane, onE4);
            expect(editor.keyPressed(esc));
            expect(! zoom.isFollowingPlayhead() && zoom.isFollowSuspended(), "a rectangle given up");
            mouse.release(emptyLane, onE4);
            expectEquals(startOfView(), 0.0);

            // Stopped, a press holds nothing: the view follows when playback starts
            transport.stop(false, false);
            mouse.click(emptyLane);
            expect(! zoom.isFollowSuspended());
            transport.setPosition(1_tp);
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
            expect(! undo.canUndo());
        }

        beginTest("A drag on a note moves the selected notes when it is let go, and until then only draws them there");
        {
            mouse.click(onC4);
            mouse.click(onE4, withCmd);
            TestHelpers::flushMessageQueue();
            mouse.press(onE4);
            const auto pressed = snapshotOf(editor);
            mouse.drag(onE4, onE4 + aBeatOn);
            expectEquals(startOf(c4), 0.0, "dragged, nothing is written");
            expectEquals(startOf(e4), 2.0);
            expect(! undo.canUndo(), "and there is nothing to undo");
            // E4 is drawn a beat on, from 135 to 185 px, and C4 from 85 to 110
            auto dragged = snapshotOf(editor);
            expect(dragged.getPixelAt(170, 96) == primary, "the grabbed note is drawn where the drag has it");
            expect(dragged.getPixelAt(120, 96) != primary && dragged.getPixelAt(120, 96) != light, "and not where it is");
            expect(dragged.getPixelAt(97, 144) == primary && dragged.getPixelAt(72, 144) != primary,
                   "the other selected note with it");
            expect(! differIn(pressed, dragged, Rectangle<int>(380, 50, 40, 20)), "and no note that is not selected");
            mouse.release(onE4, onE4 + aBeatOn);
            expectEquals(startOf(c4), 1.0, "let go, every selected note is a beat on");
            expectEquals(startOf(e4), 3.0);
            expectEquals(lengthOf(e4), 2.0, "as long as it was");
            expectEquals(keyOf(e4), 64, "and on its key: the pointer stayed in its lane");
            expectEquals(keyOf(c4), 60);
            expectEquals(startOf(g4), 13.0, "and no other note");
            expectEquals(undo.getUndoDescription(), String("Move Notes"));
            expect(selected() == Trees {c4, e4}, "they stay selected");
            TestHelpers::flushMessageQueue();
            expect(snapshotOf(editor).getPixelAt(170, 96) == primary, "and are drawn where they are now");
            expect(undo.undo());
            expectEquals(startOf(c4), 0.0, "one step brings them back");
            expectEquals(startOf(e4), 2.0);
            expect(! undo.canUndo(), "and there was no other");
            expect(undo.redo());
            expectEquals(startOf(c4), 1.0, "and one moves them again");
            expectEquals(startOf(e4), 3.0);
            expect(undo.undo());
            undo.clearUndoHistory();

            // Up a lane the keys go up one, and nothing moves in time
            mouse.press(onE4);
            mouse.drag(onE4, onE4 + aLaneUp);
            dragged = snapshotOf(editor);
            expect(dragged.getPixelAt(120, 84) == primary && dragged.getPixelAt(120, 96) != primary, "drawn in the lane above");
            expectEquals(keyOf(e4), 64);
            mouse.release(onE4, onE4 + aLaneUp);
            expectEquals(keyOf(e4), 65, "let go: a key up");
            expectEquals(keyOf(c4), 61, "both");
            expectEquals(startOf(e4), 2.0, "and where they were in time");
            expect(undo.undo() && ! undo.canUndo(), "one step");
            // The grabbed note is in the lane the pointer is in, however far the pointer went to get there: from
            // the middle of E4's lane, 7 px down is in the next one
            mouse.dragTo(onE4, onE4 + Point<float>(0.0f, 7.0f));
            expectEquals(keyOf(e4), 63, "a key down");
            expect(undo.undo() && ! undo.canUndo());
            // Down two lanes and a beat back, in one drag: one step
            mouse.click(onE4);
            mouse.dragTo(onE4, onE4 + Point<float>(-25.0f, 24.0f));
            expectEquals(keyOf(e4), 62);
            expectEquals(startOf(e4), 1.0);
            expectEquals(keyOf(c4), 60, "a note that is not selected stays");
            expect(undo.undo() && ! undo.canUndo(), "time and key in one step");

            // The view does not go after a drag: a note taken over the top edge is written as many lanes up as the
            // pointer went, out of sight. 120 px above its lane's middle, ten lanes
            mouse.click(onE4);
            mouse.press(onE4);
            mouse.drag(onE4, {135.0f, -24.0f});
            expectEquals(zoom.getViewY(), 52.5, "the keys stay where they are");
            mouse.release(onE4, {135.0f, -24.0f});
            expectEquals(keyOf(e4), 74, "ten keys up");
            expectEquals(zoom.getViewY(), 52.5);
            expect(undo.undo() && ! undo.canUndo());
            // A wheel turned in a drag scrolls the keys under the pointer, and the grabbed note is in the lane
            // the pointer is in then: two lanes on, with the pointer still in the lane it was pressed in
            mouse.press(onE4);
            mouse.drag(onE4, onE4 + Point<float>(0.0f, 5.0f));
            editor.mouseWheelMove(mouseEventFor(editor, onE4, onE4, left), wheel(0.0f, 0.12f));
            expectEquals(zoom.getViewY(), 54.5);
            mouse.release(onE4, onE4 + Point<float>(0.0f, 5.0f));
            expectEquals(keyOf(e4), 66, "two keys up");
            expect(undo.undo() && ! undo.canUndo());
            zoom.setViewY(52.5);

            // The grabbed note's start goes to the grid's line nearest to where the pointer takes it: under half a
            // step of the grid it stays, and that is no step to undo
            expect(beginsNoStep([&] {
                mouse.dragTo(onE4, onE4 + Point<float>(10.0f, 0.0f));
            }), "a drag that moves nothing is no step");
            expectEquals(startOf(e4), 2.0);
            mouse.dragTo(onE4, onE4 + Point<float>(16.0f, 0.0f));
            expectEquals(startOf(e4), 3.0, "past half a step it is on the next line");
            expect(undo.undo() && ! undo.canUndo());

            // The grabbed note's own place counts as a line. A note between the grid's lines stays there until
            // the pointer takes it nearer a line: D4 from beat 4.3, 167.5 to 192.5 px, in the lane from 114
            const auto d4 = put(*verse, 62, 4.3, 1.0);
            TestHelpers::flushMessageQueue();
            const Point<float> onD4 {180.0f, 120.0f};
            mouse.dragBy(onD4, aLaneUp);
            expectEquals(keyOf(d4), 63, "straight up: a key up");
            expectWithinAbsoluteError(startOf(d4), 4.3, 1.0e-9, "and between the lines, where it was");
            expect(undo.undo() && ! undo.canUndo());
            expect(beginsNoStep([&] { mouse.dragBy(onD4, {5.0f, 0.0f}); }), "a fifth of a beat on, its place is the nearest: no step");
            expectWithinAbsoluteError(startOf(d4), 4.3, 1.0e-9);
            mouse.dragBy(onD4, {-5.0f, 0.0f});
            expectWithinAbsoluteError(startOf(d4), 4.0, 1.0e-9, "a fifth back, the line at beat 4 is nearer than its place");
            expect(undo.undo() && ! undo.canUndo());

            // The other selected notes keep their distance from the grabbed one: they go as far as it, whether
            // that leaves them on a line or off
            mouse.click(onC4);
            mouse.click(onD4, withCmd);
            TestHelpers::flushMessageQueue();
            mouse.dragBy(onC4, aBeatOn);
            expectWithinAbsoluteError(startOf(c4), 1.0, 1.0e-9, "grabbed by the note on a line: a beat on");
            expectWithinAbsoluteError(startOf(d4), 5.3, 1.0e-9, "and the other a beat on, between the lines still");
            expect(undo.undo() && ! undo.canUndo());
            mouse.dragBy(onD4, {16.0f, 0.0f});
            expectWithinAbsoluteError(startOf(d4), 5.0, 1.0e-9, "grabbed by the other, 0.64 of a beat on: on the line at beat 5");
            expectWithinAbsoluteError(startOf(c4), 0.7, 1.0e-9, "and the note that was on a line is as far on, off the lines");
            expect(undo.undo() && ! undo.canUndo());
            notes.deselectAll();
            verse->getSequence().removeNote(*verse->getSequence().getNoteFor(d4), nullptr);
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();

            // A note that was not selected is selected alone at the press, and moved alone
            mouse.click(onC4);
            mouse.dragTo(onE4, onE4 + aBeatOn);
            expect(selected() == Trees {e4});
            expectEquals(startOf(e4), 3.0);
            expectEquals(startOf(c4), 0.0, "the note selected before stays");
            expect(undo.undo() && ! undo.canUndo());

            // With Cmd or Shift a press changes what is selected, and a drag of it moves nothing
            mouse.click(onC4);
            expect(beginsNoStep([&] {
                for (const auto& mods : {withCmd, withShift}) {
                    mouse.press(onE4, mods);
                    mouse.drag(onE4, onE4 + aBeatOn, mods);
                    expect(snapshotOf(editor).getPixelAt(120, 96) == primary, "drawn where it is");
                    mouse.release(onE4, onE4 + aBeatOn, mods);
                }
            }), "with Cmd or Shift");
            expect(selected() == Trees {c4, e4});
            expectEquals(startOf(e4), 2.0);
            expectEquals(startOf(c4), 0.0);

            // A press that never becomes a drag writes nothing, and draws nothing moved: here one at the top of
            // E4's lane, which a tremble takes into the lane above
            const Point<float> atLaneTop {120.0f, 91.0f}, trembled {121.0f, 88.0f};
            expect(beginsNoStep([&] {
                mouse.press(atLaneTop);
                mouse.drag(atLaneTop, trembled);
                expect(snapshotOf(editor).getPixelAt(120, 96) == primary && snapshotOf(editor).getPixelAt(120, 84) != primary,
                       "the note is drawn where it is");
                mouse.release(atLaneTop, trembled);
            }), "a hand's tremble");
            expect(selected() == Trees {e4} && lengthOf(e4) > 1.9 && keyOf(e4) == 64);
            notes.deselectAll();
        }

        beginTest("A dragged group stops together: at its clips' edges and at the highest key");
        {
            // The start of the clip: C4 is on it, and E4 goes no further back than C4 can
            mouse.click(onC4);
            mouse.click(onE4, withCmd);
            TestHelpers::flushMessageQueue();
            mouse.press(onE4);
            const auto pressed = snapshotOf(editor);
            mouse.drag(onE4, onE4 + Point<float>(-50.0f, 0.0f));
            expect(! differIn(pressed, snapshotOf(editor), editor.getLocalBounds()), "drawn where they are: neither can go");
            expect(beginsNoStep([&] { mouse.release(onE4, onE4 + Point<float>(-50.0f, 0.0f)); }), "and let go, nothing is written");
            expectEquals(startOf(e4), 2.0);

            // The end of the clip, at 4 s: six beats on are asked for, and E4 has four to go
            mouse.press(onE4);
            mouse.drag(onE4, onE4 + Point<float>(160.0f, 0.0f));
            auto dragged = snapshotOf(editor);
            expect(dragged.getPixelAt(240, 96) == primary && dragged.getPixelAt(270, 96) != primary,
                   "E4 is drawn up to its clip's end, and not past it");
            expect(dragged.getPixelAt(170, 144) == primary && dragged.getPixelAt(197, 144) != primary,
                   "and C4 as far on as E4, not as far as the pointer went");
            mouse.release(onE4, onE4 + Point<float>(160.0f, 0.0f));
            expectEquals(startOf(e4), 6.0, "let go, they are where they were drawn");
            expectEquals(startOf(c4), 4.0);
            expect(undo.undo() && ! undo.canUndo());

            // Notes of two clips: G4 has two beats to its clip's end, and one to its start
            mouse.click(onE4);
            mouse.click(onG4, withCmd);
            mouse.press(onE4);
            mouse.drag(onE4, onE4 + Point<float>(100.0f, 0.0f));
            expect(snapshotOf(editor).getPixelAt(197, 96) == primary, "E4 two beats on, where G4 stops, of the four asked for");
            mouse.release(onE4, onE4 + Point<float>(100.0f, 0.0f));
            expectEquals(startOf(e4), 4.0, "both clips limit the group");
            expectEquals(startOf(g4), 15.0);
            expect(undo.undo() && ! undo.canUndo(), "one step for the notes of both clips");
            mouse.dragTo(onE4, onE4 + Point<float>(-50.0f, 0.0f));
            expectEquals(startOf(e4), 1.0, "back, one beat of the two asked for");
            expectEquals(startOf(g4), 12.0);
            expect(undo.undo() && ! undo.canUndo());
            expect(ClipEditor::show(view, *verse));

            // The highest key: B8 and F#9 under it, from 2.5 to 3 s. F#9 has one key to go, and B8 goes one with it
            const auto b8 = put(*verse, 123, 5.0, 1.0), fSharp9 = put(*verse, 126, 5.0, 1.0);
            zoom.setViewY(108.0);
            editor.repaint();
            TestHelpers::flushMessageQueue();
            const Point<float> onB8 {197.0f, 54.0f}, onFSharp9 {197.0f, 18.0f};
            mouse.click(onB8);
            mouse.click(onFSharp9, withCmd);
            expect(selected() == Trees {b8, fSharp9});
            mouse.press(onB8);
            mouse.drag(onB8, onB8 + Point<float>(0.0f, -36.0f));
            dragged = snapshotOf(editor);
            expect(dragged.getPixelAt(197, 6) == primary, "F#9 is drawn on the highest key");
            expect(dragged.getPixelAt(197, 42) == primary, "and B8 one key up, not the three the pointer went");
            expect(dragged.getPixelAt(197, 18) != primary && dragged.getPixelAt(197, 54) != primary && dragged.getPixelAt(197, 30) != primary);
            mouse.release(onB8, onB8 + Point<float>(0.0f, -36.0f));
            expectEquals(keyOf(fSharp9), 127);
            expectEquals(keyOf(b8), 124, "the chord keeps its shape");
            expect(undo.undo() && ! undo.canUndo());
            expectEquals(keyOf(b8), 123);
            for (const auto& note : {b8, fSharp9})
                verse->getSequence().removeNote(*verse->getSequence().getNoteFor(note), nullptr);
            zoom.setViewY(52.5);
            editor.repaint();
            TestHelpers::flushMessageQueue();
            expectEquals((int) notes.getNotes().size(), 3);
            undo.clearUndoHistory();
        }

        beginTest("A drag on a note's end makes the selected notes longer or shorter, none shorter than the grid's step");
        {
            // The last 6 px of a note are its end: E4 is drawn from 110 to 160 px, C4 from 60 to 85
            const Point<float> onE4End {157.0f, 96.0f}, onC4End {82.0f, 144.0f};
            const ModifierKeys noButton, cmdHeld {ModifierKeys::commandModifier}, shiftHeld {ModifierKeys::shiftModifier};
            const auto cursorAt = [&](Point<float> point, ModifierKeys mods) {
                editor.mouseMove(mouseEventFor(editor, point, point, mods));
                return editor.getMouseCursor();
            };
            const MouseCursor resizing {MouseCursor::LeftRightResizeCursor}, usual {MouseCursor::NormalCursor};
            expect(cursorAt(onE4End, noButton) == resizing, "over a note's end the cursor is the one for resizing");
            expect(cursorAt({154.0f, 96.0f}, noButton) == resizing && cursorAt({153.0f, 96.0f}, noButton) == usual, "6 px of it");
            expect(cursorAt(onE4, noButton) == usual, "over the rest of the note the usual one");
            expect(cursorAt(onC4End, noButton) == resizing);
            expect(cursorAt({165.0f, 96.0f}, noButton) == usual && cursorAt(emptyLane, noButton) == usual, "and beside the note");
            expect(cursorAt({30.0f, 96.0f}, noButton) == usual, "and over the keys");
            expect(cursorAt(onE4End, cmdHeld) == usual && cursorAt(onE4End, shiftHeld) == usual,
                   "with Cmd or Shift a press there selects");
            // A note narrower than two ends has its right half for its length and its left half for moving it
            const auto narrow = put(*verse, 62, 6.0, 0.32);  // D4, from 210 to 218 px
            TestHelpers::flushMessageQueue();
            expect(cursorAt({213.0f, 120.0f}, noButton) == usual && cursorAt({215.0f, 120.0f}, noButton) == resizing);
            verse->getSequence().removeNote(*verse->getSequence().getNoteFor(narrow), nullptr);
            TestHelpers::flushMessageQueue();

            mouse.click(onC4);
            mouse.click(onE4, withCmd);
            TestHelpers::flushMessageQueue();
            mouse.press(onE4End);
            expect(selected() == Trees {c4, e4}, "a press on a selected note's end keeps the others selected");
            mouse.drag(onE4End, onE4End + aBeatOn);
            expectEquals(lengthOf(e4), 2.0, "dragged, nothing is written");
            expectEquals(lengthOf(c4), 1.0);
            expect(! undo.canUndo());
            auto dragged = snapshotOf(editor);
            expect(dragged.getPixelAt(172, 96) == primary && dragged.getPixelAt(120, 96) == primary,
                   "the grabbed note is drawn a beat longer, from where it starts");
            expect(dragged.getPixelAt(97, 144) == primary && dragged.getPixelAt(72, 144) == primary, "and so is the other");
            mouse.release(onE4End, onE4End + aBeatOn);
            expectEquals(lengthOf(e4), 3.0, "let go, every selected note is a beat longer");
            expectEquals(lengthOf(c4), 2.0);
            expectEquals(startOf(e4), 2.0, "from where it started");
            expectEquals(startOf(c4), 0.0);
            expectEquals(keyOf(e4), 64, "a pointer that leaves the lane changes no key");
            expectEquals(undo.getUndoDescription(), String("Resize Notes"));
            expect(undo.undo());
            expectEquals(lengthOf(e4), 2.0, "one step brings the lengths back");
            expectEquals(lengthOf(c4), 1.0);
            expect(! undo.canUndo());
            expect(undo.redo());
            expectEquals(lengthOf(e4), 3.0);
            expect(undo.undo());
            undo.clearUndoHistory();

            // Shorter: E4 alone, by the three beats the pointer goes, stops a step of the grid long
            mouse.click(onE4);
            mouse.press(onE4End);
            mouse.drag(onE4End, onE4End + Point<float>(-75.0f, 20.0f));
            dragged = snapshotOf(editor);
            expect(dragged.getPixelAt(120, 96) == primary && dragged.getPixelAt(147, 96) != primary,
                   "drawn a beat long, and no shorter");
            mouse.release(onE4End, onE4End + Point<float>(-75.0f, 20.0f));
            expectEquals(lengthOf(e4), 1.0, "the grid's step");
            expectEquals(startOf(e4), 2.0);
            expectEquals(keyOf(e4), 64);
            expect(undo.undo() && ! undo.canUndo());
            // With C4, which is a step long already, neither gets shorter
            mouse.click(onC4, withCmd);
            expect(beginsNoStep([&] {
                mouse.press(onE4End);
                mouse.drag(onE4End, onE4End + Point<float>(-25.0f, 0.0f));
                expect(snapshotOf(editor).getPixelAt(147, 96) == primary, "drawn as long as it is");
                mouse.release(onE4End, onE4End + Point<float>(-25.0f, 0.0f));
            }), "a group whose shortest note is a step long is not made shorter");
            expectEquals(lengthOf(e4), 2.0);

            // A note that was not selected is selected alone at the press on its end, and resized alone
            mouse.click(onC4);
            mouse.press(onE4End);
            expect(selected() == Trees {e4});
            mouse.drag(onE4End, onE4End + aBeatOn);
            mouse.release(onE4End, onE4End + aBeatOn);
            expectEquals(lengthOf(e4), 3.0);
            expectEquals(lengthOf(c4), 1.0);
            expect(undo.undo() && ! undo.canUndo());
            // A click on a note's end selects, as one anywhere on the note; with Cmd it is a press on the note
            mouse.click(onC4, withCmd);
            expect(beginsNoStep([&] { mouse.click(onE4End); }));
            expect(selected() == Trees {e4});
            expect(beginsNoStep([&] {
                mouse.dragTo(onC4End, onC4End + aBeatOn, withCmd);
            }));
            expect(selected() == Trees {c4, e4} && lengthOf(c4) < 1.1);

            // The end of a note that its clip cuts is where the note ends, not where the clip does: D4 from beat 7
            // for 2.3 beats, in a clip that ends at beat 8. Half a second back from its own end, at 4.65 s, the
            // nearest line is the clip's end
            const auto cut = put(*verse, 62, 7.0, 2.3);
            TestHelpers::flushMessageQueue();
            const Point<float> onCutEnd {257.0f, 120.0f};
            expect(cursorAt(onCutEnd, noButton) == resizing, "its end is taken where it is drawn to");
            mouse.click(onCutEnd);
            mouse.dragTo(onCutEnd, onCutEnd + Point<float>(-25.0f, 0.0f));
            expectWithinAbsoluteError(lengthOf(cut), 1.0, 1.0e-9, "its hidden end came to the grid's line");
            expect(undo.undo() && ! undo.canUndo());
            verse->getSequence().removeNote(*verse->getSequence().getNoteFor(cut), nullptr);
            TestHelpers::flushMessageQueue();
            notes.deselectAll();
            undo.clearUndoHistory();

            // An end between the grid's lines stays there until the pointer takes it nearer a line, as a start
            // does: D4 from beat 4.3 to 5.3, its end at 192.5 px. In a group the others change by as much
            const auto offGrid = put(*verse, 62, 4.3, 1.0);
            TestHelpers::flushMessageQueue();
            const Point<float> onOffGridEnd {190.0f, 120.0f};
            expect(cursorAt(onOffGridEnd, noButton) == resizing);
            mouse.click(onC4);
            mouse.click(onOffGridEnd, withCmd);
            TestHelpers::flushMessageQueue();
            expect(selected() == Trees {c4, offGrid});
            expect(beginsNoStep([&] {
                mouse.dragTo(onOffGridEnd, onOffGridEnd + Point<float>(8.0f, 0.0f));
            }), "0.32 of a beat on, the end's own place is nearer than the line at beat 6: no step");
            expectWithinAbsoluteError(lengthOf(offGrid), 1.0, 1.0e-9);
            mouse.dragTo(onOffGridEnd, onOffGridEnd + Point<float>(16.0f, 0.0f));
            expectWithinAbsoluteError(lengthOf(offGrid), 1.7, 1.0e-9, "0.64 of a beat on: its end is on the line at beat 6");
            expectWithinAbsoluteError(startOf(offGrid), 4.3, 1.0e-9, "from where it starts");
            expectWithinAbsoluteError(lengthOf(c4), 1.7, 1.0e-9, "and the other is as much longer, its end off the lines");
            expect(undo.undo() && ! undo.canUndo());
            notes.deselectAll();
            verse->getSequence().removeNote(*verse->getSequence().getNoteFor(offGrid), nullptr);
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
        }

        beginTest("A drag on a note's start moves the starts of the selected notes, and their ends stay");
        {
            // The first 6 px of a note are its start: E4 is drawn from 110 to 160 px, D4 here from 160 to 210
            const auto d4 = put(*verse, 62, 4.0, 2.0);
            const auto narrow = put(*verse, 62, 7.0, 0.64);  // from 235 to 251 px: 4 px are left for its start
            TestHelpers::flushMessageQueue();
            const Point<float> onE4Start {113.0f, 96.0f};
            const auto cursorAt = [&](Point<float> point, ModifierKeys mods = {}) {
                editor.mouseMove(mouseEventFor(editor, point, point, mods));
                return editor.getMouseCursor();
            };
            const MouseCursor resizing {MouseCursor::LeftRightResizeCursor}, usual {MouseCursor::NormalCursor};
            expect(cursorAt({110.0f, 96.0f}) == resizing && cursorAt({115.0f, 96.0f}) == resizing, "6 px of it");
            expect(cursorAt({116.0f, 96.0f}) == usual && cursorAt({109.0f, 96.0f}) == usual, "and not beside them");
            expect(cursorAt(onE4Start, withCmd) == usual, "with Cmd a press there selects");
            expect(cursorAt({238.0f, 120.0f}) == resizing && cursorAt({239.0f, 120.0f}) == usual
                   && cursorAt({244.0f, 120.0f}) == usual && cursorAt({245.0f, 120.0f}) == resizing,
                   "a narrow note keeps 6 px to be moved by");
            verse->getSequence().removeNote(*verse->getSequence().getNoteFor(narrow), nullptr);
            TestHelpers::flushMessageQueue();

            mouse.click({185.0f, 120.0f});
            mouse.click(onE4, withCmd);
            TestHelpers::flushMessageQueue();
            mouse.press(onE4Start);
            expect(selected() == Trees {e4, d4}, "a press on a selected note's start keeps the others selected");
            mouse.drag(onE4Start, onE4Start + aBeatOn);
            expect(! undo.canUndo() && startOf(e4) < 2.1, "dragged, nothing is written");
            const auto dragged = snapshotOf(editor);
            expect(dragged.getPixelAt(122, 96) != primary && dragged.getPixelAt(147, 96) == primary,
                   "the grabbed note is drawn from a beat later, to where it ends");
            expect(dragged.getPixelAt(172, 120) != primary && dragged.getPixelAt(197, 120) == primary, "and so is the other");
            mouse.release(onE4Start, onE4Start + aBeatOn);
            expectEquals(startOf(e4), 3.0, "let go, every selected note starts a beat later");
            expectEquals(lengthOf(e4), 1.0, "and ends where it did");
            expectEquals(startOf(d4), 5.0);
            expectEquals(lengthOf(d4), 1.0);
            expectEquals(keyOf(e4), 64, "a pointer that leaves the lane changes no key");
            expectEquals(undo.getUndoDescription(), String("Resize Notes"));
            expect(undo.undo() && ! undo.canUndo());
            expectEquals(startOf(e4), 2.0, "one step brings the starts back");
            expectEquals(lengthOf(d4), 2.0);

            // E4 alone, three beats each way: to a step of the grid, and to the start of its clip
            mouse.click(onE4);
            mouse.dragTo(onE4Start, onE4Start + Point<float>(75.0f, 0.0f));
            expectEquals(startOf(e4), 3.0);
            expectEquals(lengthOf(e4), 1.0, "the grid's step");
            expect(undo.undo() && ! undo.canUndo());
            mouse.dragTo(onE4Start, onE4Start + Point<float>(-75.0f, 0.0f));
            expectEquals(startOf(e4), 0.0, "the clip's start");
            expectEquals(lengthOf(e4), 4.0);
            expect(undo.undo() && ! undo.canUndo());
            notes.deselectAll();
            verse->getSequence().removeNote(*verse->getSequence().getNoteFor(d4), nullptr);

            // A start between the grid's lines goes to one, as an end does: D4 from beat 4.3, at 167.5 px
            const auto offGrid = put(*verse, 62, 4.3, 2.0);
            TestHelpers::flushMessageQueue();
            const Point<float> onOffGridStart {170.0f, 120.0f};
            mouse.dragTo(onOffGridStart, onOffGridStart + Point<float>(16.0f, 0.0f));
            expectWithinAbsoluteError(startOf(offGrid), 5.0, 1.0e-9, "0.64 of a beat on, the nearest line is beat 5");
            expectWithinAbsoluteError(lengthOf(offGrid), 1.3, 1.0e-9, "its end stays off the lines");
            expect(undo.undo() && ! undo.canUndo());
            notes.deselectAll();
            verse->getSequence().removeNote(*verse->getSequence().getNoteFor(offGrid), nullptr);
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
        }

        const auto numNotes = [&] { return (int) notes.getNotes().size(); };
        const auto startsOfSelected = [&] {
            StringArray starts;
            for (const auto& note : notes.getNotes())
                if (note.selected)
                    starts.add(String(note.key) + " " + String(note.beats.getStart().inBeats(), 2));
            return starts.joinIntoString(", ");
        };

        beginTest("With Alt as the button is let go, a drag of notes leaves them and adds copies where it ends");
        {
            const ModifierKeys withAlt {ModifierKeys::leftButtonModifier | ModifierKeys::altModifier};
            const Point<float> onE4End {157.0f, 96.0f}, away = aBeatOn + aLaneUp;
            const auto cursorAt = [&](Point<float> point, ModifierKeys mods) {
                editor.mouseMove(mouseEventFor(editor, point, point, mods));
                return editor.getMouseCursor();
            };
            expect(cursorAt(onE4, ModifierKeys::altModifier) == MouseCursor::CopyingCursor
                   && cursorAt(onE4End, ModifierKeys::altModifier) == MouseCursor::CopyingCursor, "over all of a note");
            expect(cursorAt(emptyLane, ModifierKeys::altModifier) == MouseCursor::NormalCursor, "and not over a lane");

            mouse.click(onC4);
            mouse.click(onE4, withCmd);
            TestHelpers::flushMessageQueue();
            mouse.press(onE4, withAlt);
            mouse.drag(onE4, onE4 + away, withAlt);
            const auto isDrawnAsCopied = [&] {
                const auto image = snapshotOf(editor);  // F4's lane is over E4's
                return image.getPixelAt(120, 96) == light && image.getPixelAt(172, 84) == primary;
            };
            expect(isDrawnAsCopied(), "the note where it was, not selected, and a selected copy");
            expect(! undo.canUndo() && numNotes() == 3 && selected() == Trees {c4, e4}, "dragged, nothing is written");
            // The key alone tells, with the pointer still
            editor.modifierKeysChanged(left);
            expect(! isDrawnAsCopied() && snapshotOf(editor).getPixelAt(172, 84) == primary, "without it a move is drawn");
            expect(editor.getMouseCursor() == MouseCursor::NormalCursor);
            editor.modifierKeysChanged(withAlt);
            expect(isDrawnAsCopied() && editor.getMouseCursor() == MouseCursor::CopyingCursor);
            mouse.release(onE4, onE4 + away, withAlt);
            expectEquals(numNotes(), 5);
            expect(startsOfSelected() == "61 1.00, 65 3.00", "the copies are the selected ones: " + startsOfSelected());
            expect(startOf(e4) < 2.1 && keyOf(e4) == 64 && startOf(c4) < 0.1, "the notes are where they were");
            expectEquals(undo.getUndoDescription(), String("Copy Notes"));
            expect(undo.undo() && ! undo.canUndo() && numNotes() == 3, "one step");

            // What counts is the key as the button is let go
            mouse.click(onE4);
            mouse.press(onE4, withAlt);
            mouse.drag(onE4, onE4 + away, withAlt);
            mouse.release(onE4, onE4 + away);
            expectEquals(numNotes(), 3, "let go before the button: a move");
            expectEquals(startOf(e4), 3.0);
            expect(undo.undo() && ! undo.canUndo());
            mouse.press(onE4End, withAlt);
            mouse.drag(onE4End, onE4End + away, withAlt);
            mouse.release(onE4End, onE4End + away, withAlt);
            expect(numNotes() == 4 && lengthOf(e4) < 2.1, "on its end it copies too");
            expect(undo.undo() && ! undo.canUndo());
            mouse.press(onE4);
            mouse.drag(onE4, onE4 + away);
            mouse.release(onE4, onE4 + away, withAlt);
            expectEquals(numNotes(), 4, "pressed after the button: copies");
            expect(undo.undo() && ! undo.canUndo());

            expect(beginsNoStep([&] {
                mouse.press(onE4, withAlt);
                mouse.drag(onE4, onE4 + away, withAlt);
                mouse.drag(onE4, onE4, withAlt);
                mouse.release(onE4, onE4, withAlt);
            }), "a copy on its note is none");
            expect(beginsNoStep([&] {
                mouse.press(onE4, withAlt);
                mouse.drag(onE4, onE4 + away, withAlt);
                expect(editor.keyPressed(esc));
                mouse.release(onE4, onE4 + away, withAlt);
            }), "given up by Esc");
            expect(beginsNoStep([&] { mouse.click(onE4, withAlt); }) && selected() == Trees {e4}, "a click selects");
            expectEquals(numNotes(), 3);
            notes.deselectAll();
            undo.clearUndoHistory();
        }

        beginTest("Duplicate repeats the selected notes after them, a whole number of the grid's steps later");
        {
            expect(! editor.hasSelectedNotes() && beginsNoStep([&] { editor.duplicateSelectedNotes(); }), "none is selected");
            mouse.click(onC4);
            mouse.click(onE4, withCmd);
            expect(editor.hasSelectedNotes());
            editor.duplicateSelectedNotes();  // they are on beats 0 to 4
            expectEquals(startsOfSelected(), String("60 4.00, 64 6.00"));
            expectEquals(undo.getUndoDescription(), String("Duplicate Notes"));
            expect(undo.undo() && ! undo.canUndo() && numNotes() == 3);

            // A pattern that ends with a rest, and starts off the grid: a beat's step is what it takes
            const auto brief = put(*verse, 62, 0.2, 0.5);
            TestHelpers::flushMessageQueue();
            notes.selectOnly(brief);
            editor.duplicateSelectedNotes();
            expectEquals(startsOfSelected(), String("62 1.20"));
            editor.duplicateSelectedNotes();
            expectEquals(startsOfSelected(), String("62 2.20"), "and the copy again");
            expect(undo.undo() && undo.undo() && ! undo.canUndo());
            verse->getSequence().removeNote(*verse->getSequence().getNoteFor(brief), nullptr);
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();

            // A button that is down has the notes
            mouse.click(onC4);
            mouse.press(onC4);
            expect(beginsNoStep([&] { editor.duplicateSelectedNotes(); editor.cutSelectedNotes(); editor.pasteNotes(); }));
            mouse.release(onC4, onC4);
        }

        beginTest("Copied notes are pasted at the playhead: in the open clip, or in the one that is there");
        {
            auto& clipboard = *tracktion::Clipboard::getInstance();
            clipboard.clear();
            expect(ClipEditor::show(view, *verse));
            mouse.click(onC4);
            mouse.click(onE4, withCmd);
            transport.setPosition(2_tp);  // beat 4
            expect(! editor.canPasteNotes(), "nothing is copied yet");
            expect(beginsNoStep([&] { editor.copySelectedNotes(); }), "a copy writes nothing");
            expect(editor.canPasteNotes());
            zoom.setViewY(80.0);
            editor.pasteNotes();
            expectEquals(startsOfSelected(), String("60 4.00, 64 6.00"));
            expectEquals(undo.getUndoDescription(), String("Paste Notes"));
            expectEquals(zoom.getViewY(), 60.0, "the keys scroll by as little as shows them");
            zoom.setViewY(52.5);
            expect(undo.undo() && ! undo.canUndo() && numNotes() == 3);

            transport.setPosition(5_tp);
            expect(! editor.canPasteNotes() && beginsNoStep([&] { editor.pasteNotes(); }), "no clip is there");
            transport.setPosition(6_tp);
            editor.pasteNotes();
            expectEquals(startsOfSelected(), String("60 12.00, 64 14.00"), "Chorus is");
            expect(view.clipEditorClip.get() == chorus->itemID, "and is the open clip now");
            expect(undo.undo() && ! undo.canUndo());
            expect(ClipEditor::show(view, *verse));

            mouse.click(onE4);
            editor.cutSelectedNotes();
            expectEquals(numNotes(), 2);
            expectEquals(undo.getUndoDescription(), String("Cut Notes"));
            transport.setPosition(0_tp);
            editor.pasteNotes();
            expectEquals(startsOfSelected(), String("64 0.00"));
            expect(undo.undo() && undo.undo() && ! undo.canUndo());
            expectEquals(numNotes(), 3);
            clipboard.clear();
            transport.setPosition(1_tp);
            notes.deselectAll();
            editor.repaint();
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
        }

        beginTest("Esc, a lost press and an editor that goes give a drag of notes up: nothing is written");
        {
            const Point<float> onE4End {157.0f, 96.0f};
            mouse.click(onC4);
            mouse.click(onE4, withCmd);
            TestHelpers::flushMessageQueue();
            const auto before = snapshotOf(editor);
            for (const auto& from : {onE4, onE4End}) {
                expect(beginsNoStep([&] {
                    mouse.press(from);
                    mouse.drag(from, from + aBeatOn + aLaneUp);
                    expect(differIn(before, snapshotOf(editor), editor.getLocalBounds()), "dragged, it is drawn so");
                    expect(editor.keyPressed(esc), "Esc is taken");
                    expect(! differIn(before, snapshotOf(editor), editor.getLocalBounds()), "and the notes are drawn where they are");
                    mouse.drag(from, from + aBeatOn + aBeatOn);
                    expect(! differIn(before, snapshotOf(editor), editor.getLocalBounds()), "what follows draws nothing");
                    mouse.release(from, from + aBeatOn + aBeatOn);
                }), "given up by Esc");
                expect(selected() == Trees {c4, e4}, "the selection as it was");
                expect(startOf(e4) < 2.1 && lengthOf(e4) < 2.1 && keyOf(e4) == 64 && startOf(c4) < 0.1);

                // A press whose release never came is given up by the next
                expect(beginsNoStep([&] {
                    mouse.press(from);
                    mouse.drag(from, from + aBeatOn);
                    mouse.press(onG4, withCmd);
                    mouse.release(onG4, onG4, withCmd);
                }), "a lost press");
                expect(selected() == Trees {c4, e4, g4});
                expect(startOf(e4) < 2.1 && lengthOf(e4) < 2.1 && startOf(g4) < 13.1);
                mouse.click(onG4, withCmd);

                // The grabbed note gone before the button is let go: the others stay where they are
                mouse.press(from);
                mouse.drag(from, from + aBeatOn);
                undo.beginNewTransaction("Gone");
                verse->getSequence().removeNote(*verse->getSequence().getNoteFor(e4), &undo);
                TestHelpers::flushMessageQueue();
                expect(snapshotOf(editor).getPixelAt(72, 144) == primary, "it paints, C4 where it is");
                mouse.release(from, from + aBeatOn);
                expectEquals(undo.getUndoDescription(), String("Gone"), "no step of the drag");
                expect(startOf(c4) < 0.1 && lengthOf(c4) < 1.1);
                expect(undo.undo() && ! undo.canUndo());
                TestHelpers::flushMessageQueue();
                mouse.click(onC4);
                mouse.click(onE4, withCmd);
                TestHelpers::flushMessageQueue();
            }

            // An editor that goes with a note dragged in it
            expect(beginsNoStep([&] {
                for (const auto& from : {onE4, onE4End}) {
                    NoteEditorComponent other(view, grid);
                    other.setLeftColumnWidth(keysWidth);
                    other.setSize(keysWidth + axisWidth, height);
                    other.setClip(verse.get());
                    other.mouseDown(mouseEventFor(other, from, from, left));
                    other.mouseDrag(mouseEventFor(other, from + aBeatOn, from, left));
                }
            }), "an editor destroyed mid-drag");
            expect(startOf(e4) < 2.1 && lengthOf(e4) < 2.1 && startOf(c4) < 0.1);
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
        }

        // The arrow keys, as the editor gets them while it has the keyboard focus
        const int shiftKey = ModifierKeys::shiftModifier;
        const auto arrow = [&](int keyCode, int mods = 0) { return editor.keyPressed(KeyPress(keyCode, ModifierKeys(mods), 0)); };
        const auto undoAll = [&](int steps) {
            for (int i = 0; i < steps; ++i)
                expect(undo.undo(), "step " + String(i + 1) + " of " + String(steps));
            return ! undo.canUndo();
        };

        beginTest("The arrow keys move the selected notes: Left and Right a step of the grid, Up and Down a key");
        {
            mouse.click(onC4);
            mouse.click(onE4, withCmd);
            TestHelpers::flushMessageQueue();
            expect(arrow(KeyPress::rightKey), "the key is the editor's");
            expectEquals(startOf(c4), 1.0, "every selected note is a step of the grid on: a beat here");
            expectEquals(startOf(e4), 3.0);
            expectEquals(lengthOf(e4), 2.0, "as long as it was");
            expect(keyOf(e4) == 64 && keyOf(c4) == 60, "and on its key");
            expectEquals(startOf(g4), 13.0, "and no other note");
            expectEquals(undo.getUndoDescription(), String("Move Notes"));
            expect(selected() == Trees {c4, e4}, "they stay selected");
            expect(snapshotOf(editor).getPixelAt(170, 96) == primary, "and are drawn where they are now");

            // Each press is a step to undo, also with no pause between two: as the repeats of a key held down
            expect(arrow(KeyPress::leftKey));
            expectEquals(startOf(e4), 2.0, "a step back");
            expectEquals(startOf(c4), 0.0);
            expect(arrow(KeyPress::rightKey) && arrow(KeyPress::rightKey));
            expectEquals(startOf(e4), 4.0, "two steps on");
            expect(undo.undo());
            expectEquals(startOf(e4), 3.0, "one undo takes back one press");
            expect(undo.undo());
            expectEquals(startOf(e4), 2.0);
            expect(undo.undo());
            expectEquals(startOf(e4), 3.0, "and the next the press before it");
            expect(undo.undo());
            expectEquals(startOf(e4), 2.0);
            expectEquals(startOf(c4), 0.0);
            expect(! undo.canUndo(), "four presses were four steps");
            expect(undo.redo());
            expectEquals(startOf(e4), 3.0, "and a press is done again by one");
            expect(undoAll(1));

            expect(arrow(KeyPress::upKey));
            expect(keyOf(e4) == 65 && keyOf(c4) == 61, "a key up");
            expect(startOf(e4) < 2.1 && startOf(c4) < 0.1 && lengthOf(e4) > 1.9, "where they were in time");
            expectEquals(undo.getUndoDescription(), String("Move Notes"));
            expect(arrow(KeyPress::downKey) && arrow(KeyPress::downKey));
            expect(keyOf(e4) == 63 && keyOf(c4) == 59, "and two down");
            expect(keyOf(g4) == 67);
            expect(undoAll(3), "a step each");
            expect(keyOf(e4) == 64 && keyOf(c4) == 60);
            notes.deselectAll();
            undo.clearUndoHistory();
        }

        beginTest("With Shift the arrow keys move the selected notes a bar, or an octave");
        {
            mouse.click(onC4);
            expect(arrow(KeyPress::rightKey, shiftKey));
            expectEquals(startOf(c4), 4.0, "a bar on: four beats");
            expect(arrow(KeyPress::leftKey, shiftKey));
            expectEquals(startOf(c4), 0.0, "and back");
            expect(arrow(KeyPress::upKey, shiftKey));
            expectEquals(keyOf(c4), 72, "an octave up");
            expectEquals(startOf(c4), 0.0);
            expect(arrow(KeyPress::downKey, shiftKey) && arrow(KeyPress::downKey, shiftKey));
            expectEquals(keyOf(c4), 48, "and two down");
            expectEquals(keyOf(e4), 64, "a note that is not selected stays");
            expect(undoAll(5), "a step each");
            expect(keyOf(c4) == 60 && startOf(c4) < 0.1);
            zoom.setViewY(52.5);  // the keys went after the note: see below
            notes.deselectAll();
            undo.clearUndoHistory();
        }

        beginTest("The selected notes go as one as far as they can, and a press they can't follow is the editor's and writes nothing");
        {
            mouse.click(onC4);
            mouse.click(onE4, withCmd);
            // C4 is on its clip's start: neither goes back
            expect(beginsNoStep([&] { expect(arrow(KeyPress::leftKey), "taken all the same"); }), "no step to undo");
            expect(beginsNoStep([&] { expect(arrow(KeyPress::leftKey, shiftKey)); }));
            expect(startOf(c4) < 0.1 && startOf(e4) > 1.9 && startOf(e4) < 2.1);

            // The clip is eight beats long and E4 ends on its fourth. A beat on, then a bar is asked for and
            // three beats of it are left
            expect(arrow(KeyPress::rightKey) && arrow(KeyPress::rightKey, shiftKey));
            expectEquals(startOf(e4), 6.0, "E4 stops at its clip's end");
            expectEquals(startOf(c4), 4.0, "and C4 goes as far as E4, not the bar");
            expect(beginsNoStep([&] { expect(arrow(KeyPress::rightKey)); }), "at the end no further");
            expect(undoAll(2));

            // The highest key: five octaves up E4 is on 124 and has three keys to go
            for (int octave = 0; octave < 5; ++octave)
                expect(arrow(KeyPress::upKey, shiftKey));
            expect(keyOf(e4) == 124 && keyOf(c4) == 120);
            expect(arrow(KeyPress::upKey, shiftKey));
            expectEquals(keyOf(e4), 127, "E4 stops on the highest key");
            expectEquals(keyOf(c4), 123, "and the chord keeps its shape");
            expect(beginsNoStep([&] { expect(arrow(KeyPress::upKey)); }), "on the highest key no further");
            expect(undoAll(6));
            expect(keyOf(e4) == 64 && keyOf(c4) == 60);
            zoom.setViewY(52.5);  // the keys went after the notes: see below

            // Notes of two clips are one group too: G4 has a beat to its clip's start
            mouse.click(onE4);
            mouse.click(onG4, withCmd);
            expect(arrow(KeyPress::leftKey) && arrow(KeyPress::leftKey));
            expectEquals(startOf(g4), 12.0, "G4 a beat back, on its clip's start");
            expectEquals(startOf(e4), 1.0, "and E4 no further than G4");
            expect(undoAll(1), "one step for the notes of both clips, and none for the press that moved nothing");
            expect(ClipEditor::show(view, *verse));
            notes.deselectAll();
            undo.clearUndoHistory();
        }

        beginTest("With no note selected the arrow keys are not the editor's, nor is an arrow with Cmd or Alt; with a button down they do nothing");
        {
            const int arrows[] = {KeyPress::leftKey, KeyPress::rightKey, KeyPress::upKey, KeyPress::downKey};
            expect(selected().empty());
            for (const int code : arrows)
                expect(! arrow(code) && ! arrow(code, shiftKey), "no note is selected: the key goes on to the app's commands");
            selection.selectOnly(*verse);
            expect(! arrow(KeyPress::rightKey) && ! arrow(KeyPress::upKey), "a clip selected is no note");
            selection.deselectAll();

            mouse.click(onE4);
            expect(beginsNoStep([&] {
                for (const int code : arrows) {
                    expect(! arrow(code, ModifierKeys::commandModifier), "with Cmd an arrow is a command's");
                    expect(! arrow(code, ModifierKeys::altModifier) && ! arrow(code, ModifierKeys::altModifier | shiftKey));
                }
                expect(! arrow(KeyPress::homeKey) && ! arrow(KeyPress::pageUpKey) && ! arrow('a'), "other keys too");
            }), "and none of them moves a note");
            expect(startOf(e4) > 1.9 && startOf(e4) < 2.1 && keyOf(e4) == 64);

            // A button down has the notes: an arrow is the editor's then, and does nothing
            expect(beginsNoStep([&] {
                mouse.press(onE4);
                expect(arrow(KeyPress::rightKey) && arrow(KeyPress::upKey, shiftKey), "taken");
                mouse.drag(onE4, onE4 + aBeatOn);
                expect(arrow(KeyPress::rightKey));
                expect(editor.keyPressed(esc));
                mouse.release(onE4, onE4 + aBeatOn);
            }), "with a button down");
            expect(startOf(e4) > 1.9 && startOf(e4) < 2.1 && keyOf(e4) == 64);
            notes.deselectAll();
        }

        beginTest("The view goes after notes that an arrow key takes out of it, by the least that shows them");
        {
            zoom.setJumpsToStoppedPlayhead(false);  // as the panel's zoom: the stopped playhead does not scroll it
            // The keys: 52.5 to 72.5 show, twenty lanes. E4 is on 64
            mouse.click(onE4);
            for (int semitone = 0; semitone < 7; ++semitone)
                expect(arrow(KeyPress::upKey));
            expectEquals(keyOf(e4), 71);
            expectEquals(zoom.getViewY(), 52.5, "in the view still: the keys stay");
            const auto unscrolled = snapshotOf(editor);
            expect(arrow(KeyPress::upKey));
            expectEquals(zoom.getViewY(), 53.0, "half a lane out at the top: the keys go half a lane");
            expectEquals(editor.getNoteBounds(noteOf(notes, e4)).getY(), 0.0f, "the note's lane is the top one");
            expect(differIn(unscrolled, snapshotOf(editor), Rectangle<int>(0, 0, keysWidth, height)), "and the keys are drawn there");
            expect(arrow(KeyPress::downKey, shiftKey));
            expectEquals(zoom.getViewY(), 53.0, "an octave down is in the view");
            expect(arrow(KeyPress::downKey, shiftKey));
            expectEquals(keyOf(e4), 48);
            expectEquals(zoom.getViewY(), 48.0, "and one more is under it: the note's lane is the bottom one");
            expectEquals(editor.getNoteBounds(noteOf(notes, e4)).getBottom(), static_cast<float>(height));
            expect(arrow(KeyPress::rightKey));
            expectEquals(zoom.getViewY(), 48.0, "a move in time leaves the keys");
            expect(undoAll(11));
            expectEquals(zoom.getViewY(), 48.0, "an undo scrolls nothing");

            // Notes over more keys than the view holds: the view stays where it is
            zoom.setViewY(52.5);
            const auto high = put(*verse, 90, 5.0, 1.0);
            TestHelpers::flushMessageQueue();
            mouse.click(onC4);
            notes.toggle(high);
            expect(selected() == Trees {c4, high});
            expect(arrow(KeyPress::upKey, shiftKey));
            expect(keyOf(c4) == 72 && keyOf(high) == 102);
            expectEquals(zoom.getViewY(), 52.5, "thirty-one keys in a view of twenty");
            expect(undoAll(1));
            verse->getSequence().removeNote(*verse->getSequence().getNoteFor(high), nullptr);
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();

            // Time: the first two seconds show, 200 px a second, and E4 ends on the view's right edge
            zoom.setRange({0_tp, 2_tp});
            const auto startOfView = [&] { return zoom.getRange().getStart().inSeconds(); };
            const double step = grid.getGridStepFrom(1_tp, true).inSeconds();
            expect(step > 0.01 && step < 0.5, "a step of the grid at this zoom: " + String(step));
            mouse.click({300.0f, 96.0f});
            expect(selected() == Trees {e4});
            expect(arrow(KeyPress::rightKey));
            expectWithinAbsoluteError(startOf(e4), 2.0 + step * 2.0, 1.0e-9, "a step of this zoom's grid on");
            expectWithinAbsoluteError(startOfView(), step, 1.0e-9, "its end is a step out: the view goes a step");
            expect(arrow(KeyPress::leftKey) && arrow(KeyPress::leftKey));
            expectWithinAbsoluteError(startOfView(), step, 1.0e-9, "back inside the view: the view stays");
            expect(arrow(KeyPress::upKey));
            expectWithinAbsoluteError(startOfView(), step, 1.0e-9, "a move in keys leaves the time axis");
            expect(arrow(KeyPress::leftKey, shiftKey));
            expectWithinAbsoluteError(startOf(e4), 0.0, 1.0e-9, "a bar back is asked for: to its clip's start");
            expectWithinAbsoluteError(startOfView(), 0.0, 1.0e-9, "its start is out on the left: the view goes there");
            expect(arrow(KeyPress::rightKey, shiftKey));
            expectWithinAbsoluteError(startOfView(), 1.0, 1.0e-9, "a bar on, from 2 to 3 s: the view ends where the note does");
            expect(undoAll(6));

            // A note longer than the view: the view stays
            zoom.setRange({0_tp, tracktion::TimePosition::fromSeconds(0.5)});
            expect(arrow(KeyPress::rightKey, shiftKey));
            expectEquals(startOf(e4), 6.0);
            expectEquals(startOfView(), 0.0, "a second of note in half a second of view");
            expect(undoAll(1));

            // A view that follows the playhead is the playhead's: the keys go after the notes, and the time does not
            zoom.setRange({0_tp, 2_tp});
            transport.setPosition(0_tp);
            transport.play(false);
            expect(zoom.isFollowingPlayhead());
            const double followed = startOfView();
            expect(arrow(KeyPress::rightKey));
            expectGreaterThan(startOf(e4), 2.0);
            expectEquals(startOfView(), followed, "in playback with Follow on the time axis is left to the playhead");
            transport.stop(false, false);
            TestHelpers::flushMessageQueue();
            expect(undoAll(1));

            zoom.setRange({0_tp, 8_tp});
            zoom.setViewY(52.5);
            zoom.setJumpsToStoppedPlayhead(true);
            transport.setPosition(1_tp);
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
        }

        // What the track is sent live, as from a keyboard: the notes that are heard. On channel 1, at a note's
        // own velocity, which is 100 for the fixture's
        beginTest("A pressed note is heard on its track from the press to its end; an empty lane is not");
        {
            // From silence, however long ago an arrow key let a note be heard for a moment: a press's end ends it
            mouse.click(onE4);
            notes.deselectAll();
            TestHelpers::LiveNotes live(*track);
            const String none;
            mouse.press(onE4);
            expectEquals(live.take(), String("on 64 ch1 v100"), "at the press");
            mouse.release(onE4, onE4);
            expectEquals(live.take(), String("off 64 ch1"), "to the release, on the channel it was struck on");
            mouse.click(onG4);
            expectEquals(live.take(), String("on 67 ch1 v100, off 67 ch1"), "a note of the track's other clip, on the same track");
            expect(ClipEditor::show(view, *verse));

            // At the note's own velocity
            const auto soft = verse->getSequence().addNote(62, at(5.0), beats(1.0), 73, 0, nullptr)->state;
            TestHelpers::flushMessageQueue();
            mouse.click({197.0f, 120.0f});
            expectEquals(live.take(), String("on 62 ch1 v73, off 62 ch1"));
            verse->getSequence().removeNote(*verse->getSequence().getNoteFor(soft), nullptr);
            TestHelpers::flushMessageQueue();

            // Where no note is, nothing is heard
            mouse.click(emptyLane);
            mouse.dragTo({100.0f, 80.0f}, {170.0f, 110.0f});
            mouse.click(onE4, rightButton);
            expectEquals(live.take(), none, "a lane, a rectangle over a note, the menu's button");
            notes.deselectAll();

            // A note that a click adds to the selected ones is heard, and one that it takes out is not
            mouse.click(onC4);
            live.take();
            mouse.press(onE4, withCmd);
            expectEquals(live.take(), String("on 64 ch1 v100"), "added with Cmd");
            mouse.release(onE4, onE4, withCmd);
            expectEquals(live.take(), String("off 64 ch1"));
            mouse.click(onE4, withCmd);
            expect(selected() == Trees {c4});
            expectEquals(live.take(), none, "taken out with Cmd");
            mouse.click(onE4, withShift);
            expectEquals(live.take(), String("on 64 ch1 v100, off 64 ch1"), "added with Shift");
            mouse.click(onE4, withShift);
            expectEquals(live.take(), String("on 64 ch1 v100, off 64 ch1"), "and Shift takes none out");

            // A note's end: heard as long as the button is down, whatever its length comes to be
            const Point<float> onE4End {157.0f, 96.0f};
            mouse.press(onE4End);
            expectEquals(live.take(), String("on 64 ch1 v100"));
            mouse.drag(onE4End, onE4End + aBeatOn);
            expectEquals(live.take(), none, "its key is the same");
            mouse.release(onE4End, onE4End + aBeatOn);
            expectEquals(live.take(), String("off 64 ch1"));
            expect(undo.undo());

            // However the press ends
            mouse.press(onE4);
            live.take();
            expect(editor.keyPressed(esc));
            expectEquals(live.take(), String("off 64 ch1"), "Esc ends the note with the press");
            mouse.release(onE4, onE4);
            expectEquals(live.take(), none, "and the release has none to end");
            mouse.press(onE4);
            mouse.press(onC4);
            expectEquals(live.take(), String("on 64 ch1 v100, off 64 ch1, on 60 ch1 v100"), "a lost press: its note ends before the next");
            mouse.release(onC4, onC4);
            expectEquals(live.take(), String("off 60 ch1"));
            // In an editor of its own: one that closes its clip lets its TrackNotes go, which `notes` here is
            {
                NoteEditorComponent other(view, grid);
                other.setLeftColumnWidth(keysWidth);
                other.setSize(keysWidth + axisWidth, height);
                other.setClip(verse.get());
                other.mouseDown(mouseEventFor(other, onE4, onE4, left));
                expectEquals(live.take(), String("on 64 ch1 v100"));
                other.setClip(nullptr);
                expectEquals(live.take(), String("off 64 ch1"), "the clip closed under the button");
                other.setClip(verse.get());
                other.mouseDown(mouseEventFor(other, onE4, onE4, left));
                expectEquals(live.take(), String("on 64 ch1 v100"));
            }
            expectEquals(live.take(), String("off 64 ch1"), "an editor that goes with the button down");

            // The two clicks that delete a note let it be heard twice, and then it is gone
            mouse.doubleClick(onE4);
            expectEquals(live.take(), String("on 64 ch1 v100, off 64 ch1, on 64 ch1 v100, off 64 ch1"));
            expect(undo.undo());
            TestHelpers::flushMessageQueue();
            notes.deselectAll();
            undo.clearUndoHistory();
        }

        // The keys' column is 20 to 60 across here, a piano's black keys to 42. The lanes' tops: E4 90, D#4 102,
        // D4 114, C#4 126, C4 138
        beginTest("A key left of the notes plays while it is held, and changes nothing");
        {
            TestHelpers::LiveNotes live(*track);
            const String none;
            const Point<float> e4Key {30.0f, 96.0f}, d4Key {30.0f, 120.0f}, cSharp4Key {30.0f, 132.0f}, c4Key {30.0f, 144.0f};
            const auto playedAt = [&](Point<float> position) {
                mouse.click(position);
                return live.take();
            };
            mouse.click(onC4);
            live.take();
            const auto before = verse->state.createCopy();
            const auto playhead = transport.getPosition();
            const auto shownKeys = zoom.getViewY();

            const auto unpressed = editor.createComponentSnapshot(editor.getLocalBounds());
            const auto colourOf = [&](Point<int> position) {
                return editor.createComponentSnapshot(editor.getLocalBounds()).getPixelAt(position.x, position.y);
            };
            const Point<int> besideE4Name {25, 96};
            mouse.press(e4Key);
            expectEquals(live.take(), String("on 64 ch1 v100"), "at the press, as hard as a new note");
            expect(colourOf(besideE4Name) == Colors::Theme::primary, "the key is lit");
            expect(colourOf({50, 104}) == Colors::Theme::primary, "to the middle of the black key beside it");
            expect(colourOf({30, 104}) == unpressed.getPixelAt(30, 104), "which is drawn as it was");
            mouse.drag(e4Key, e4Key + Point<float>(1.0f, 1.0f));
            expectEquals(live.take(), none, "held");
            mouse.drag(e4Key, d4Key);
            expectEquals(live.take(), String("off 64 ch1, on 62 ch1 v100"), "a drag goes over the keys");
            expect(colourOf(besideE4Name) == unpressed.getPixelAt(besideE4Name.x, besideE4Name.y));
            mouse.drag(e4Key, cSharp4Key.withX(200.0f));
            expectEquals(live.take(), String("off 62 ch1, on 60 ch1 v100"), "level with the keys, off the column: a white one");
            mouse.drag(e4Key, {30.0f, -500.0f});
            expectEquals(live.take(), none, "where no key is, the last one sounds on");
            mouse.release(e4Key, {30.0f, -500.0f});
            expectEquals(live.take(), String("off 60 ch1"));

            // The key that is seen under the pointer: right of a black key it is a white one
            expectEquals(playedAt(cSharp4Key), String("on 61 ch1 v100, off 61 ch1"));
            expectEquals(playedAt({50.0f, 129.0f}), String("on 62 ch1 v100, off 62 ch1"), "the upper half is D4's");
            expectEquals(playedAt({50.0f, 135.0f}), String("on 60 ch1 v100, off 60 ch1"), "the lower half is C4's");
            setNoteKeys(engine, NoteKeys::blocks);
            expectEquals(playedAt({50.0f, 129.0f}), String("on 61 ch1 v100, off 61 ch1"), "a block is as wide as the column");
            setNoteKeys(engine, NoteKeys::hidden);
            expectEquals(playedAt(c4Key), none, "no keys, nothing to play");
            setNoteKeys(engine, NoteKeys::piano);

            view.clipEditorNewNoteVelocity = 73;
            expectEquals(playedAt(c4Key), String("on 60 ch1 v73, off 60 ch1"));
            view.clipEditorNewNoteVelocity = NoteEdits::defaultVelocity;
            mouse.doubleClick(c4Key);
            expectEquals(live.take(), String("on 60 ch1 v100, off 60 ch1, on 60 ch1 v100, off 60 ch1"));

            mouse.press(c4Key);
            live.take();
            expect(editor.keyPressed(esc));
            expectEquals(live.take(), String("off 60 ch1"), "Esc lets the key go");
            mouse.drag(c4Key, e4Key);
            mouse.release(c4Key, e4Key);
            expectEquals(live.take(), none);

            expect(verse->state.isEquivalentTo(before));
            expect(! undo.canUndo());
            expect(selected() == Trees {c4}, "what was selected still is");
            expectEquals(transport.getPosition().inSeconds(), playhead.inSeconds());
            expectEquals(zoom.getViewY(), shownKeys);

            // A view taller than the keys has none above the highest: a press there plays nothing, wherever it goes
            const int allKeys = 128 * 12;
            editor.setSize(editor.getWidth(), allKeys + 100);
            mouse.press({30.0f, 50.0f});
            mouse.drag({30.0f, 50.0f}, {30.0f, 106.0f});
            mouse.release({30.0f, 50.0f}, {30.0f, 106.0f});
            expectEquals(live.take(), none);
            expectEquals(playedAt({30.0f, 106.0f}), String("on 127 ch1 v100, off 127 ch1"));
            editor.setSize(editor.getWidth(), height);
            zoom.setViewY(shownKeys);
            notes.deselectAll();
        }

        beginTest("A wheel with Option makes the keys taller or shorter around the pointer");
        {
            const auto turn = [&](Point<float> point, float deltaY, int mods = ModifierKeys::altModifier) {
                editor.mouseWheelMove(mouseEventFor(editor, point, point, ModifierKeys(mods)), wheel(0.0f, deltaY));
            };
            const Point<float> overE4 {200.0f, 96.0f};  // the middle of its lane
            const auto range = zoom.getRange();
            const int panelsWheels = holder.wheels;
            const auto shownBefore = std::exchange(editor.onShownKeysChange, nullptr);
            int numShownChanges = 0;
            editor.onShownKeysChange = [&] { ++numShownChanges; };
            edit->resetChangedStatus();
            turn(overE4, 0.2f);
            expectEquals(editor.getPitchAxis().getKeyHeight(), 24, "as much as Cmd zooms the time: twice for this turn");
            expectEquals(editor.getPitchAxis().yOfKey(64), 84.0f, "E4's middle is under the pointer still");
            expect(editor.getNoteBounds(noteOf(notes, e4)) == Rectangle<float>(110.0f, 84.0f, 50.0f, 24.0f));
            expect(snapshotOf(editor).getPixelAt(135, 104) == light, "its note is as tall");
            expectEquals(numShownChanges, 1, "the scroll bar beside it hears of it");
            for (int i = 0; i < 10; ++i)
                turn({30.0f, 96.0f}, -0.02f);
            expectEquals(editor.getPitchAxis().getKeyHeight(), 12, "small turns add up, over the keys too");
            expectWithinAbsoluteError(zoom.getViewY(), 52.5, 0.1);
            turn(overE4, 100.0f);
            expectEquals(editor.getPitchAxis().getKeyHeight(), MidiPitchAxis::maxKeyHeight);
            const double keys = zoom.getViewY();
            turn(overE4, 0.1f);
            expectEquals(zoom.getViewY(), keys, "at the limit nothing moves");

            // Presses find the keys and the lanes where they are now
            {
                TestHelpers::LiveNotes live(*track);
                mouse.click({30.0f, 96.0f});
                expectEquals(live.take(), String("on 64 ch1 v100, off 64 ch1"));
                const auto onNote = editor.getNoteBounds(noteOf(notes, e4)).getCentre();
                mouse.dragTo(onNote, onNote - Point<float>(0.0f, (float) MidiPitchAxis::maxKeyHeight));
                expectEquals(keyOf(e4), 65, "a lane is a key");
                expect(undo.undo() && ! undo.canUndo());
                notes.deselectAll();
                TestHelpers::flushMessageQueue();
            }

            turn(overE4, -100.0f);
            expectEquals(editor.getPitchAxis().getKeyHeight(), MidiPitchAxis::minKeyHeight);
            turn(overE4, 0.2f, ModifierKeys::altModifier | ModifierKeys::commandModifier);
            turn(overE4, 0.2f, ModifierKeys::altModifier | ModifierKeys::shiftModifier);
            expectEquals(holder.wheels, panelsWheels + 2, "with Cmd or Shift as well it is the panel's");
            expectEquals(editor.getPitchAxis().getKeyHeight(), MidiPitchAxis::minKeyHeight);
            expect(zoom.getRange() == range, "none of it is the time's");
            expect(! undo.canUndo());

            // Saved with the editor's zoom, and read back
            turn(overE4, 0.1f);
            const int saved = editor.getPitchAxis().getKeyHeight();
            expect(zoomState.hasProperty(IDs::viewUnitHeight));
            {
                NoteEditorComponent other(view, grid);
                other.setLeftColumnWidth(keysWidth);
                other.setSize(keysWidth + axisWidth, height);
                other.setClip(verse.get());
                expectEquals(other.getPitchAxis().getKeyHeight(), saved);
            }
            for (const auto& damaged : {var(0.0), var(-3.0), var("nan"), var("tall")}) {
                zoomState.setProperty(IDs::viewUnitHeight, damaged, nullptr);
                expectEquals(editor.getPitchAxis().getKeyHeight(), MidiPitchAxis::defaultKeyHeight, damaged.toString());
            }
            zoomState.removeProperty(IDs::viewUnitHeight, nullptr);
            zoom.setViewY(52.5);

            // Option held for a drag's copies: the wheel scrolls, as in any drag
            mouse.press(onE4, ModifierKeys::leftButtonModifier | ModifierKeys::altModifier);
            turn(onE4, 0.12f, ModifierKeys::leftButtonModifier | ModifierKeys::altModifier);
            expectEquals(editor.getPitchAxis().getKeyHeight(), 12);
            expectWithinAbsoluteError(zoom.getViewY(), 54.5, 1.0e-6);
            expect(editor.keyPressed(esc));
            zoom.setViewY(52.5);
            editor.onShownKeysChange = shownBefore;
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
        }

        beginTest("A dragged note is heard on the key the drag has it on");
        {
            TestHelpers::LiveNotes live(*track);
            const String none;
            mouse.click(onC4);
            mouse.click(onE4, withCmd);
            TestHelpers::flushMessageQueue();
            live.take();
            mouse.press(onE4);
            expectEquals(live.take(), String("on 64 ch1 v100"));
            mouse.drag(onE4, onE4 + Point<float>(2.0f, -1.0f));
            mouse.drag(onE4, onE4 + aBeatOn);
            expectEquals(live.take(), none, "in time only: the key that is heard stays");
            mouse.drag(onE4, onE4 + aBeatOn + aLaneUp);
            expectEquals(live.take(), String("off 64 ch1, on 65 ch1 v100"), "a lane up: the old key ends and the new one is struck");
            mouse.drag(onE4, onE4 + aLaneUp);
            expectEquals(live.take(), none, "along the new lane");
            mouse.drag(onE4, onE4 + aLaneUp + aLaneUp + aLaneUp);
            expectEquals(live.take(), String("off 65 ch1, on 67 ch1 v100"), "the grabbed note's key, not the other selected note's");
            mouse.drag(onE4, onE4);
            expectEquals(live.take(), String("off 67 ch1, on 64 ch1 v100"), "back on its own key");
            mouse.drag(onE4, onE4 - aLaneUp);
            expectEquals(live.take(), String("off 64 ch1, on 63 ch1 v100"));
            mouse.release(onE4, onE4 - aLaneUp);
            expectEquals(live.take(), String("off 63 ch1"), "let go, the key it was left on ends");
            expectEquals(keyOf(e4), 63);
            expect(undo.undo());

            // Given up by Esc, the note ends on the key the drag had it on
            mouse.press(onE4);
            mouse.drag(onE4, onE4 + aLaneUp);
            live.take();
            expect(editor.keyPressed(esc));
            expectEquals(live.take(), String("off 65 ch1"));
            mouse.drag(onE4, onE4 + aLaneUp + aLaneUp);
            mouse.release(onE4, onE4 + aLaneUp + aLaneUp);
            expectEquals(live.take(), none, "and what follows of the gesture is silent");

            // A group that stops is heard where it stops: F#9 has one key to go, and B8 goes one with it
            const auto b8 = put(*verse, 123, 5.0, 1.0), fSharp9 = put(*verse, 126, 5.0, 1.0);
            zoom.setViewY(108.0);
            TestHelpers::flushMessageQueue();
            const Point<float> onB8 {197.0f, 54.0f}, onFSharp9 {197.0f, 18.0f};
            mouse.click(onB8);
            mouse.click(onFSharp9, withCmd);
            live.take();
            mouse.press(onB8);
            mouse.drag(onB8, onB8 + aLaneUp + aLaneUp + aLaneUp);
            expectEquals(live.take(), String("on 123 ch1 v100, off 123 ch1, on 124 ch1 v100"), "one key up, as it is drawn");
            expect(editor.keyPressed(esc));
            for (const auto& note : {b8, fSharp9})
                verse->getSequence().removeNote(*verse->getSequence().getNoteFor(note), nullptr);
            zoom.setViewY(52.5);
            TestHelpers::flushMessageQueue();
            live.take();

            // An editor that goes mid-drag ends the key the drag had
            {
                NoteEditorComponent other(view, grid);
                other.setLeftColumnWidth(keysWidth);
                other.setSize(keysWidth + axisWidth, height);
                other.setClip(verse.get());
                other.mouseDown(mouseEventFor(other, onE4, onE4, left));
                other.mouseDrag(mouseEventFor(other, onE4 + aLaneUp, onE4, left));
                expectEquals(live.take(), String("on 64 ch1 v100, off 64 ch1, on 65 ch1 v100"));
            }
            expectEquals(live.take(), String("off 65 ch1"));
            expectEquals(keyOf(e4), 64);
            notes.deselectAll();
            undo.clearUndoHistory();
        }

        beginTest("A note that is added, and the first selected note on the key an arrow took it to, are heard for a moment");
        {
            TestHelpers::LiveNotes live(*track);
            const String none;
            const auto afterAMoment = [&] {
                for (int i = 0; i < 100 && ! live.heard.joinIntoString(",").contains("off"); ++i)
                    MessageManager::getInstance()->runDispatchLoopUntil(NoteAudition::moment / 5);
                return live.take();
            };
            mouse.doubleClick(emptyLane);  // in G3's lane
            expectEquals((int) notes.getNotes().size(), 4);
            expectEquals(live.take(), "on 55 ch1 v" + String(NoteEdits::defaultVelocity), "the new note, and nothing for the clicks on the lane");
            expectEquals(afterAMoment(), String("off 55 ch1"), "it ends by itself: no button holds it");
            expect(undo.undo());
            TestHelpers::flushMessageQueue();
            mouse.doubleClick({290.0f, 200.0f});  // between the clips: no note is added
            expectEquals(live.take(), none);

            // The arrows: C4 is the first of the selected notes
            mouse.click(onC4);
            mouse.click(onE4, withCmd);
            live.take();
            expect(arrow(KeyPress::upKey));
            expectEquals(live.take(), String("on 61 ch1 v100"), "the first selected note on its new key");
            expect(arrow(KeyPress::upKey));
            expectEquals(live.take(), String("off 61 ch1, on 62 ch1 v100"), "the next press ends it and strikes the next key");
            expectEquals(afterAMoment(), String("off 62 ch1"), "and a moment after the last press it ends");
            expect(arrow(KeyPress::downKey, shiftKey));
            expectEquals(live.take(), String("on 50 ch1 v100"), "an octave down");
            expect(arrow(KeyPress::rightKey) && arrow(KeyPress::leftKey) && arrow(KeyPress::rightKey, shiftKey));
            expectEquals(live.take(), none, "a move in time strikes nothing, and leaves the note that is heard its moment");
            expectEquals(afterAMoment(), String("off 50 ch1"));
            expect(arrow(KeyPress::leftKey));
            expectEquals(live.take(), none, "nor does one when nothing is heard");
            expect(undoAll(7));
            zoom.setViewY(52.5);
            zoom.setRange({0_tp, 8_tp});

            // A key press that takes the notes nowhere is silent
            const auto top = put(*verse, 127, 5.0, 1.0);
            TestHelpers::flushMessageQueue();
            notes.selectOnly(top);
            expect(arrow(KeyPress::upKey) && arrow(KeyPress::upKey, shiftKey));
            expectEquals(live.take(), none, "on the highest key");
            verse->getSequence().removeNote(*verse->getSequence().getNoteFor(top), nullptr);
            TestHelpers::flushMessageQueue();
            zoom.setViewY(52.5);

            // With a button down the arrows do nothing, and the pressed note is heard on
            mouse.press(onE4);
            live.take();
            expect(arrow(KeyPress::upKey));
            expectEquals(live.take(), none);
            mouse.release(onE4, onE4);
            expectEquals(live.take(), String("off 64 ch1"));

            // A press within the moment holds the note: it ends with the press, and not before
            mouse.click(onC4);
            live.take();
            expect(arrow(KeyPress::upKey));
            mouse.press(onC4 + aLaneUp);
            expectEquals(live.take(), String("on 61 ch1 v100"), "the key that is heard already is not struck again");
            MessageManager::getInstance()->runDispatchLoopUntil(NoteAudition::moment * 2);
            expectEquals(live.take(), none, "held past its moment");
            mouse.release(onC4 + aLaneUp, onC4 + aLaneUp);
            expectEquals(live.take(), String("off 61 ch1"));
            expect(undoAll(1));

            // An editor that goes within the moment ends its note
            {
                NoteEditorComponent other(view, grid);
                other.setLeftColumnWidth(keysWidth);
                other.setSize(keysWidth + axisWidth, height);
                other.setClip(verse.get());
                other.getTrackNotes()->selectOnly(e4);
                expect(other.keyPressed(KeyPress(KeyPress::upKey)));
                expectEquals(live.take(), String("on 65 ch1 v100"));
            }
            expectEquals(live.take(), String("off 65 ch1"));
            expect(undoAll(1));
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
        }

        beginTest("Asked to, the editor lets any key be heard for a moment, in place of the note that is heard");
        {
            TestHelpers::LiveNotes live(*track);
            const auto afterAMoment = [&] {
                for (int i = 0; i < 100 && ! live.heard.joinIntoString(",").contains("off"); ++i)
                    MessageManager::getInstance()->runDispatchLoopUntil(NoteAudition::moment / 5);
                return live.take();
            };
            editor.soundForAMoment({.key = 72, .velocity = 31});
            expectEquals(live.take(), String("on 72 ch1 v31"), "on the open clip's track, at the velocity asked");
            editor.soundForAMoment({.key = 74, .velocity = 127});
            expectEquals(live.take(), String("off 72 ch1, on 74 ch1 v127"), "the next ends it");
            expectEquals(afterAMoment(), String("off 74 ch1"), "and a moment later it ends by itself");
            mouse.press(onE4);
            editor.soundForAMoment({.key = 76, .velocity = 90});
            expectEquals(live.take(), String("on 64 ch1 v100, off 64 ch1, on 76 ch1 v90"), "in place of a pressed note too");
            mouse.release(onE4, onE4);
            expectEquals(live.take(), String("off 76 ch1"), "which the press's end ends");
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
            expect(! undo.canUndo(), "nothing is written for it");
        }

        beginTest("A new note has the velocity the view keeps for one, which is 100 until another is set");
        {
            TestHelpers::LiveNotes live(*track);
            const auto wasAt = transport.getPosition();
            const auto addedVelocity = [&] { return selected().size() == 1 ? noteOf(notes, selected()[0]).velocity : -1; };
            expectEquals(NoteEdits::defaultVelocity, 100);
            expectEquals(view.clipEditorNewNoteVelocity, NoteEdits::defaultVelocity, "in a view made new");

            view.clipEditorNewNoteVelocity = 73;
            mouse.doubleClick(emptyLane);  // in G3's lane
            expectEquals(addedVelocity(), 73, "added with it");
            expectEquals(live.take(), String("on 55 ch1 v73"), "and heard with it");
            expect(undo.undo());
            TestHelpers::flushMessageQueue();

            // What no note can have is brought to what one can, as NoteEdits::addNote has it
            view.clipEditorNewNoteVelocity = 0;
            mouse.doubleClick(emptyLane);
            expectEquals(addedVelocity(), NoteEdits::lowestVelocity);
            expect(undo.undo());
            TestHelpers::flushMessageQueue();

            view.clipEditorNewNoteVelocity = NoteEdits::defaultVelocity;
            mouse.doubleClick(emptyLane);
            expectEquals(addedVelocity(), 100, "and 100 again");
            expect(undo.undo());
            mouse.click(onC4);  // ends the note that is heard for its moment
            transport.setPosition(wasAt);
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
        }

        beginTest("Delete's command finds the notes selected here, and with none selected the selected clip, as before");
        {
            mouse.click(onC4);
            mouse.click(onG4, withCmd);
            expect(! editor.keyPressed(KeyPress(KeyPress::deleteKey)) && ! editor.keyPressed(KeyPress(KeyPress::backspaceKey)),
                   "the keys are not the editor's: they go on to the command");
            selection.deleteSelected();  // what the command does
            expectEquals((int) notes.getNotes().size(), 1, "the selected notes of both clips");
            expect(noteOf(notes, e4).state.isValid());
            expectEquals(undo.getUndoDescription(), String("Delete Notes"));
            expect(undo.undo());
            expectEquals((int) notes.getNotes().size(), 3);
            expect(! undo.canUndo(), "one step");

            // A clip selected after the notes: the notes are not selected any more, and Delete is the clip's
            tracktion::MidiClip::Ptr spare = track->insertMIDIClip("Spare", {4_tp, 5_tp}, nullptr);
            TestHelpers::flushMessageQueue();
            mouse.click(onE4);
            selection.selectOnly(*spare);
            mouse.click(emptyLane);  // which clears notes, and leaves the clip
            selection.deleteSelected();
            expect(! spare->state.getParent().isValid(), "the clip is deleted");
            expectEquals((int) notes.getNotes().size(), 3, "and no note");
            spare = nullptr;
            TestHelpers::flushMessageQueue();
            transport.setPosition(1_tp);
            undo.clearUndoHistory();
        }

        beginTest("A press on a note of another clip makes that clip the open one, and the notes stay selected");
        {
            expect(ClipEditor::show(view, *verse));  // as the panel's owner has it
            mouse.click(onE4);
            expect(view.clipEditorClip.get() == verse->itemID, "a note of the open clip: as it was");
            mouse.click(onG4, withCmd);
            expect(view.clipEditorClip.get() == chorus->itemID, "Chorus's note: Chorus is the open clip");
            expect(selected() == Trees {e4, g4}, "the notes are selected still");
            expect(! selection.isSelected(chorus.get()) && selection.getNumObjectsSelected() == 1, "and no clip is");
            editor.setClip(chorus.get());  // what the panel does when it hears of it
            expect(selected() == Trees {e4, g4}, "shown as the open one, they still are");
            mouse.press(onE4);
            expect(view.clipEditorClip.get() == verse->itemID, "back to Verse by a press on its selected note");
            expect(selected() == Trees {e4, g4});
            mouse.release(onE4, onE4);
            editor.setClip(verse.get());

            mouse.click({430.0f, 200.0f});  // inside Chorus, beside its note
            expect(view.clipEditorClip.get() == verse->itemID, "a click beside the notes opens no clip");
            mouse.dragTo({370.0f, 30.0f}, {450.0f, 80.0f});
            expect(selected() == Trees {g4} && view.clipEditorClip.get() == verse->itemID, "nor does a rectangle over them");
            view.clipEditorClip = tracktion::EditItemID();
            transport.setPosition(1_tp);
            notes.deselectAll();
            expect(! undo.canUndo());
        }

        beginTest("Notes and clips that go under a selection or a press leave the editor working");
        {
            // The clip of a selected note deleted, as Delete deletes a clip
            mouse.click(onE4);
            mouse.click(onG4, withCmd);
            undo.beginNewTransaction();
            chorus->removeFromParent();
            TestHelpers::flushMessageQueue();
            expect(snapshotOf(editor).getPixelAt(397, 60) != primary, "it paints, without the clip's note");
            expect(! editor.hasNoteAt(onG4));
            mouse.click(onC4, withCmd);
            expect(selected() == Trees {c4}, "and notes are selected anew");
            expect(undo.undo());
            TestHelpers::flushMessageQueue();
            mouse.click(onG4, withCmd);
            expect(selected() == Trees {g4}, "the clip back, its note is a note to select");

            // A note made, selected, and its making undone
            undo.beginNewTransaction("Add Note");
            const auto added = verse->getSequence().addNote(62, at(4.0), beats(1.0), 100, 0, &undo)->state;  // D4: 160 to 185 px
            TestHelpers::flushMessageQueue();
            mouse.click({172.0f, 120.0f});
            expect(selected() == Trees {added});
            expect(undo.undo());
            TestHelpers::flushMessageQueue();
            expect(selected().empty() && ! editor.hasNoteAt({172.0f, 120.0f}));
            expect(snapshotOf(editor).getPixelAt(172, 120) != primary);
            selection.deleteSelected();
            expect(! undo.canUndo(), "Delete finds nothing to delete");
            mouse.click(onE4);
            expect(selected() == Trees {e4});

            // A selected note pressed, and gone before the button is let go
            mouse.click(onC4, withCmd);
            mouse.press(onE4);
            undo.beginNewTransaction();
            verse->getSequence().removeNote(*verse->getSequence().getNoteFor(e4), &undo);
            TestHelpers::flushMessageQueue();
            mouse.release(onE4, onE4);
            expect(selected() == Trees {c4}, "the click selects no note that is not there");
            expect(undo.undo());
            TestHelpers::flushMessageQueue();

            // The clip of a pressed note gone before the button is let go, and one under a rectangle
            mouse.press(onG4);
            undo.beginNewTransaction();
            chorus->removeFromParent();
            TestHelpers::flushMessageQueue();
            mouse.release(onG4, onG4);
            expect(selected().empty());
            expect(undo.undo());
            TestHelpers::flushMessageQueue();
            mouse.press({370.0f, 30.0f});
            mouse.drag({370.0f, 30.0f}, {450.0f, 80.0f});
            undo.beginNewTransaction();
            chorus->removeFromParent();
            TestHelpers::flushMessageQueue();
            expect(snapshotOf(editor).getPixelAt(397, 60) != primary);
            mouse.release({370.0f, 30.0f}, {450.0f, 80.0f});
            expect(selected().empty(), "its rectangle has no note left to select");
            expect(undo.undo());
            TestHelpers::flushMessageQueue();
            mouse.dragTo({370.0f, 30.0f}, {450.0f, 80.0f});
            expect(selected() == Trees {g4});
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
        }

        beginTest("A clip opened on another track shows that track's notes");
        {
            auto* second = edit->insertNewAudioTrack(tracktion::TrackInsertPoint::getEndOfTracks(*edit), nullptr).get();
            tracktion::MidiClip::Ptr bridge = second->insertMIDIClip("Bridge", {2_tp, 4_tp}, nullptr);
            put(*bridge, 62, 0.0, 2.0);  // D4 from 2 to 3 s: 160 to 210 px
            TestHelpers::flushMessageQueue();
            editor.setClip(bridge.get());
            const auto image = snapshotOf(editor);
            expect(image.getPixelAt(185, 120) == light, "Bridge's note");
            expect(image.getPixelAt(135, 96).getBrightness() < 0.5f, "none of the first track's");
            expectEquals((int) editor.getTrackNotes()->getNotes().size(), 1);
            editor.setClip(verse.get());
            expectEquals((int) editor.getTrackNotes()->getNotes().size(), 3);

            // The open clip's track deleted under the editor, before its panel hears of it
            editor.setClip(bridge.get());
            bridge = nullptr;
            edit->deleteTrack(second);
            TestHelpers::flushMessageQueue();
            expect(! snapshotOf(editor).getPixelAt(200, 100).isTransparent(), "it paints what is left");
            editor.setClip(nullptr);
            undo.clearUndoHistory();
        }

        beginTest("The notes it makes for another track's clip tell of their changes too");
        {
            int told = 0;
            editor.onNotesChange = [&told] { ++told; };
            editor.setClip(verse.get());
            TestHelpers::flushMessageQueue();
            told = 0;
            editor.getTrackNotes()->selectOnly(c4);
            TestHelpers::flushMessageQueue();
            expectGreaterThan(told, 0);
            editor.getTrackNotes()->deselectAll();
            TestHelpers::flushMessageQueue();
            editor.setClip(nullptr);
            editor.onNotesChange = nullptr;
        }

        runTempoAndOffsetTests(engine);
    }

    /** The editor's own way from the pointer's time to the beats it writes, where a beat is not as long all
        along the clip and the clip's beats are not the project's. */
    void runTempoAndOffsetTests(tracktion::Engine& engine) {
        beginTest("Across a tempo change, in a clip with an offset, a drag, a resize, a new note and an arrow key write the right beats");
        auto edit = tracktion::Edit::createSingleTrackEdit(engine);
        auto& tempos = edit->tempoSequence;
        tempos.getTempo(0)->setBpm(120.0);
        tempos.insertTempo(at(8.0), 60.0, 1.0f);  // from 4 s on a beat is a second, and half of one before
        expectWithinAbsoluteError(tempos.toTime(at(7.0)).inSeconds(), 3.5, 1.0e-9);
        expectWithinAbsoluteError(tempos.toTime(at(10.0)).inSeconds(), 6.0, 1.0e-9);
        auto* track = tracktion::getAudioTracks(*edit)[0];
        // From 1 to 8 s, the project's beats 2 to 12. Its content starts a beat before the clip does, at the
        // project's beat 1: a note's beat in the clip is its beat in the project less one
        tracktion::MidiClip::Ptr song = track->insertMIDIClip("Song", {1_tp, 8_tp}, nullptr);
        song->setOffset(song->getPosition().getStart() - tempos.toTime(at(1.0)));
        const auto last = put(*song, 60, 6.0, 1.0);  // C4 on the last beat before the change: 3.5 to 4 s, 235 to 260 px
        const auto over = put(*song, 64, 5.0, 3.0);  // E4 over the change: beats 6 to 9, 3 to 5 s, 210 to 310 px
        tracktion::SelectionManager selection(engine);
        TestHelpers::flushMessageQueue();
        auto& undo = edit->getUndoManager();
        undo.clearUndoHistory();

        EditViewState view(*edit, selection);
        ZoomViewState zoom {*edit, view.getClipEditorZoomState()};
        zoom.setViewWidthPx(axisWidth);
        zoom.setRange({0_tp, 8_tp});
        TimelineGrid grid(view, zoom);
        NoteEditorComponent editor(view, grid);
        editor.setLeftColumnWidth(keysWidth);
        editor.setSize(keysWidth + axisWidth, height);
        editor.setClip(song.get());
        TestHelpers::flushMessageQueue();
        auto* notes = editor.getTrackNotes();
        expect(notes != nullptr);
        if (notes == nullptr)
            return;

        const auto rowOf = [&](const ValueTree& state) {
            for (const auto& note : notes->getNotes())
                if (note.state == state)
                    return note;
            return TrackNotes::Note {};
        };
        const auto startOf = [&](const ValueTree& note) { return rowOf(note).beats.getStart().inBeats(); };
        const auto lengthOf = [&](const ValueTree& note) { return rowOf(note).beats.getLength().inBeats(); };
        const auto startInClip = [&](const ValueTree& state) {
            const auto* note = song->getSequence().getNoteFor(state);
            return note != nullptr ? note->getStartBeat().inBeats() : -1.0;
        };
        const auto middleOf = [&](const ValueTree& note) { return editor.getNoteBounds(rowOf(note)).getCentre(); };
        const auto endOf = [&](const ValueTree& note) {
            const auto bounds = editor.getNoteBounds(rowOf(note));
            return Point<float>(bounds.getRight() - 3.0f, bounds.getCentreY());
        };
        const ModifierKeys left {ModifierKeys::leftButtonModifier};
        const Mouse mouse {editor};
        const auto arrow = [&](int keyCode) { return editor.keyPressed(KeyPress(keyCode)); };
        const auto isStep = [&](double atSeconds, double from, double to) {
            const auto step = grid.getVisibleGridStepAt(tracktion::TimePosition::fromSeconds(atSeconds));
            return std::abs(step.getStart().inSeconds() - from) < 1.0e-6 && std::abs(step.getEnd().inSeconds() - to) < 1.0e-6;
        };
        expect(isStep(3.6, 3.5, 4.0) && isStep(4.7, 4.0, 5.0), "the grid's lines are a beat apart on both sides of the change");
        expectWithinAbsoluteError(startOf(last), 7.0, 1.0e-9, "the project's beat of the clip's beat 6");
        expectWithinAbsoluteError(editor.getNoteBounds(rowOf(last)).getX(), 235.0f, 0.01f);
        expectWithinAbsoluteError(editor.getNoteBounds(rowOf(over)).getRight(), 310.0f, 0.01f);

        // A drag over the change: 60 px are 1.2 s, from 3.5 to 4.7 s, and the nearest line is at 5 s, beat 9.
        // Two beats on, though 1.2 s are 2.4 beats before the change and 1.2 after it
        mouse.dragBy(middleOf(last), {60.0f, 0.0f});
        expectWithinAbsoluteError(startOf(last), 9.0, 1.0e-9, "moved to the line the pointer took it to");
        expectWithinAbsoluteError(startInClip(last), 8.0, 1.0e-9, "which is the clip's beat 8");
        expectWithinAbsoluteError(lengthOf(last), 1.0, 1.0e-9, "a beat long still, a second now");
        expectWithinAbsoluteError(startOf(over), 6.0, 1.0e-9);
        expectEquals(undo.getUndoDescription(), String("Move Notes"));
        expect(undo.undo() && ! undo.canUndo());

        // Its end, at the change, dragged as far: to the line at 5 s, a beat on
        mouse.dragBy(endOf(last), {60.0f, 0.0f});
        expectWithinAbsoluteError(lengthOf(last), 2.0, 1.0e-9, "a beat longer: half a second and a second");
        expectWithinAbsoluteError(startOf(last), 7.0, 1.0e-9);
        expectEquals(undo.getUndoDescription(), String("Resize Notes"));
        expect(undo.undo() && ! undo.canUndo());
        // The shortest a note gets is the grid's step where it starts, in beats. E4 from 3 s, its end taken
        // from 5 s back to 2 s, is left a beat of half a second; a note from 5 s, a beat of a second
        mouse.dragBy(endOf(over), {-150.0f, 0.0f});
        expectWithinAbsoluteError(lengthOf(over), 1.0, 1.0e-9, "a beat, from over the change");
        expectWithinAbsoluteError(startOf(over), 6.0, 1.0e-9);
        expect(undo.undo() && ! undo.canUndo());
        const auto late = put(*song, 67, 8.0, 2.0);  // G4, beats 9 to 11: 5 to 7 s
        TestHelpers::flushMessageQueue();
        mouse.dragBy(endOf(late), {-150.0f, 0.0f});
        expectWithinAbsoluteError(lengthOf(late), 1.0, 1.0e-9, "a beat after the change too, where the step is a second");
        expectWithinAbsoluteError(startOf(late), 9.0, 1.0e-9);
        expect(undo.undo() && ! undo.canUndo());
        notes->deselectAll();
        song->getSequence().removeNote(*song->getSequence().getNoteFor(late), nullptr);
        TestHelpers::flushMessageQueue();
        undo.clearUndoHistory();

        // A new note is the grid's step long where it is added: a beat on both sides, in the clip's beats
        const float lane = middleOf(over).y + 3.0f * MidiPitchAxis::defaultKeyHeight;  // C#4's
        mouse.doubleClick({60.0f + 265.0f, lane});  // 5.3 s, in the beat from 5 to 6 s
        expectEquals((int) notes->getNotes().size(), 3);
        expectEquals((int) notes->getSelectedNotes().size(), 1);
        if (notes->getSelectedNotes().size() == 1) {
            const auto added = notes->getSelectedNotes()[0];
            expectEquals(rowOf(added).key, 61);
            expectWithinAbsoluteError(startOf(added), 9.0, 1.0e-9, "after the change, from the line at 5 s");
            expectWithinAbsoluteError(lengthOf(added), 1.0, 1.0e-9, "a beat, which is a second there");
            expectWithinAbsoluteError(startInClip(added), 8.0, 1.0e-9);
        }
        expect(undo.undo() && ! undo.canUndo());
        mouse.doubleClick({60.0f + 130.0f, lane});  // 2.6 s, in the beat from 2.5 to 3 s
        expectEquals((int) notes->getSelectedNotes().size(), 1);
        if (notes->getSelectedNotes().size() == 1) {
            const auto added = notes->getSelectedNotes()[0];
            expectWithinAbsoluteError(startOf(added), 5.0, 1.0e-9, "before it, from the line at 2.5 s");
            expectWithinAbsoluteError(lengthOf(added), 1.0, 1.0e-9, "a beat of half a second");
            expectWithinAbsoluteError(startInClip(added), 4.0, 1.0e-9);
        }
        expect(undo.undo() && ! undo.canUndo());

        // Right and Left go a step of the grid from where the note starts: half a second up to the change, a
        // second from it, and a beat each
        const auto onLast = middleOf(last);
        editor.mouseDown(mouseEventFor(editor, onLast, onLast, left));
        editor.mouseUp(mouseEventFor(editor, onLast, onLast, left));
        expect(notes->getSelectedNotes() == std::vector<ValueTree> {last});
        expect(arrow(KeyPress::rightKey));
        expectWithinAbsoluteError(startOf(last), 8.0, 1.0e-9, "to the change");
        expect(arrow(KeyPress::rightKey));
        expectWithinAbsoluteError(startOf(last), 9.0, 1.0e-9, "a second on, a beat");
        expectWithinAbsoluteError(lengthOf(last), 1.0, 1.0e-9);
        expect(arrow(KeyPress::leftKey));
        expectWithinAbsoluteError(startOf(last), 8.0, 1.0e-9, "and back");
        expect(arrow(KeyPress::leftKey));
        expectWithinAbsoluteError(startOf(last), 7.0, 1.0e-9, "over the change, half a second");
        expectWithinAbsoluteError(startInClip(last), 6.0, 1.0e-9);
        for (int step = 0; step < 4; ++step)
            expect(undo.undo(), "each press is a step");
        expect(! undo.canUndo());
        editor.setClip(nullptr);
    }
};

static NoteEditorComponentTests noteEditorComponentTests;

}  // namespace MoTool::Tests
