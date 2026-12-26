#include <JuceHeader.h>

#include "ComponentTestHelpers.h"
#include "NoteEditorComponent.h"
#include "VelocityLaneComponent.h"
#include "../common/LookAndFeel.h"
#include "../../models/EditUtilities.h"
#include "../../util/TestHelpers.h"

#include <cmath>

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
        editor.setKeysWidth(labelWidth);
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

        beginTest("It takes the presses on it, and does nothing with them");
        {
            auto& transport = edit->getTransport();
            transport.setPosition(1_tp);
            notes.selectOnly(c4);
            const ModifierKeys left {ModifierKeys::leftButtonModifier};
            holder.setVisible(true);
            // On E4's bar, and where no bar is
            for (const auto point : {Point<int>(labelWidth + 50, 40), Point<int>(labelWidth + 250, 20), Point<int>(10, 20)}) {
                expect(holder.getComponentAt(point.translated(0, editorHeight)) == &lane, "the lane has the press");
                const auto at = point.toFloat();
                for (const int clicks : {1, 2}) {
                    lane.mouseDown(mouseEventFor(lane, at, at, left, clicks));
                    lane.mouseDrag(mouseEventFor(lane, at.translated(0.0f, -20.0f), at, left, clicks));
                    lane.mouseUp(mouseEventFor(lane, at.translated(0.0f, -20.0f), at, left, clicks));
                }
                lane.mouseDoubleClick(mouseEventFor(lane, at, at, left, 2));
            }
            TestHelpers::flushMessageQueue();
            expect(notes.getSelectedNotes() == std::vector<ValueTree> {c4}, "the selection stays");
            expectEquals(static_cast<int>(notes.getNotes().size()), 4, "no note is added or deleted");
            expectEquals(noteOf(e4).velocity, 64, "no velocity changes");
            expectEquals(transport.getPosition().inSeconds(), 1.0, "the playhead stays");
            expect(! undo.canUndo(), "and nothing is written");
            expect(! lane.getWantsKeyboardFocus(), "it wants no keys: the note editor has them");
            notes.deselectAll();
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
