#include <JuceHeader.h>

#include "ComponentTestHelpers.h"
#include "NoteEditorComponent.h"
#include "VelocityLaneComponent.h"
#include "../common/LookAndFeel.h"
#include "../../models/EditUtilities.h"
#include "../../util/TestHelpers.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

namespace MoTool::Tests {

using namespace tracktion::literals;

//==============================================================================
/** The velocity lane under a note editor, stacked as the clip editor's panel stacks them: the editor 240 px
    tall over the lane, both with a left column of 60 px and a time axis 400 px wide that shows the project's
    first eight seconds, 50 px a second. The lane draws the editor's own notes, and is told of their changes
    by the editor, as the panel has it. The project plays 120 beats a minute, two a second.

    The track has the MIDI clips Verse, over the first four seconds, and Chorus, from 6 to 8 s. Verse has C4
    at 0 s with velocity 127, E4 at 1 s with 64 and G4 at 2 s with 1; Chorus has A4 at 6.5 s with 100. */
class VelocityLaneTests : public juce::UnitTest
{
public:
    VelocityLaneTests() : UnitTest("VelocityLane", "MoTool") {}

    static constexpr int labelWidth = 60, axisWidth = 400, editorHeight = 240;
    static constexpr int laneHeight = VelocityLaneComponent::height;

    static tracktion::BeatPosition at(double beat) { return tracktion::BeatPosition::fromBeats(beat); }
    static tracktion::BeatDuration beats(double count) { return tracktion::BeatDuration::fromBeats(count); }

    static ValueTree put(tracktion::MidiClip& clip, int key, double start, double length, int velocity) {
        return clip.getSequence().addNote(key, at(start), beats(length), velocity, 0, nullptr)->state;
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

    /** How many pixels of `area` have exactly `colour`. */
    static int countOf(const Image& image, Rectangle<int> area, Colour colour) {
        int count = 0;
        for (int y = area.getY(); y < area.getBottom(); ++y)
            for (int x = area.getX(); x < area.getRight(); ++x)
                count += image.getPixelAt(x, y) == colour ? 1 : 0;
        return count;
    }

    void runTest() override {
        auto& engine = *tracktion::Engine::getEngines()[0];
        auto edit = tracktion::Edit::createSingleTrackEdit(engine);
        auto* track = tracktion::getAudioTracks(*edit)[0];
        tracktion::MidiClip::Ptr verse = track->insertMIDIClip("Verse", {0_tp, 4_tp}, nullptr);
        tracktion::MidiClip::Ptr chorus = track->insertMIDIClip("Chorus", {6_tp, 8_tp}, nullptr);
        const auto c4 = put(*verse, 60, 0.0, 1.0, 127);
        const auto e4 = put(*verse, 64, 2.0, 2.0, 64);
        const auto g4 = put(*verse, 67, 4.0, 1.0, 1);
        const auto a4 = put(*chorus, 69, 1.0, 1.0, 100);
        tracktion::SelectionManager selection(engine);
        TestHelpers::flushMessageQueue();
        auto& undo = edit->getUndoManager();
        undo.clearUndoHistory();

        EditViewState view(*edit, selection);
        const auto light = Colors::Theme::light, primary = Colors::Theme::primary;
        const auto background = Colors::Theme::background;
        constexpr int headWidth = VelocityLaneComponent::headWidth, headHeight = VelocityLaneComponent::headHeight;
        constexpr int stemWidth = VelocityLaneComponent::stemWidth, valueHeight = VelocityLaneComponent::valueHeight;
        const Rectangle<int> labelColumn(0, 0, labelWidth, laneHeight), barsRoom(labelWidth, 0, axisWidth, laneHeight);

        beginTest("Without notes the lane names itself in its left column, and has no bar");
        Image unnamed, withoutBars;
        {
            ZoomViewState zoom {*edit, ValueTree(IDs::ZOOMVIEWSTATE)};
            zoom.setViewWidthPx(axisWidth);
            zoom.setRange({0_tp, 8_tp});
            TimelineGrid grid(view, zoom);
            VelocityLaneComponent lane(view, grid);
            lane.setSize(labelWidth + axisWidth, laneHeight);
            expect(lane.getLabelArea().isEmpty() && lane.getBarsArea() == lane.getLocalBounds(),
                   "no left column until its width is set");
            unnamed = snapshotOf(lane);
            lane.setLabelWidth(labelWidth);
            expect(lane.getLabelArea() == labelColumn && lane.getBarsArea() == barsRoom);
            withoutBars = snapshotOf(lane);
            expect(differIn(unnamed, withoutBars, labelColumn), "the left column is drawn");
            const auto column = Colors::Theme::backgroundAlt;
            expect(withoutBars.getPixelAt(2, laneHeight / 2) == column && withoutBars.getPixelAt(labelWidth - 1, 3) == column,
                   "in the colour of the header's left part, to its right edge");
            expect(countOf(withoutBars, labelColumn.withTrimmedTop(1), column) < labelWidth * (laneHeight - 1),
                   "with its name in it");
            expectEquals(countOf(withoutBars, barsRoom, light) + countOf(withoutBars, barsRoom, primary), 0, "and no bar");
            expect(withoutBars.getPixelAt(labelWidth + 3, laneHeight / 2) == background, "the bars' room has its background");
            expect(withoutBars.getPixelAt(labelWidth + 3, 0) != background && withoutBars.getPixelAt(3, 0) != column,
                   "under a line that parts the lane from the notes over it");
        }

        // The lane the rest is about, under its editor in what stands for their panel
        ValueTree zoomState(IDs::ZOOMVIEWSTATE);
        ZoomViewState zoom {*edit, zoomState};
        zoom.setViewWidthPx(axisWidth);
        zoom.setRange({0_tp, 8_tp});
        TimelineGrid grid(view, zoom);
        Component holder;
        NoteEditorComponent editor(view, grid);
        VelocityLaneComponent lane(view, grid);
        holder.addAndMakeVisible(editor);
        holder.addAndMakeVisible(lane);
        holder.setSize(labelWidth + axisWidth, editorHeight + laneHeight);
        editor.setLeftColumnWidth(labelWidth);
        editor.setBounds(0, 0, labelWidth + axisWidth, editorHeight);
        lane.setLabelWidth(labelWidth);
        lane.setBounds(0, editorHeight, labelWidth + axisWidth, laneHeight);
        editor.setClip(verse.get());
        editor.onNotesChange = [&lane] { lane.repaint(); };
        lane.setNotes(editor.getTrackNotes(), verse.get());
        TestHelpers::flushMessageQueue();
        auto& notes = *editor.getTrackNotes();
        const auto noteOf = [&](const ValueTree& state) {
            for (const auto& note : editor.getTrackNotes()->getNotes())
                if (note.state == state)
                    return note;
            return TrackNotes::Note {};
        };
        const auto barOf = [&](const ValueTree& state) { return lane.getBarBounds(noteOf(state)); };
        /** The first pixel column of the editor that the note is pressed on: the left edge it is drawn with. */
        const auto leftEdgeOf = [&](const ValueTree& state) {
            const float y = editor.getNoteBounds(noteOf(state)).getCentreY();
            for (int x = 0; x < editor.getWidth(); ++x)
                if (editor.hasNoteAt({static_cast<float>(x) + 0.5f, y}))
                    return x;
            return -1;
        };

        beginTest("A bar stands on the lane's bottom edge, and its top is as high as its note's velocity");
        {
            const float bottom = static_cast<float>(laneHeight);
            expectEquals(lane.getBarTop(127), bottom - static_cast<float>(headHeight + valueHeight),
                         "127 lifts the head by all of the value's height");
            expectEquals(lane.getBarTop(0), bottom - static_cast<float>(headHeight), "and the head of 0 lies on the bottom edge");
            expectEquals(lane.getBarTop(127), static_cast<float>(VelocityLaneComponent::topMargin));
            expectEquals(lane.getBarTop(127), 5.0f, "five pixels under the lane's top edge: a line and four free");
            expectEquals(lane.getBarTop(64), 29.0f, "64 of 127 of 48 px is 24.2: 24 over the head of 0");
            expectEquals(lane.getBarTop(1), 53.0f, "1 is less than a pixel over 0, and its head shows whole");
            expectEquals(lane.getBarTop(97), 16.0f, "97 of 127 of 48 px is 36.7: to the nearest pixel, 37 over the head of 0");
            for (int velocity = 1; velocity <= 127; ++velocity)
                expect(lane.getBarTop(velocity) <= lane.getBarTop(velocity - 1)
                           && lane.getBarTop(velocity) >= lane.getBarTop(velocity - 1) - 1.0f,
                       "a higher velocity is never lower, and no pixel is skipped: " + String(velocity));

            expect(barOf(c4) == Rectangle<float>(60.0f, 5.0f, static_cast<float>(headWidth), 51.0f), barOf(c4).toString());
            expect(barOf(e4) == Rectangle<float>(110.0f, 29.0f, static_cast<float>(headWidth), 27.0f), barOf(e4).toString());
            expect(barOf(g4) == Rectangle<float>(160.0f, 53.0f, static_cast<float>(headWidth), 3.0f), barOf(g4).toString());

            const auto image = snapshotOf(lane);
            const auto isBar = [&](int x, int y) { return image.getPixelAt(x, y) == light; };
            // C4, velocity 127: the head from y 5, three rows of five pixels, and the stem down to the bottom edge
            expect(isBar(60, 5) && isBar(64, 5) && isBar(60, 7) && isBar(64, 7), "the head of 127, from its top");
            expect(! isBar(60, 4) && ! isBar(62, 4), "nothing over it");
            expect(! isBar(59, 6) && ! isBar(65, 6), "five pixels wide, from the pixel the note starts on");
            expect(isBar(60, 8) && isBar(60, 30) && isBar(60, laneHeight - 1), "the stem under it, to the bottom edge");
            expect(isBar(60 + stemWidth - 1, 8) && isBar(60 + stemWidth - 1, laneHeight - 1), "as wide as a stem is");
            expect(! isBar(60 + stemWidth, 8) && ! isBar(60 + stemWidth, 30) && ! isBar(60 + stemWidth, laneHeight - 1)
                       && ! isBar(59, 30),
                   "and no wider: narrower than the head");
            expect(stemWidth < headWidth && stemWidth > 1, "wider than a line of the grid, too");
            // E4, velocity 64
            expect(isBar(110, 29) && isBar(114, 31) && ! isBar(110, 28) && ! isBar(112, 28), "the head of 64");
            expect(isBar(110, 32) && isBar(110, laneHeight - 1) && ! isBar(110 + stemWidth, 32), "and its stem");
            // G4, velocity 1: its head alone, on the bottom edge
            expect(isBar(160, 53) && isBar(164, 55) && ! isBar(160, 52) && ! isBar(165, 54), "the head of 1 shows");
        }

        beginTest("A bar begins on the pixel its note is drawn from, at any zoom and scroll");
        {
            // Notes that start between two pixels, past the middle: on by a beat's hundredths
            const auto off1 = put(*verse, 72, 5.03, 0.5, 90);  // 2.515 s: 125.75 px
            const auto off2 = put(*verse, 74, 6.27, 0.5, 90);  // 3.135 s: 156.75 px
            TestHelpers::flushMessageQueue();
            zoom.setViewY(60.0);  // C4 to B5 in the editor's view
            int checked = 0;
            const auto check = [&](const String& where) {
                for (const auto& state : {c4, e4, g4, off1, off2}) {
                    const int edge = leftEdgeOf(state);
                    if (edge < 0 || std::round(zoom.timeToX(noteOf(state).time.getStart())) < 0.0f)
                        continue;  // out of the view, or it starts before it: see the test of that
                    ++checked;
                    expectEquals(barOf(state).getX(), static_cast<float>(edge), where + ": under the note's left edge");
                    expect(snapshotOf(lane).getPixelAt(edge, laneHeight - 1) == light
                               && snapshotOf(lane).getPixelAt(edge - 1, laneHeight - 1) != light,
                           where + ": drawn there");
                }
            };
            const auto fraction = [&](const ValueTree& state) {
                const float x = zoom.timeToX(noteOf(state).time.getStart());
                return x - std::floor(x);
            };
            expect(fraction(off1) > 0.5f && fraction(off2) > 0.5f, "they start past the middle of a pixel");
            expectEquals(barOf(off1).getX(), static_cast<float>(labelWidth + 126), "on the nearest pixel, as the note is");
            check("fitted");

            zoom.setRange({tracktion::TimePosition::fromSeconds(1.9), tracktion::TimePosition::fromSeconds(3.5)});
            expect(leftEdgeOf(off1) >= labelWidth && leftEdgeOf(off2) >= labelWidth && leftEdgeOf(g4) >= labelWidth);
            expectEquals(barOf(g4).getX(), static_cast<float>(labelWidth + 25), "zoomed in: 250 px a second, 0.1 s on");
            check("zoomed in");

            zoom.setRange({tracktion::TimePosition::fromSeconds(0.013), tracktion::TimePosition::fromSeconds(11.3)});
            check("zoomed out and scrolled");
            zoom.scrollBy(7.3);
            check("scrolled by a part of a pixel");
            expectEquals(checked, 5 + 3 + 5 + 4, "all five but zoomed in, where two start before the view, and scrolled, where C4 does");

            zoom.setRange({0_tp, 8_tp});
            for (const auto& state : {off1, off2})
                verse->getSequence().removeNote(*verse->getSequence().getNoteFor(state), nullptr);
            zoom.setViewY(52.5);
            TestHelpers::flushMessageQueue();
        }

        beginTest("A note that starts before the view has no bar, and nothing is drawn in the left column");
        {
            // E4 runs from 1 to 2 s: from 1.5 s it still shows in the editor, and its start does not
            zoom.setRange({tracktion::TimePosition::fromSeconds(1.5), tracktion::TimePosition::fromSeconds(9.5)});
            expect(editor.hasNoteAt({static_cast<float>(labelWidth) + 5.5f, editor.getNoteBounds(noteOf(e4)).getCentreY()}),
                   "the editor shows the rest of the note");
            expectEquals(barOf(e4).getX(), static_cast<float>(labelWidth - 25), "its bar would be over the left column");
            const auto image = snapshotOf(lane);
            expect(! differIn(image, withoutBars, labelColumn), "which is as it is without a note");
            expectEquals(countOf(image, labelColumn, light), 0);
            // G4 starts 25 px in, and C4 three seconds before the view
            expect(image.getPixelAt(labelWidth + 25, laneHeight - 1) == light, "a note that starts in the view has its bar");

            // A head that reaches over the axis's left edge is cut there
            zoom.setRange({tracktion::TimePosition::fromSeconds(1.04), tracktion::TimePosition::fromSeconds(9.04)});
            expectEquals(barOf(e4).getX(), static_cast<float>(labelWidth - 2));
            const auto cut = snapshotOf(lane);
            expect(! differIn(cut, withoutBars, labelColumn), "the left column stays");
            expect(cut.getPixelAt(labelWidth, 29) == light && cut.getPixelAt(labelWidth + 2, 31) == light
                       && cut.getPixelAt(labelWidth + 3, 30) != light,
                   "and what is left of the head shows");
            zoom.setRange({0_tp, 8_tp});
        }

        beginTest("The notes of every MIDI clip of the track have bars: the open clip's lit, the others' dimmer");
        {
            const int onA4 = labelWidth + 325;  // 6.5 s
            const int top = roundToInt(lane.getBarTop(100));
            const auto isDim = [&](const Image& image, int x, int y) {
                const float bar = image.getPixelAt(x, y).getBrightness();
                return bar > background.getBrightness() + 0.1f && bar < light.getBrightness() - 0.1f;
            };
            expectEquals(barOf(a4).getX(), static_cast<float>(onA4));
            const auto image = snapshotOf(lane);
            expect(image.getPixelAt(labelWidth, laneHeight - 1) == light, "Verse's C4 is lit");
            expect(isDim(image, onA4, laneHeight - 1) && isDim(image, onA4 + 2, top + 1),
                   "Chorus's A4 has its bar, dimmer: " + image.getPixelAt(onA4, laneHeight - 1).toString());
            expect(image.getPixelAt(onA4, top + headHeight - 1) == image.getPixelAt(onA4, top + headHeight),
                   "as dim where the stem meets the head");

            lane.setNotes(&notes, chorus.get());
            const auto other = snapshotOf(lane);
            expect(other.getPixelAt(onA4, laneHeight - 1) == light, "Chorus the open clip, its bar is the lit one");
            expect(isDim(other, labelWidth, laneHeight - 1), "and Verse's are dim");
            lane.setNotes(&notes, verse.get());
        }

        beginTest("A selected note's bar has the selected note's colour, and is drawn over the others");
        {
            // A chord at 3 s, 150 px in: B4 with velocity 40, its head from y 38, and D5 with 90, from y 19
            const auto quiet = put(*verse, 71, 6.0, 1.0, 40);
            const auto loud = put(*verse, 74, 6.0, 1.0, 90);
            TestHelpers::flushMessageQueue();
            const int x = labelWidth + 150;
            expect(barOf(quiet) == Rectangle<float>(static_cast<float>(x), 38.0f, static_cast<float>(headWidth), 18.0f),
                   barOf(quiet).toString());
            expectEquals(barOf(loud).getY(), 19.0f);
            auto image = snapshotOf(lane);
            expect(image.getPixelAt(x, 19) == light && image.getPixelAt(x + 4, 39) == light, "both heads, neither selected");

            notes.selectOnly(quiet);
            image = snapshotOf(lane);
            expect(image.getPixelAt(x + 4, 39) == primary && image.getPixelAt(x, 38) == primary, "the selected note's head");
            expect(image.getPixelAt(x, 45) == primary && image.getPixelAt(x, laneHeight - 1) == primary,
                   "and its stem, over the stem of the taller bar");
            expect(image.getPixelAt(x, 19) == light && image.getPixelAt(x, 30) == light, "which shows over it");
            expect(image.getPixelAt(labelWidth, 5) == light, "the others keep their colour");

            notes.selectOnly(loud);
            image = snapshotOf(lane);
            expect(image.getPixelAt(x, 19) == primary && image.getPixelAt(x, 30) == primary
                       && image.getPixelAt(x, 39) == primary && image.getPixelAt(x, laneHeight - 1) == primary,
                   "the taller bar selected: all of it");
            expect(image.getPixelAt(x + stemWidth, 39) == light && image.getPixelAt(x + 4, 39) == light,
                   "beside it the head of the other shows");

            notes.toggle(a4);
            image = snapshotOf(lane);
            const auto dimSelected = image.getPixelAt(labelWidth + 325, laneHeight - 1);
            expect(dimSelected != primary && dimSelected.getSaturation() > 0.3f,
                   "a selected note of another clip, in that colour and dim: " + dimSelected.toString());

            notes.deselectAll();
            for (const auto& state : {quiet, loud})
                verse->getSequence().removeNote(*verse->getSequence().getNoteFor(state), nullptr);
            TestHelpers::flushMessageQueue();
            expect(snapshotOf(lane).getPixelAt(x, laneHeight - 1) != light, "no note, no bar");
        }

        beginTest("The bars stand over the grid's lines, which are the editor's");
        {
            // Over the head of the highest bar the lane has the grid alone
            const int freeRow = 2;
            const auto image = snapshotOf(lane);
            const auto ticks = grid.getTicks();
            int lines = 0;
            std::vector<bool> hasTick(static_cast<size_t>(axisWidth), false);
            for (const auto& tick : ticks)
                if (tick.x >= 0 && tick.x < axisWidth)
                    hasTick[static_cast<size_t>(tick.x)] = true;
            for (int x = 0; x < axisWidth; ++x) {
                const bool drawn = image.getPixelAt(labelWidth + x, freeRow) != background;
                expect(drawn == hasTick[static_cast<size_t>(x)], "a line where the grid has one, and nowhere else: " + String(x));
                lines += drawn ? 1 : 0;
            }
            expectGreaterThan(lines, 8, "the view has lines");
            expect(image.getPixelAt(labelWidth + 100, freeRow) != background && hasTick[100], "as at 2 s, a bar's line");
        }

        beginTest("It is drawn again when a note, the selection, the open clip, the zoom or the grid changes");
        {
            // Buffered: what the lane painted last is shown until it asks to be painted again
            lane.setBufferedToImage(true);
            const auto shown = [&] {
                return holder.createComponentSnapshot(lane.getBounds(), false, 1.0f);
            };
            const int onE4 = labelWidth + 50;
            expect(shown().getPixelAt(onE4, 29) == light && shown().getPixelAt(onE4, 28) != light);

            auto* note = verse->getSequence().getNoteFor(e4);
            note->setVelocity(127, nullptr);
            TestHelpers::flushMessageQueue();
            expect(shown().getPixelAt(onE4, 5) == light, "a note's velocity: its bar is taller");
            note->setVelocity(64, nullptr);
            TestHelpers::flushMessageQueue();
            expect(shown().getPixelAt(onE4, 5) != light && shown().getPixelAt(onE4, 29) == light, "and back");

            note->setStartAndLength(at(3.0), beats(2.0), nullptr);  // from 1.5 s: 75 px in
            TestHelpers::flushMessageQueue();
            expect(shown().getPixelAt(labelWidth + 75, 29) == light && shown().getPixelAt(onE4, 29) != light,
                   "a note's start: its bar goes with it");
            note->setStartAndLength(at(2.0), beats(2.0), nullptr);
            TestHelpers::flushMessageQueue();
            expect(shown().getPixelAt(onE4, 29) == light);

            notes.selectOnly(e4);
            TestHelpers::flushMessageQueue();
            expect(shown().getPixelAt(onE4, 29) == primary, "a note selected");
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
            expect(shown().getPixelAt(onE4, 29) == light, "and not");

            lane.setNotes(&notes, chorus.get());
            expect(shown().getPixelAt(onE4, 29) != light, "another clip the open one: this bar is dim");
            lane.setNotes(&notes, verse.get());
            expect(shown().getPixelAt(onE4, 29) == light);

            zoom.setRange({1_tp, 9_tp});
            TestHelpers::flushMessageQueue();
            expect(shown().getPixelAt(labelWidth, 29) == light && shown().getPixelAt(onE4, 29) != light,
                   "the zoom moved: a second earlier");
            zoom.setRange({0_tp, 8_tp});
            TestHelpers::flushMessageQueue();
            expect(shown().getPixelAt(onE4, 29) == light, "and back");

            // The grid's lines alone. A second across the view: at 50 frames a second a beat's fifths have
            // lines, at 60 its halves
            zoom.setRange({0_tp, 1_tp});
            TestHelpers::flushMessageQueue();
            const auto fifths = shown();
            Helpers::setProjectFps(*edit, 60.0);
            expect(differIn(fifths, shown(), barsRoom), "the grid changed");
            Helpers::setProjectFps(*edit, 50.0);
            zoom.setRange({0_tp, 8_tp});
            TestHelpers::flushMessageQueue();

            lane.setLabelWidth(labelWidth + 20);
            expect(shown().getPixelAt(onE4 + 20, 29) == light && shown().getPixelAt(onE4, 29) != light,
                   "the left column's width: the bars begin after it");
            lane.setLabelWidth(labelWidth);
            lane.setBufferedToImage(false);
            undo.clearUndoHistory();
        }

        // Presses, as the mouse's: at points of the lane, with the left button unless said. On the bars of C4,
        // E4 and G4 and of Chorus's A4, at heights that are not their heads', and where no bar is
        using Trees = std::vector<ValueTree>;
        const ModifierKeys left {ModifierKeys::leftButtonModifier};
        const ModifierKeys withCmd {ModifierKeys::leftButtonModifier | ModifierKeys::commandModifier};
        const ModifierKeys withShift {ModifierKeys::leftButtonModifier | ModifierKeys::shiftModifier};
        const ModifierKeys rightButton {ModifierKeys::rightButtonModifier};
        const Point<float> onC4 {62.0f, 30.0f}, onE4 {112.0f, 44.0f}, onG4 {162.0f, 20.0f}, onA4 {387.0f, 30.0f};
        const Point<float> noBar {300.0f, 30.0f}, alongLane {30.0f, 0.0f};
        const KeyPress esc {KeyPress::escapeKey};
        auto& transport = edit->getTransport();
        const auto press = [&](Point<float> point, ModifierKeys mods = ModifierKeys::leftButtonModifier, int clicks = 1) {
            lane.mouseDown(mouseEventFor(lane, point, point, mods, clicks));
        };
        const auto drag = [&](Point<float> from, Point<float> to, ModifierKeys mods = ModifierKeys::leftButtonModifier) {
            lane.mouseDrag(mouseEventFor(lane, to, from, mods));
        };
        const auto release = [&](Point<float> from, Point<float> to, ModifierKeys mods = ModifierKeys::leftButtonModifier,
                                 int clicks = 1) {
            lane.mouseUp(mouseEventFor(lane, to, from, mods, clicks));
        };
        const auto click = [&](Point<float> point, ModifierKeys mods = ModifierKeys::leftButtonModifier) {
            press(point, mods);
            release(point, point, mods);
        };
        const auto selected = [&] { return notes.getSelectedNotes(); };
        const auto seconds = [&] { return transport.getPosition().inSeconds(); };
        const auto velocities = [&] {
            std::vector<int> all;
            for (const auto& note : notes.getNotes())
                all.push_back(note.velocity);
            return all;
        };
        // A stopped playhead moved out of a view takes the view with it, unless the view is held
        const auto isHeld = [&] {
            transport.setPosition(20_tp);
            const bool stayed = zoom.getRange() == tracktion::TimeRange(0_tp, 8_tp);
            transport.setPosition(1_tp);
            zoom.setRange({0_tp, 8_tp});
            return stayed;
        };
        transport.setPosition(1_tp);

        beginTest("A press takes a bar at any height of the lane and three pixels beside it; of a chord's bars a selected one, else the nearest head");
        {
            const auto takes = [&](float x, float y) {
                const auto note = lane.barAt({x, y});
                return note ? note->state : ValueTree();
            };
            expectEquals(VelocityLaneComponent::grabReach, 3);
            // E4's bar is drawn on the columns 110 to 114, and its head on the rows 29 to 31
            for (const float y : {0.0f, 15.0f, 30.0f, 45.0f, 55.9f})
                expect(takes(112.0f, y) == e4, "at any height: " + String(y));
            expect(takes(110.0f, 44.0f) == e4 && takes(114.9f, 44.0f) == e4, "on its first column and on its last");
            expect(takes(107.0f, 44.0f) == e4 && takes(117.9f, 44.0f) == e4, "and three pixels beside them");
            expect(! takes(106.9f, 44.0f).isValid() && ! takes(118.0f, 44.0f).isValid(), "no further");
            expect(takes(162.0f, 3.0f) == g4, "a bar that is its head alone, on the lane's bottom edge, is taken as high up");
            expect(! takes(noBar.x, noBar.y).isValid(), "where no bar is, none");
            expect(! lane.barAt({112.0f, -1.0f}) && ! lane.barAt({112.0f, static_cast<float>(laneHeight)}), "nor outside the lane");
            // C4's bar is on the first columns of the time axis: what would reach left of it is the left column
            expect(takes(60.0f, 30.0f) == c4 && ! takes(59.0f, 30.0f).isValid() && ! takes(30.0f, 30.0f).isValid(),
                   "the left column takes no bar");

            // A chord at 3 s, on the columns 210 to 214: B4 with velocity 40, its head on the rows 38 to 40, and
            // D5 with 90, on the rows 19 to 21
            const auto quiet = put(*verse, 71, 6.0, 1.0, 40);
            const auto loud = put(*verse, 74, 6.0, 1.0, 90);
            TestHelpers::flushMessageQueue();
            expect(takes(212.0f, 20.0f) == loud && takes(212.0f, 39.0f) == quiet, "on a head: its note");
            expect(takes(212.0f, 2.0f) == loud && takes(212.0f, 50.0f) == quiet, "over both and under both: the nearer head");
            expect(takes(212.0f, 29.0f) == loud && takes(212.0f, 30.0f) == quiet, "between them, eight rows from one and nine from the other");
            expect(takes(208.0f, 39.0f) == quiet && takes(216.0f, 20.0f) == loud, "beside them too");
            notes.selectOnly(loud);
            expect(takes(212.0f, 39.0f) == loud && takes(212.0f, 50.0f) == loud, "a selected note's bar first, wherever its head is");
            notes.selectOnly(quiet);
            expect(takes(212.0f, 20.0f) == quiet && takes(212.0f, 2.0f) == quiet);
            notes.toggle(loud);
            expect(takes(212.0f, 20.0f) == loud && takes(212.0f, 39.0f) == quiet, "both selected: the nearer head again");

            // A bar beside the chord's, from 3.1 s on the columns 215 to 219: on its own pixels it is taken
            // before a selected one beside it
            const auto beside = put(*verse, 76, 6.2, 0.5, 100);
            TestHelpers::flushMessageQueue();
            expect(takes(216.0f, 39.0f) == beside && takes(219.0f, 20.0f) == beside, "the bar under the pointer, not the selected one beside it");
            expect(takes(214.0f, 39.0f) == quiet && takes(214.0f, 20.0f) == loud, "a column on, the chord's");
            expect(takes(221.0f, 39.0f) == beside && takes(207.0f, 15.0f) == loud, "and beside each, the nearer");
            // Two bars on the same pixels with one velocity: the one drawn later, which is on top
            const auto twin = put(*verse, 77, 6.2, 0.5, 100);
            TestHelpers::flushMessageQueue();
            const auto rows = notes.getNotes();
            const auto drawnLast = std::ranges::find_if(rows.rbegin(), rows.rend(), [&](const TrackNotes::Note& note) {
                return note.state == beside || note.state == twin;
            });
            expect(drawnLast != rows.rend() && takes(217.0f, 30.0f) == drawnLast->state, "of two alike, the one drawn last");
            notes.deselectAll();
            for (const auto& state : {quiet, loud, beside, twin})
                verse->getSequence().removeNote(*verse->getSequence().getNoteFor(state), nullptr);
            TestHelpers::flushMessageQueue();
            expect(! takes(212.0f, 30.0f).isValid());

            // A bar that does not show is not there to take: E4's would be over the left column
            zoom.setRange({tracktion::TimePosition::fromSeconds(1.5), tracktion::TimePosition::fromSeconds(9.5)});
            expectEquals(barOf(e4).getRight(), static_cast<float>(labelWidth - 20));
            expect(! takes(static_cast<float>(labelWidth), 30.0f).isValid() && ! takes(static_cast<float>(labelWidth) + 2.0f, 30.0f).isValid());
            // Nor one whose last column is the left column's last: beside the axis's first columns, and not shown
            zoom.setRange({tracktion::TimePosition::fromSeconds(1.12), tracktion::TimePosition::fromSeconds(9.12)});
            expectEquals(barOf(e4).getRight(), static_cast<float>(labelWidth - 1));
            expect(! takes(static_cast<float>(labelWidth), 44.0f).isValid() && ! takes(static_cast<float>(labelWidth) + 1.0f, 44.0f).isValid(),
                   "a bar that is all under the left column is not taken from beside it");
            // One that the axis's left edge cuts is taken by what shows of it: the columns 60 to 62
            zoom.setRange({tracktion::TimePosition::fromSeconds(1.04), tracktion::TimePosition::fromSeconds(9.04)});
            expectEquals(barOf(e4).getX(), static_cast<float>(labelWidth - 2));
            expect(takes(60.0f, 44.0f) == e4 && takes(65.9f, 44.0f) == e4 && ! takes(66.0f, 44.0f).isValid()
                       && ! takes(59.0f, 44.0f).isValid(),
                   "from the axis's edge to three pixels past its last column");
            zoom.setRange({0_tp, 8_tp});
        }

        beginTest("A press on a bar selects its note as a press on the note does: alone, with Cmd added or taken out, with Shift added");
        {
            press(onE4);
            expect(selected() == Trees {e4}, "when the button goes down");
            release(onE4, onE4);
            expect(selected() == Trees {e4});
            expect(selection.getNumObjectsSelected() == 1
                       && selection.getFirstItemOfType<tracktion::SelectedMidiEvents>() != nullptr,
                   "in the SelectionManager, where Delete finds it");
            expect(snapshotOf(editor).getPixelAt(labelWidth + 75, roundToInt(editor.getNoteBounds(noteOf(e4)).getCentreY())) == primary,
                   "and the note editor draws it selected: the selection is one");
            click(onC4);
            expect(selected() == Trees {c4}, "another, alone");

            click(onE4, withCmd);
            expect(selected() == Trees {c4, e4}, "Cmd adds");
            press(onE4, withCmd);
            expect(selected() == Trees {c4}, "and takes out, when the button goes down");
            release(onE4, onE4, withCmd);
            expect(selected() == Trees {c4}, "the release does not select it alone");
            click(onG4, withShift);
            expect(selected() == Trees {c4, g4}, "Shift adds");
            press(onG4, withShift);
            expect(selected() == Trees {c4, g4}, "and never takes out");
            drag(onG4, onG4 + alongLane, withShift);
            release(onG4, onG4 + alongLane, withShift);
            expect(selected() == Trees {c4, g4}, "nor does its release select anything");

            // A note of the track's other clip: its clip becomes the open one, as by a press on the note
            expect(! view.clipEditorClip.get().isValid());
            click(onC4, withCmd);
            click(onC4, withCmd);
            expect(! view.clipEditorClip.get().isValid(), "a bar of the open clip's note opens nothing");
            click(onA4, withCmd);
            expect(selected() == Trees {c4, g4, a4}, "Chorus's note is selected with Verse's");
            expect(view.clipEditorClip.get() == chorus->itemID, "and Chorus is the view's open clip");
            expect(! selection.isSelected(chorus.get()) && selection.getNumObjectsSelected() == 1, "no clip is selected");
            view.clipEditorClip = tracktion::EditItemID();

            click(onE4, rightButton);
            expect(selected() == Trees {c4, g4, a4}, "the menu's button selects nothing");
            expectEquals(seconds(), 1.0, "a press on a bar moves no playhead");
            expect(! undo.canUndo(), "and selecting is no edit to undo");
            notes.deselectAll();
        }

        beginTest("With Cmd or Shift a press takes the bar whose head is nearest, selected or not: a chord's notes are added and taken out one by one");
        {
            // The chord at 3 s again, on the columns 210 to 214: B4 with velocity 40, its head on the rows 38 to
            // 40, and D5 with 90, on the rows 19 to 21
            const auto quiet = put(*verse, 71, 6.0, 1.0, 40);
            const auto loud = put(*verse, 74, 6.0, 1.0, 90);
            TestHelpers::flushMessageQueue();
            const Point<float> onQuiet {212.0f, 39.0f}, onLoud {212.0f, 20.0f};
            const auto isSelected = [&](const ValueTree& state) { return noteOf(state).selected; };
            const auto count = [&] { return static_cast<int>(selected().size()); };

            click(onQuiet);
            expect(isSelected(quiet) && count() == 1);
            click(onLoud, withShift);
            expect(isSelected(quiet) && isSelected(loud) && count() == 2, "Shift on the other note's head adds that note");
            click(onLoud, withCmd);
            expect(isSelected(quiet) && ! isSelected(loud) && count() == 1, "Cmd on it takes that note out, and leaves the other");
            click(onLoud, withCmd);
            expect(isSelected(quiet) && isSelected(loud) && count() == 2, "and adds it again");
            click(onQuiet, withCmd);
            expect(! isSelected(quiet) && isSelected(loud) && count() == 1, "Cmd on the first note's head takes the first out");
            click(onQuiet, withShift);
            expect(isSelected(quiet) && isSelected(loud) && count() == 2);
            click(onLoud, withShift);
            expect(isSelected(quiet) && isSelected(loud) && count() == 2, "Shift on a selected note's head leaves both");

            // Without either, a selected note's bar is taken wherever its head is: the drag is the selection's
            notes.selectOnly(quiet);
            expect(lane.barAt(onLoud)->state == quiet && lane.barAt(onLoud, true)->state == quiet, "a selected one first, unless asked");
            expect(lane.barAt(onLoud, false)->state == loud && lane.barAt(onQuiet, false)->state == quiet,
                   "asked not to, the nearest head whatever is selected");
            press(onLoud);
            expect(isSelected(quiet) && count() == 1, "a plain press on the other head has the selected note's bar");
            release(onLoud, onLoud);
            expect(isSelected(quiet) && count() == 1);
            expect(! undo.canUndo());
            notes.deselectAll();
            for (const auto& state : {quiet, loud})
                verse->getSequence().removeNote(*verse->getSequence().getNoteFor(state), nullptr);
            TestHelpers::flushMessageQueue();
        }

        beginTest("A press on a selected note's bar keeps the others selected, until it is let go as a click; Esc gives it up");
        {
            click(onC4);
            click(onE4, withCmd);
            press(onE4);
            expect(selected() == Trees {c4, e4}, "pressed: a drag is for all of them");
            release(onE4, onE4);
            expect(selected() == Trees {e4}, "a click: that note alone");

            click(onC4, withCmd);
            press(onE4);
            drag(onE4, onE4 + Point<float>(0.0f, -3.0f));
            release(onE4, onE4 + Point<float>(0.0f, -3.0f));
            expect(selected() == Trees {e4}, "a hand's tremble is a click still");
            expect(! undo.canUndo(), "and writes nothing");

            click(onC4, withCmd);
            press(onE4);
            drag(onE4, onE4 + alongLane);
            release(onE4, onE4 + alongLane);
            expect(selected() == Trees {c4, e4}, "dragged, they all stay selected");

            // Esc, which the lane's owner gives it: taken while a button is down on a bar, and then alone
            expect(! lane.keyPressed(esc), "with no button down Esc is not the lane's");
            press(onE4);
            for (const int code : {KeyPress::spaceKey, KeyPress::deleteKey, KeyPress::backspaceKey, KeyPress::upKey,
                                   KeyPress::leftKey, KeyPress::returnKey})
                expect(! lane.keyPressed(KeyPress(code)), "no other key is, with a button down either");
            expect(lane.keyPressed(esc), "with a button down on a bar it is");
            release(onE4, onE4);
            expect(selected() == Trees {c4, e4}, "the press given up, its release is no click");
            expect(! lane.keyPressed(esc), "a second Esc is not taken");
            press(noBar);
            expect(! lane.keyPressed(esc), "nor one with the button down where no bar is");
            release(noBar, noBar);

            // A press whose release never came is given up by the next
            press(onE4);
            press(onG4, withCmd);
            expect(selected() == Trees {c4, e4, g4}, "the lost press selected nothing alone, and the new press is a press");
            release(onG4, onG4, withCmd);
            expect(! lane.getWantsKeyboardFocus(), "the lane wants no keys: the note editor has them");
            expect(! undo.canUndo());
            notes.deselectAll();
        }

        beginTest("A press where no bar is does nothing, and a double-click on a bar is two presses on it");
        {
            holder.setVisible(true);
            notes.selectOnly(c4);
            const auto before = velocities();
            // Beside the bars, and in the left column
            for (const auto point : {noBar, Point<float>(10.0f, 20.0f)}) {
                expect(holder.getComponentAt(point.toInt().translated(0, editorHeight)) == &lane, "the lane has the press");
                for (const int clicks : {1, 2}) {
                    press(point, left, clicks);
                    expect(! isHeld(), "it holds no view");
                    drag(point, point + Point<float>(0.0f, -20.0f));
                    release(point, point + Point<float>(0.0f, -20.0f), left, clicks);
                }
                lane.mouseDoubleClick(mouseEventFor(lane, point, point, left, 2));
                click(point, withCmd);
                click(point, withShift);
            }
            TestHelpers::flushMessageQueue();
            expect(selected() == Trees {c4}, "the selection stays: a miss loses none");
            expectEquals(seconds(), 1.0, "the playhead stays");
            expectEquals(static_cast<int>(notes.getNotes().size()), 4, "no note is added");
            expect(velocities() == before && ! undo.canUndo(), "and nothing is written");

            // Two clicks on a bar, the second soon after the first
            click(onE4);
            press(onE4, left, 2);
            release(onE4, onE4, left, 2);
            lane.mouseDoubleClick(mouseEventFor(lane, onE4, onE4, left, 2));
            TestHelpers::flushMessageQueue();
            expectEquals(static_cast<int>(notes.getNotes().size()), 4, "a double-click on a bar adds no note and deletes none");
            expect(selected() == Trees {e4}, "its note is selected, as by each click");
            expect(velocities() == before && ! undo.canUndo());
            // Nor is it the first click of a pair in the note editor: a click on E4 there after it deletes nothing
            const auto onNote = editor.getNoteBounds(noteOf(e4)).getCentre();
            editor.mouseDown(mouseEventFor(editor, onNote, onNote, left, 2));
            editor.mouseUp(mouseEventFor(editor, onNote, onNote, left, 2));
            editor.mouseDoubleClick(mouseEventFor(editor, onNote, onNote, left, 2));
            TestHelpers::flushMessageQueue();
            expectEquals(static_cast<int>(notes.getNotes().size()), 4, "a click in the editor that follows soon is its first");
            expect(! undo.canUndo());
            notes.deselectAll();
        }

        // A way of p px up the lane is p * 127 / 48 units of velocity, to the nearest: the bars' own scale, 127
        // units over valueHeight. So 10 px are 26 units, 6 px are 16, 12 px are 32, and the whole 48 px are 127
        const Point<float> up10 {0.0f, -10.0f}, down10 {0.0f, 10.0f};
        const auto shownOf = [&](const ValueTree& state) {
            for (const auto& note : lane.getShownNotes())
                if (note.state == state)
                    return note.velocity;
            return -1;
        };
        const auto velocityOf = [&](const ValueTree& state) { return noteOf(state).velocity; };

        beginTest("A drag of a bar up or down changes its note's velocity when it is let go, by the bars' own scale; until then the lane only draws it");
        {
            expectEquals(valueHeight, 48);
            expectEquals(VelocityLaneComponent::getVelocityChange(10.0f), 26);
            expectEquals(VelocityLaneComponent::getVelocityChange(-10.0f), -26);
            expectEquals(VelocityLaneComponent::getVelocityChange(6.0f), 16);
            expectEquals(VelocityLaneComponent::getVelocityChange(12.0f), 32);
            expectEquals(VelocityLaneComponent::getVelocityChange(1.0f), 3);
            expectEquals(VelocityLaneComponent::getVelocityChange(-1.0f), -3);
            expectEquals(VelocityLaneComponent::getVelocityChange(0.0f), 0);
            expectEquals(VelocityLaneComponent::getVelocityChange(static_cast<float>(valueHeight)), 127, "the whole scale");
            for (const int velocity : {1, 30, 64, 100})
                expectWithinAbsoluteError(lane.getBarTop(velocity) - lane.getBarTop(velocity + 26), 10.0f, 1.0f,
                                          "a bar's head goes as far as the pointer: from " + String(velocity));

            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
            const int headOf64 = roundToInt(lane.getBarTop(64)), headOf90 = roundToInt(lane.getBarTop(90));
            const int besideStem = labelWidth + 50 + stemWidth + 1;  // a column of E4's head that its stem is not on
            press(onE4);
            expect(snapshotOf(lane).getPixelAt(besideStem, headOf64) == primary, "pressed, the bar is where it was, and selected");
            drag(onE4, onE4 + up10);
            expectEquals(velocityOf(e4), 64, "dragged, nothing is written");
            expect(! undo.canUndo());
            expectEquals(shownOf(e4), 90, "the lane shows the note 26 units louder");
            const auto dragged = snapshotOf(lane);
            expect(dragged.getPixelAt(besideStem, headOf90) == primary, "its bar is drawn as tall as that");
            expect(dragged.getPixelAt(besideStem, headOf64) != primary, "and not where it was");
            expect(shownOf(c4) == 127 && shownOf(g4) == 1 && shownOf(a4) == 100, "the other notes' bars stay");
            release(onE4, onE4 + up10);
            expectEquals(velocityOf(e4), 90, "let go, it is written: 64 and 26");
            expectEquals(undo.getUndoDescription(), String("Change Velocity"));
            expect(velocityOf(c4) == 127 && velocityOf(g4) == 1 && velocityOf(a4) == 100, "the other notes are as they were");
            expect(selected() == Trees {e4}, "the note stays selected");
            expect(snapshotOf(lane).getPixelAt(besideStem, headOf90) == primary, "and its bar stays where the drag had it");
            expect(undo.undo() && ! undo.canUndo(), "one undo step");
            expectEquals(velocityOf(e4), 64, "which Undo takes back");
            expect(undo.redo());
            expectEquals(velocityOf(e4), 90, "and Redo makes again");
            expect(undo.undo());

            press(onE4);
            drag(onE4, onE4 + down10);
            expectEquals(shownOf(e4), 38);
            release(onE4, onE4 + down10);
            expectEquals(velocityOf(e4), 38, "down: 26 units quieter");
            expect(undo.undo() && ! undo.canUndo());

            // The way counts from the press, wherever the pointer went between, and only up and down
            press(onE4);
            drag(onE4, onE4 + Point<float>(0.0f, -40.0f));
            drag(onE4, onE4 + Point<float>(25.0f, -6.0f));
            expectEquals(shownOf(e4), 80);
            release(onE4, onE4 + Point<float>(25.0f, -6.0f));
            expectEquals(velocityOf(e4), 80, "6 px over the press, and 25 px beside it: 16 units");
            expect(undo.undo() && ! undo.canUndo());

            // No further than a note's velocity goes: 1 to 127
            press(onE4);
            drag(onE4, onE4 + Point<float>(0.0f, -48.0f));
            expectEquals(shownOf(e4), 127);
            release(onE4, onE4 + Point<float>(0.0f, -48.0f));
            expectEquals(velocityOf(e4), NoteEdits::highestVelocity, "up to 127");
            expect(undo.undo() && ! undo.canUndo());
            press(onE4);
            drag(onE4, onE4 + Point<float>(0.0f, 48.0f));
            release(onE4, onE4 + Point<float>(0.0f, 48.0f));
            expectEquals(velocityOf(e4), NoteEdits::lowestVelocity, "down to 1");
            expect(undo.undo() && ! undo.canUndo());
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
        }

        beginTest("A drag of a selected note's bar changes every selected note, each alone within 1 to 127; a drag back gives them their differences again");
        {
            notes.selectOnly(c4);
            notes.toggle(e4);
            notes.toggle(g4);  // 127, 64 and 1
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
            const auto shown = [&] { return std::vector<int> {shownOf(c4), shownOf(e4), shownOf(g4), shownOf(a4)}; };
            const auto written = [&] { return std::vector<int> {velocityOf(c4), velocityOf(e4), velocityOf(g4), velocityOf(a4)}; };
            const std::vector<int> were {127, 64, 1, 100};
            press(onE4);
            expect(selected() == Trees {c4, e4, g4}, "pressed, they all stay selected");
            drag(onE4, onE4 + up10);
            expect(shown() == std::vector<int> {127, 90, 27, 100}, "C4 is as loud as a note gets; the others go on without it");
            drag(onE4, onE4 + Point<float>(0.0f, -30.0f));
            expect(shown() == std::vector<int> {127, 127, 80, 100}, "79 units up: E4 is at the top too");
            drag(onE4, onE4 + down10);
            expect(shown() == std::vector<int> {101, 38, 1, 100}, "down past the press: G4 is as quiet as a note gets");
            drag(onE4, onE4 + Point<float>(0.0f, 30.0f));
            expect(shown() == std::vector<int> {48, 1, 1, 100});
            drag(onE4, onE4 + up10);
            expect(shown() == std::vector<int> {127, 90, 27, 100}, "back: each has its difference again");
            expect(written() == were && ! undo.canUndo(), "nothing was written on the way");
            const auto preview = shown();
            release(onE4, onE4 + up10);
            expect(written() == preview, "let go, the notes have what the lane drew");
            expect(written() == std::vector<int> {127, 90, 27, 100}, "the selected notes, and no other");
            expect(selected() == Trees {c4, e4, g4}, "they stay selected");
            expectEquals(undo.getUndoDescription(), String("Change Velocity"));
            expect(undo.undo());
            expect(written() == were, "Undo puts them all back");
            expect(! undo.canUndo(), "in one step");
            expect(undo.redo());
            expect(written() == std::vector<int> {127, 90, 27, 100}, "and Redo changes them all again");
            expect(undo.undo() && ! undo.canUndo());

            // A note that was not selected is selected alone at the press, and changes alone
            notes.selectOnly(c4);
            notes.toggle(e4);
            press(onG4);
            expect(selected() == Trees {g4});
            drag(onG4, onG4 + up10);
            release(onG4, onG4 + up10);
            expect(written() == std::vector<int> {127, 64, 27, 100}, "G4 alone");
            expect(undo.undo() && ! undo.canUndo());

            // The selected notes of two clips are one group
            notes.selectOnly(e4);
            notes.toggle(a4);
            press(onE4);
            drag(onE4, onE4 + down10);
            release(onE4, onE4 + down10);
            expect(written() == std::vector<int> {127, 38, 1, 74}, "Verse's E4 and Chorus's A4");
            expect(undo.undo() && ! undo.canUndo(), "in one step");
            expect(written() == were);

            // With Cmd or Shift a press changes what is selected, and its drag changes no velocity
            notes.selectOnly(c4);
            for (const auto& mods : {withCmd, withShift}) {
                press(onE4, mods);
                drag(onE4, onE4 + up10, mods);
                expect(shown() == were, "nothing is drawn changed");
                release(onE4, onE4 + up10, mods);
                expect(written() == were && ! undo.canUndo(), "and nothing is written");
                expect(selected() == Trees {c4, e4});
                notes.toggle(e4);
            }
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
        }

        beginTest("Esc gives a drag of a bar up, and a drag that would change no note writes nothing: neither is an undo step");
        {
            notes.selectOnly(c4);
            notes.toggle(e4);
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
            undo.beginNewTransaction("Before");
            const auto untouched = [&] {
                return velocities() == std::vector<int> {127, 64, 1, 100} && ! undo.canUndo()
                    && undo.getCurrentTransactionName() == "Before";
            };
            const auto before = snapshotOf(lane);
            press(onE4);
            drag(onE4, onE4 + up10);
            expect(differIn(before, snapshotOf(lane), barsRoom) && differIn(before, snapshotOf(lane), labelColumn));
            expect(lane.keyPressed(esc), "Esc with a bar dragged is taken");
            expect(! differIn(before, snapshotOf(lane), lane.getLocalBounds()), "the bars are drawn where the notes have them");
            drag(onE4, onE4 + Point<float>(0.0f, -20.0f));
            expect(! differIn(before, snapshotOf(lane), lane.getLocalBounds()), "what follows of the drag draws nothing");
            release(onE4, onE4 + Point<float>(0.0f, -20.0f));
            expect(untouched(), "and its release writes nothing");
            expect(selected() == Trees {c4, e4}, "the selection is as the press made it");

            // A press whose release never came is given up by the next, and writes nothing either
            press(onE4);
            drag(onE4, onE4 + up10);
            press(noBar);
            release(noBar, noBar);
            expect(untouched() && shownOf(e4) == 64, "a lost drag");

            // Along the lane, and back to the row the press was in
            press(onE4);
            drag(onE4, onE4 + alongLane);
            expectEquals(shownOf(e4), 64);
            release(onE4, onE4 + alongLane);
            expect(untouched(), "a drag along the lane");
            press(onE4);
            drag(onE4, onE4 + up10);
            drag(onE4, onE4 + Point<float>(2.0f, 0.0f));
            release(onE4, onE4 + Point<float>(2.0f, 0.0f));
            expect(untouched(), "a drag that comes back");
            expect(selected() == Trees {c4, e4}, "which is no click: the others stay selected");

            // Where no selected note can take the change
            click(onC4);
            press(onC4);
            drag(onC4, onC4 + up10);
            release(onC4, onC4 + up10);
            expect(untouched(), "the loudest note, up");
            click(onG4);
            press(onG4);
            drag(onG4, onG4 + down10);
            release(onG4, onG4 + down10);
            expect(untouched(), "the quietest, down");
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
        }

        beginTest("While a button is down on a bar the left column reads its note's velocity, as the drag would leave it");
        {
            undo.clearUndoHistory();
            expectEquals(lane.getLabelText(), String("Velocity"));
            const auto named = snapshotOf(lane);
            press(onE4);
            expectEquals(lane.getLabelText(), String("64"), "pressed: the note's velocity");
            const auto at64 = snapshotOf(lane);
            expect(differIn(named, at64, labelColumn), "which the left column draws");
            drag(onE4, onE4 + up10);
            expectEquals(lane.getLabelText(), String("90"), "dragged: as the drag would leave it");
            expect(differIn(at64, snapshotOf(lane), labelColumn));
            drag(onE4, onE4 + Point<float>(0.0f, -12.0f));
            expectEquals(lane.getLabelText(), String("96"));
            drag(onE4, onE4 + Point<float>(0.0f, -48.0f));
            expectEquals(lane.getLabelText(), String("127"), "no more than a note can have");
            drag(onE4, onE4 + Point<float>(0.0f, 48.0f));
            expectEquals(lane.getLabelText(), String("1"), "and no less");
            drag(onE4, onE4 + up10);
            release(onE4, onE4 + up10);
            expectEquals(lane.getLabelText(), String("Velocity"), "let go, the lane has its name again");
            expect(! differIn(named, snapshotOf(lane), labelColumn));
            expectEquals(velocityOf(e4), 90);
            expect(undo.undo() && ! undo.canUndo());

            // A click, a press with Cmd, and a press given up
            press(onG4);
            expectEquals(lane.getLabelText(), String("1"));
            release(onG4, onG4);
            expectEquals(lane.getLabelText(), String("Velocity"));
            press(onC4, withCmd);
            expectEquals(lane.getLabelText(), String("127"), "with Cmd too");
            release(onC4, onC4, withCmd);
            expectEquals(lane.getLabelText(), String("Velocity"));
            press(onE4);
            drag(onE4, onE4 + up10);
            expect(lane.keyPressed(esc));
            expectEquals(lane.getLabelText(), String("Velocity"), "Esc: the name");
            release(onE4, onE4 + up10);
            press(noBar);
            expectEquals(lane.getLabelText(), String("Velocity"), "a press on no bar has no note to read");
            release(noBar, noBar);

            // The pressed note's number, whatever the others of the selection come to
            notes.selectOnly(c4);
            notes.toggle(e4);
            press(onC4);
            drag(onC4, onC4 + up10);
            expect(lane.getLabelText() == "127" && shownOf(e4) == 90, "C4 stays at 127 while E4 goes up with it");
            release(onC4, onC4 + up10);
            expect(velocityOf(c4) == 127 && velocityOf(e4) == 90);
            expect(undo.undo() && ! undo.canUndo());
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
        }

        beginTest("A press on a bar, its drag and its end are drawn when they come: the lane asks to be painted again at each");
        {
            // Buffered: what the lane painted last is shown until it asks to be painted again. E4 is selected
            // alone, so a press on its bar changes nothing that another would tell the lane of
            notes.selectOnly(e4);
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
            lane.setBufferedToImage(true);
            const auto shown = [&] { return holder.createComponentSnapshot(lane.getBounds(), false, 1.0f); };
            const int headOf64 = roundToInt(lane.getBarTop(64)), headOf90 = roundToInt(lane.getBarTop(90));
            const int besideStem = labelWidth + 50 + stemWidth + 1;  // a column of E4's head that its stem is not on
            const auto before = shown();
            expect(before.getPixelAt(besideStem, headOf64) == primary);

            press(onE4);
            const auto pressed = shown();
            expect(differIn(before, pressed, labelColumn), "pressed: the left column reads the note's velocity");
            expect(! differIn(before, pressed, barsRoom), "and the bars are as they were");
            // A hand's tremble is no drag yet: the lane shows the notes as they are
            drag(onE4, onE4 + Point<float>(0.0f, -3.0f));
            expectEquals(shownOf(e4), 64, "three pixels are no drag: no note is shown changed");
            expectEquals(lane.getLabelText(), String("64"), "nor read changed");
            expect(! differIn(pressed, shown(), lane.getLocalBounds()));
            drag(onE4, onE4 + up10);
            const auto dragged = shown();
            expect(dragged.getPixelAt(besideStem, headOf90) == primary && dragged.getPixelAt(besideStem, headOf64) != primary,
                   "dragged: the bar is drawn where the drag has it");
            expect(differIn(pressed, dragged, labelColumn), "and the left column reads what the note would get");
            drag(onE4, onE4 + Point<float>(0.0f, -20.0f));
            expect(differIn(dragged, shown(), barsRoom) && differIn(dragged, shown(), labelColumn), "and again as the drag goes on");
            expect(lane.keyPressed(esc));
            expect(! differIn(before, shown(), lane.getLocalBounds()), "given up: all is drawn as before the press");
            release(onE4, onE4 + Point<float>(0.0f, -20.0f));

            // Let go after a drag: the bar stays where the drag had it, and the left column has the lane's name
            press(onE4);
            drag(onE4, onE4 + up10);
            release(onE4, onE4 + up10);
            expect(shown().getPixelAt(besideStem, headOf90) == primary, "let go: the bar is where the note now is");
            expect(! differIn(before, shown(), labelColumn), "and the left column has the lane's name again");
            expect(undo.undo() && ! undo.canUndo());
            TestHelpers::flushMessageQueue();
            expect(! differIn(before, shown(), lane.getLocalBounds()), "undone: as before");
            lane.setBufferedToImage(false);
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
        }

        beginTest("A dragged bar whose note or clip goes from under the press changes nothing");
        {
            // A note just added, at 2.5 s, selected with E4. With its bar dragged, Undo takes the note away: the
            // lane has no focus and no use for the key, so the app's command has it
            undo.clearUndoHistory();
            undo.beginNewTransaction("Add");
            const auto added = verse->getSequence().addNote(72, at(5.0), beats(1.0), 50, 0, &undo)->state;
            TestHelpers::flushMessageQueue();
            const Point<float> onAdded {187.0f, 30.0f};
            notes.selectOnly(e4);
            notes.toggle(added);
            press(onAdded);
            drag(onAdded, onAdded + up10);
            expect(lane.getLabelText() == "76" && shownOf(e4) == 90, "dragged, with E4");
            expect(undo.undo());
            TestHelpers::flushMessageQueue();
            expectEquals(lane.getLabelText(), String("Velocity"), "the note gone, the lane has no number to read");
            expectEquals(shownOf(e4), 64, "and draws the notes as they are");
            expect(snapshotOf(lane).getPixelAt(labelWidth + 50, laneHeight - 1) == primary, "it paints");
            drag(onAdded, onAdded + Point<float>(0.0f, -20.0f));
            expectEquals(shownOf(e4), 64);
            release(onAdded, onAdded + Point<float>(0.0f, -20.0f));
            expectEquals(velocityOf(e4), 64, "let go, nothing is written in the name of a note that is gone");
            expect(! undo.canUndo(), "and no undo step is made");
            expect(undo.redo(), "the note can come back");
            TestHelpers::flushMessageQueue();
            expect(undo.undo() && ! undo.canUndo());
            TestHelpers::flushMessageQueue();

            // Chorus's A4 dragged with Verse's E4, and Chorus removed
            const auto chorusID = chorus->itemID;
            notes.selectOnly(e4);
            notes.toggle(a4);
            press(onA4);
            drag(onA4, onA4 + down10);
            expect(lane.getLabelText() == "74" && shownOf(e4) == 38);
            undo.beginNewTransaction("Remove");
            chorus->removeFromParent();
            TestHelpers::flushMessageQueue();
            expect(lane.getLabelText() == "Velocity" && shownOf(e4) == 64);
            release(onA4, onA4 + down10);
            expectEquals(velocityOf(e4), 64);
            expectEquals(undo.getUndoDescription(), String("Remove"), "the removal is the last step");
            expect(undo.undo() && ! undo.canUndo());
            TestHelpers::flushMessageQueue();
            chorus = dynamic_cast<tracktion::MidiClip*>(tracktion::findClipForID(*edit, chorusID));  // another object now
            expect(chorus != nullptr && velocityOf(a4) == 100);
            view.clipEditorClip = tracktion::EditItemID();
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
        }

        beginTest("When a press on a bar ends as a click or a drag let go, its note is heard for a moment as it then is; nothing is heard before");
        {
            // What the lane asks for, and what is then heard through the note editor, as the panel has the two
            struct Asked
            {
                int key, velocity;
                bool operator==(const Asked&) const = default;
            };
            std::vector<Asked> asked;
            lane.soundNote = [&](int key, int velocity) {
                asked.push_back({key, velocity});
                editor.soundForAMoment(key, velocity);
            };
            const ScopeGuard unwired {[&] { lane.soundNote = nullptr; }};
            TestHelpers::LiveNotes live(*track);
            const auto take = [&] { return std::exchange(asked, {}); };
            const auto afterAMoment = [&] {
                for (int i = 0; i < 100 && ! live.heard.joinIntoString(",").contains("off"); ++i)
                    MessageManager::getInstance()->runDispatchLoopUntil(NoteAudition::moment / 5);
                return live.take();
            };
            undo.clearUndoHistory();

            press(onE4);
            expect(take().empty() && live.take().isEmpty(), "nothing while the button is down");
            release(onE4, onE4);
            expect(take() == std::vector<Asked> {{64, 64}}, "a click: the bar's note, at its velocity");
            expectEquals(live.take(), String("on 64 ch1 v64"), "heard through the note editor, on the clip's track");
            expectEquals(afterAMoment(), String("off 64 ch1"), "for a moment");

            press(onE4);
            drag(onE4, onE4 + up10);
            drag(onE4, onE4 + Point<float>(0.0f, -20.0f));
            drag(onE4, onE4 + up10);
            expect(take().empty() && live.take().isEmpty(), "nothing while a bar is dragged");
            release(onE4, onE4 + up10);
            expect(take() == std::vector<Asked> {{64, 90}}, "a drag let go: at the velocity the note now has");
            expectEquals(live.take(), String("on 64 ch1 v90"));
            expectEquals(afterAMoment(), String("off 64 ch1"));
            expect(undo.undo() && ! undo.canUndo());

            press(onE4);
            drag(onE4, onE4 + up10);
            expect(lane.keyPressed(esc));
            release(onE4, onE4 + up10);
            expect(take().empty() && live.take().isEmpty(), "a drag given up: nothing");
            press(onE4);
            expect(lane.keyPressed(esc));
            release(onE4, onE4);
            expect(take().empty(), "nor a press given up");
            click(noBar);
            click({10.0f, 20.0f});
            click(onE4, rightButton);
            expect(take().empty() && live.take().isEmpty(), "nor a press where no bar is, or with the menu's button");

            // With Cmd or Shift, as a press on the note: a note that is added is heard, one taken out is not
            click(onG4, withCmd);
            expect(take() == std::vector<Asked> {{67, 1}}, "Cmd adds a note: heard");
            click(onG4, withCmd);
            expect(take().empty(), "Cmd takes it out: not heard");
            click(onC4, withShift);
            click(onC4, withShift);
            expect(take() == std::vector<Asked> {{60, 127}, {60, 127}}, "Shift, which never takes one out");
            live.take();

            // A group: the note of the dragged bar, though it is the others that change; and a drag that
            // changes none
            expect(selected() == Trees {c4, e4});
            press(onC4);
            drag(onC4, onC4 + up10);
            release(onC4, onC4 + up10);
            expect(velocityOf(e4) == 90 && take() == std::vector<Asked> {{60, 127}}, "the note of the dragged bar");
            expect(undo.undo() && ! undo.canUndo());
            press(onE4);
            drag(onE4, onE4 + alongLane);
            release(onE4, onE4 + alongLane);
            expect(take() == std::vector<Asked> {{64, 64}} && ! undo.canUndo(), "a drag along the lane is let go too");
            live.take();
            expectEquals(afterAMoment(), String("off 64 ch1"));

            // A note that went from under the press is not heard
            press(onE4);
            undo.beginNewTransaction();
            verse->getSequence().removeNote(*verse->getSequence().getNoteFor(e4), &undo);
            TestHelpers::flushMessageQueue();
            release(onE4, onE4);
            expect(take().empty(), "a note that is gone");
            expect(undo.undo());
            TestHelpers::flushMessageQueue();

            // Without anyone to sound it, a press ends as it does
            lane.soundNote = nullptr;
            click(onE4);
            expect(selected() == Trees {e4} && live.take().isEmpty());
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
        }

        beginTest("A note added in the editor has the velocity of the bar last dragged and let go: 100 before any, and nothing of it is saved");
        {
            // A double-click on C4's lane at 3.2 s, where Verse has no note, adds one. Its velocity is read,
            // and the note taken away again
            const Point<float> emptyLane {static_cast<float>(labelWidth) + 160.0f, editor.getNoteBounds(noteOf(c4)).getCentreY()};
            const auto addedVelocity = [&] {
                for (const int clicks : {1, 2}) {
                    editor.mouseDown(mouseEventFor(editor, emptyLane, emptyLane, left, clicks));
                    editor.mouseUp(mouseEventFor(editor, emptyLane, emptyLane, left, clicks));
                }
                editor.mouseDoubleClick(mouseEventFor(editor, emptyLane, emptyLane, left, 2));
                TestHelpers::flushMessageQueue();
                const auto added = selected();
                const bool isNew = notes.getNotes().size() == 5 && added.size() == 1 && undo.getUndoDescription() == "Add Note";
                const int velocity = isNew ? velocityOf(added[0]) : -1;
                if (isNew)
                    undo.undo();
                TestHelpers::flushMessageQueue();
                return velocity;
            };
            // What is saved with the project, but for the time of its last change
            const auto savedState = [&] {
                auto state = edit->state.createCopy();
                state.removeProperty(tracktion::IDs::lastSignificantChange, nullptr);
                return state.toXmlString();
            };
            undo.clearUndoHistory();
            const auto saved = savedState();
            view.clipEditorNewNoteVelocity = NoteEdits::defaultVelocity;  // the drags above left theirs
            expectEquals(addedVelocity(), 100, "before any drag of a bar: 100");

            click(onE4);
            click(onG4, withCmd);
            expectEquals(addedVelocity(), 100, "a click on a bar changes nothing of it");
            press(onE4);
            drag(onE4, onE4 + up10);
            expect(lane.keyPressed(esc));
            release(onE4, onE4 + up10);
            expectEquals(addedVelocity(), 100, "nor does a drag given up");
            notes.selectOnly(c4);
            press(onE4, withCmd);
            drag(onE4, onE4 + up10, withCmd);
            release(onE4, onE4 + up10, withCmd);
            expectEquals(addedVelocity(), 100, "nor a drag with Cmd, which changes no velocity");
            expect(! undo.canUndo());

            press(onE4);
            drag(onE4, onE4 + up10);
            expectEquals(view.clipEditorNewNoteVelocity, 100, "not while the bar is dragged");
            release(onE4, onE4 + up10);
            expectEquals(velocityOf(e4), 90);
            expectEquals(view.clipEditorNewNoteVelocity, 90, "a bar dragged and let go: the velocity its note now has");
            expectEquals(addedVelocity(), 90, "which a note added in the editor gets");
            expectEquals(addedVelocity(), 90, "and the next one");
            click(onC4);
            expectEquals(addedVelocity(), 90, "a click on another bar leaves it");

            // Of a group, the note of the dragged bar; and its velocity where the drag could not change it
            notes.selectOnly(c4);
            notes.toggle(e4);
            notes.toggle(g4);
            press(onG4);
            drag(onG4, onG4 + up10);
            release(onG4, onG4 + up10);
            expect(velocityOf(c4) == 127 && velocityOf(e4) == 116 && velocityOf(g4) == 27);
            expectEquals(addedVelocity(), 27, "the dragged bar's note, not the others of the selection");
            click(onC4);
            press(onC4);
            drag(onC4, onC4 + up10);
            release(onC4, onC4 + up10);
            expectEquals(addedVelocity(), 127, "a bar dragged up at the top: its note's velocity, though nothing changed");

            // Undo takes the notes' velocities back, and not this: it is no part of the project
            expect(undo.undo() && undo.undo() && ! undo.canUndo());
            expect(velocities() == std::vector<int> {127, 64, 1, 100});
            expectEquals(addedVelocity(), 127, "Undo leaves it");
            transport.setPosition(1_tp);
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
            expect(savedState() == saved, "nothing of it is in what is saved with the project");
            EditViewState reopened(*edit, selection);
            expectEquals(reopened.clipEditorNewNoteVelocity, NoteEdits::defaultVelocity, "and a view made for the project anew has 100");
            view.clipEditorNewNoteVelocity = NoteEdits::defaultVelocity;
            undo.clearUndoHistory();
        }

        beginTest("After a click on a bar, an arrow key and Delete's command act on the bar's note, as after a click on the note");
        {
            click(onE4);
            expect(! lane.keyPressed(KeyPress(KeyPress::upKey)), "the lane has no use for an arrow key");
            expect(editor.keyPressed(KeyPress(KeyPress::upKey)), "it is the note editor's, which has the keys");
            expectEquals(noteOf(e4).key, 65, "and moves the note of the bar a key up");
            expectEquals(undo.getUndoDescription(), String("Move Notes"));
            expect(undo.undo() && ! undo.canUndo());
            expect(! editor.keyPressed(KeyPress(KeyPress::deleteKey)) && ! lane.keyPressed(KeyPress(KeyPress::deleteKey)),
                   "Delete is neither's: it goes on to its command");
            selection.deleteSelected();  // what the command does
            TestHelpers::flushMessageQueue();
            expect(notes.getNotes().size() == 3 && ! noteOf(e4).state.isValid(), "which deletes the note of the bar");
            expectEquals(undo.getUndoDescription(), String("Delete Notes"));
            expect(undo.undo());
            TestHelpers::flushMessageQueue();
            expect(notes.getNotes().size() == 4 && noteOf(e4).velocity == 64);
            notes.deselectAll();
            undo.clearUndoHistory();
        }

        beginTest("From a press on a bar to its end the view is held, and in playback it then stays where it is");
        {
            expect(! isHeld(), "not before a press");
            press(onE4);
            expect(isHeld(), "by a press on a bar");
            drag(onE4, onE4 + alongLane);
            expect(isHeld(), "through its drag");
            release(onE4, onE4 + alongLane);
            expect(! isHeld(), "let go by the release");
            press(onE4, withCmd);
            expect(isHeld(), "by one with Cmd too");
            release(onE4, onE4, withCmd);
            expect(! isHeld());
            press(onE4);
            expect(lane.keyPressed(esc));
            expect(! isHeld(), "let go by Esc");
            release(onE4, onE4);
            press(onE4, rightButton);
            expect(! isHeld(), "the menu's button holds nothing");
            release(onE4, onE4, rightButton);

            // A lane that goes, or is given other notes or none, with the button down
            for (const int ending : {0, 1, 2}) {
                auto leaving = std::make_unique<VelocityLaneComponent>(view, grid);
                leaving->setLabelWidth(labelWidth);
                leaving->setSize(labelWidth + axisWidth, laneHeight);
                leaving->setNotes(&notes, verse.get());
                TrackNotes others(*track, selection);
                leaving->mouseDown(mouseEventFor(*leaving, onE4, onE4, left));
                expect(isHeld());
                if (ending == 0)
                    leaving.reset();
                else
                    leaving->setNotes(ending == 1 ? &others : nullptr, verse.get());
                expect(! isHeld(), "let go: ending " + String(ending));
                if (leaving != nullptr) {
                    leaving->mouseDrag(mouseEventFor(*leaving, onE4 + alongLane, onE4, left));
                    leaving->mouseUp(mouseEventFor(*leaving, onE4 + alongLane, onE4, left));
                    expect(! snapshotOf(*leaving).getPixelAt(200, 30).isTransparent(), "and it paints");
                    leaving->setNotes(nullptr, nullptr);
                }
            }
            // The same notes around another open clip are no other notes: the press goes on
            notes.selectOnly(c4);
            notes.toggle(e4);
            press(onE4);
            lane.setNotes(&notes, chorus.get());
            expect(isHeld(), "a press outlives another clip of the track being opened");
            release(onE4, onE4);
            expect(selected() == Trees {e4}, "and ends as the click it is");
            lane.setNotes(&notes, verse.get());
            view.clipEditorClip = tracktion::EditItemID();

            // Follow is on: playback keeps the playhead in the view, and brings the view to a playhead that jumps
            transport.setPosition(0_tp);
            transport.play(false);
            expect(zoom.followsPlayback() && zoom.isFollowingPlayhead());
            click(noBar);
            expect(zoom.isFollowingPlayhead(), "a press on no bar leaves the view to the playhead");
            click(onE4);
            expect(! zoom.isFollowingPlayhead() && zoom.isFollowSuspended(), "after one on a bar it is held, as a view scrolled by hand");
            transport.setPosition(1_tp);
            expect(zoom.isFollowingPlayhead(), "until the playhead jumps");
            press(onE4);
            expect(lane.keyPressed(esc));
            expect(! zoom.isFollowingPlayhead() && zoom.isFollowSuspended(), "after a press given up too");
            release(onE4, onE4);
            // Stopped, a press holds nothing: the view follows when playback starts
            transport.stop(false, false);
            click(onE4);
            expect(! zoom.isFollowSuspended());
            zoom.setRange({0_tp, 8_tp});
            transport.setPosition(1_tp);
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
            expect(! undo.canUndo());
        }

        beginTest("Notes and clips that go under a press on a bar leave the lane working");
        {
            // A selected note's bar pressed, and the note gone before the button is let go
            click(onC4);
            click(onE4, withCmd);
            press(onE4);
            undo.beginNewTransaction();
            verse->getSequence().removeNote(*verse->getSequence().getNoteFor(e4), &undo);
            TestHelpers::flushMessageQueue();
            expect(snapshotOf(lane).getPixelAt(labelWidth + 50, laneHeight - 1) != primary, "it paints, without the note's bar");
            release(onE4, onE4);
            expect(selected() == Trees {c4}, "the click selects no note that is not there");
            expect(undo.undo());
            TestHelpers::flushMessageQueue();
            expect(! undo.canUndo(), "and writes nothing");

            // The clip of a pressed bar gone before the button is let go
            const auto chorusID = chorus->itemID;
            press(onA4);
            expect(selected() == Trees {a4});
            undo.beginNewTransaction();
            chorus->removeFromParent();
            TestHelpers::flushMessageQueue();
            release(onA4, onA4);
            expect(selected().empty() && ! lane.barAt(onA4));
            expect(undo.undo());
            TestHelpers::flushMessageQueue();
            chorus = dynamic_cast<tracktion::MidiClip*>(tracktion::findClipForID(*edit, chorusID));  // another object now
            expect(chorus != nullptr);
            click(onA4);
            expect(selected() == Trees {a4}, "the clip back, its note's bar is pressed again");
            view.clipEditorClip = tracktion::EditItemID();
            notes.deselectAll();
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
        }

        beginTest("The lane shows the notes it was given last, and none once their owner has let them go");
        {
            auto* second = edit->insertNewAudioTrack(tracktion::TrackInsertPoint::getEndOfTracks(*edit), nullptr).get();
            tracktion::MidiClip::Ptr bridge = second->insertMIDIClip("Bridge", {2_tp, 4_tp}, nullptr);
            put(*bridge, 62, 1.0, 2.0, 127);  // from 2.5 s: 125 px in
            TestHelpers::flushMessageQueue();
            const int onBridge = labelWidth + 125;
            expect(snapshotOf(lane).getPixelAt(onBridge, 5) != light);

            // Other notes while the first still are
            {
                TrackNotes others(*second, selection);
                lane.setNotes(&others, bridge.get());
                auto image = snapshotOf(lane);
                expect(image.getPixelAt(onBridge, 5) == light && image.getPixelAt(labelWidth, 5) != light,
                       "the lane has the notes it was given last");
                lane.setNotes(editor.getTrackNotes(), verse.get());
                image = snapshotOf(lane);
                expect(image.getPixelAt(onBridge, 5) != light && image.getPixelAt(labelWidth, 5) == light, "and the first again");
            }

            // The editor makes other notes for a clip of another track: its first are gone
            editor.setClip(bridge.get());
            auto image = snapshotOf(lane);
            expectEquals(countOf(image, barsRoom, light), 0, "the notes it had are gone, and it draws no bar");
            lane.setNotes(editor.getTrackNotes(), bridge.get());
            image = snapshotOf(lane);
            expect(image.getPixelAt(onBridge, 5) == light, "given the editor's new notes, it shows Bridge's");
            expect(image.getPixelAt(labelWidth, 5) != light, "and none of the first track's");

            editor.setClip(nullptr);
            expectEquals(countOf(snapshotOf(lane), barsRoom, light), 0, "the editor without a clip: no bar");
            lane.setNotes(nullptr, nullptr);
            expectEquals(countOf(snapshotOf(lane), barsRoom, light), 0);

            editor.setClip(verse.get());
            lane.setNotes(editor.getTrackNotes(), verse.get());
            expect(snapshotOf(lane).getPixelAt(labelWidth, 5) == light, "and the first track's again");
            bridge = nullptr;
            edit->deleteTrack(second);
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();
        }
        editor.onNotesChange = nullptr;
    }
};

static VelocityLaneTests velocityLaneTests;

}  // namespace MoTool::Tests
