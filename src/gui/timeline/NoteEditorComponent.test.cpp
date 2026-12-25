#include <JuceHeader.h>

#include "ComponentTestHelpers.h"
#include "NoteEditorComponent.h"
#include "../common/LookAndFeel.h"
#include "../../models/EditUtilities.h"
#include "../../models/PsgClip.h"
#include "../../util/TestHelpers.h"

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

    static Image snapshotOf(Component& c) { return c.createComponentSnapshot(c.getLocalBounds(), true, 1.0f); }

    /** Whether two images differ anywhere in `area`. */
    static bool differIn(const Image& a, const Image& b, Rectangle<int> area) {
        for (int y = area.getY(); y < area.getBottom(); ++y)
            for (int x = area.getX(); x < area.getRight(); ++x)
                if (a.getPixelAt(x, y) != b.getPixelAt(x, y))
                    return true;
        return false;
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
            editor.setKeysWidth(keysWidth);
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
            editor.setKeysWidth(keysWidth);
            editor.setClip(verse.get());
            expect(! zoom.hasViewY(), "not before there is a height to centre them in");
            editor.setSize(keysWidth + axisWidth, height);
            expect(zoom.hasViewY(), "the edit has a pitch scroll from now on");
            const auto axis = editor.getPitchAxis();
            expectEquals(axis.getViewHeight(), height);
            expectEquals(zoom.getViewY(), 52.5, "C4 to E4, five lanes of twenty: seven and a half under them");
            expectEquals(axis.getBottomKey(), 52.5);
            expectEquals(axis.yOfKey(64), 90.0f, "as far from the top");
            expectEquals(static_cast<float>(height) - (axis.yOfKey(60) + MidiPitchAxis::keyHeight), 90.0f,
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
        editor.setKeysWidth(keysWidth);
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
            expect(inVerse != inGap && inChorus != inGap, "a band over each clip");
            expect(inVerse != inChorus, "the open clip's is the lit one");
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
            expect(withTune.getPixelAt(282, 200) != inGap && withNotes.getPixelAt(282, 200) != inGap,
                   "the extent of either is marked");
            expect(lightest(withTune, nameRows) > lightest(withTune, otherRows) + 0.2f, "the PSG clip has its name");
            expect(lightest(withNotes, nameRows) < lightest(withNotes, otherRows) + 0.1f, "the MIDI clip has none");
            expect(! differIn(withTune, withNotes, Rectangle<int>(0, 0, 260, height)), "nothing else differs");
            tune->removeFromParent();
            tune = nullptr;
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
        }

        beginTest("The keys stand in the left column, as wide as it is set, a lane's height each");
        {
            const auto image = snapshotOf(editor);
            // The lanes of C4 (138 to 150) and C#4 above it: a white key, and a black one over the column's left
            expect(image.getPixelAt(4, 144).getBrightness() > 0.75f, "C4 is a white key");
            expect(image.getPixelAt(4, 132).getBrightness() < 0.35f, "C#4 a black one");
            expect(image.getPixelAt(4, 96).getBrightness() > 0.75f, "E4 a white one, beside its note's lane");
            expect(image.getPixelAt(keysWidth - 1, 120).getBrightness() > 0.75f, "D4's reaches the column's edge");
            expect(image.getPixelAt(keysWidth + 2, 120).getBrightness() < 0.5f, "and the lanes start there");

            editor.setKeysWidth(100);
            expectEquals(editor.getNoteBounds(noteOf(notes, c4)).getX(), 100.0f, "a wider column moves the notes");
            expect(snapshotOf(editor).getPixelAt(99, 120).getBrightness() > 0.75f);
            editor.setKeysWidth(keysWidth);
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
            expectEquals(editor.getPitchAxis().yOfKey(0), static_cast<float>(height - MidiPitchAxis::keyHeight));
            expect(! undo.canUndo(), "scrolling the keys is no edit to undo");
            TestHelpers::flushMessageQueue();
            expect(! edit->hasChangedSinceSaved(), "nor a change to save by itself");

            beginTest("With the lowest key's lane in view it paints, and so does a view taller than all the keys");
            auto image = snapshotOf(editor);
            expect(image.getPixelAt(4, height - 6).getBrightness() > 0.75f, "the lowest key, a C, at the bottom");
            expect(! image.getPixelAt(200, height - 6).isTransparent());
            holder.setSize(keysWidth + axisWidth, 1600);
            editor.setBounds(holder.getLocalBounds());
            image = snapshotOf(editor);
            const int top = 1600 - MidiPitchAxis::numKeys * MidiPitchAxis::keyHeight;  // of the highest key's lane
            expectEquals(editor.getPitchAxis().yOfKey(127), static_cast<float>(top));
            expect(image.getPixelAt(4, top + 6).getBrightness() > 0.75f, "the highest key, a G");
            expect(image.getPixelAt(4, top - 6).getBrightness() < 0.5f, "above it no key");
            expect(image.getPixelAt(4, top - 6) == image.getPixelAt(200, top - 6)
                       && image.getPixelAt(4, 6) == image.getPixelAt(259, 6),
                   "nor a lane, a grid line or a clip's edge: the background");
            expect(image.getPixelAt(4, 1594).getBrightness() > 0.75f, "the lowest at the bottom still");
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
            const Rectangle<int> first(262, 180, 46, 40), second(312, 180, 46, 40);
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
    }
};

static NoteEditorComponentTests noteEditorComponentTests;

}  // namespace MoTool::Tests
