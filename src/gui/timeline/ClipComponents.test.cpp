#include <JuceHeader.h>

#include "PsgClipComponent.h"
#include "TimelineGrid.h"
#include "../common/LookAndFeel.h"
#include "../../models/TrackColour.h"
#include "../../util/Oklch.h"
#include "../../formats/psg/PsgData.h"

namespace MoTool::Tests {

class ClipHeaderTests : public juce::UnitTest {
public:
    ClipHeaderTests() : UnitTest("ClipHeader", "MoTool") {}

    void runTest() override {
        beginTest("The legend goes first, then the info, then the warnings; the name keeps 48 px");
        {
            const auto expectFit = [this](int width, size_t items, bool legend) {
                const auto fit = ClipHeader::fit(width, 100, {50, 40}, 67);
                expectEquals((int) fit.items, (int) items, "items at width " + String(width));
                expect(fit.legend == legend, "legend at width " + String(width));
            };
            expectFit(1000, 2, true);
            expectFit(48 + 50 + 40 + 67, 2, true);
            expectFit(48 + 50 + 40 + 67 - 1, 2, false);
            expectFit(48 + 50 + 40, 2, false);
            expectFit(48 + 50 + 40 - 1, 1, false);
            expectFit(48 + 50 - 1, 0, false);
            expectFit(0, 0, false);
            const auto shortName = ClipHeader::fit(20 + 50 + 40 + 67, 20, {50, 40}, 67);
            expect(shortName.items == 2 && shortName.legend, "a short name needs only its own width");
        }

        beginTest("Header text reads at 4.5:1 or more on every clip colour, selected or not");
        {
            // WCAG relative luminance and contrast ratio
            const auto luminance = [](Colour c) {
                const auto linear = [](float x) {
                    return x <= 0.04045f ? x / 12.92f : std::pow((x + 0.055f) / 1.055f, 2.4f);
                };
                return 0.2126f * linear(c.getFloatRed()) + 0.7152f * linear(c.getFloatGreen())
                     + 0.0722f * linear(c.getFloatBlue());
            };
            const auto contrast = [&](Colour a, Colour b) {
                const auto la = luminance(a), lb = luminance(b);
                return (jmax(la, lb) + 0.05f) / (jmin(la, lb) + 0.05f);
            };
            Array<Colour> colours {Colour(0xff0088ff), Colours::yellow, Colours::blue, Colours::red,
                                   Colours::white, Colours::black};  // saved before OKLCH, or chosen by hand
            for (int i = 0; i < 18; ++i)
                colours.add(getTrackColour(i));
            for (const auto colour : colours)
                for (const bool selected : {false, true})
                    expect(contrast(ClipHeader::getFill(colour, selected).overlaidWith(Colors::Theme::dark),
                                    ClipHeader::getFill(colour, selected)) >= 4.5f,
                           colour.toDisplayString(false) + (selected ? " selected" : " unselected"));
        }

        beginTest("An unselected header keeps the clip's colour; selection only lifts its lightness");
        for (int i = 0; i < 18; ++i) {
            const auto colour = getTrackColour(i);
            const auto unselected = Oklch::fromColour(ClipHeader::getFill(colour, false));
            const auto selected = Oklch::fromColour(ClipHeader::getFill(colour, true));
            const auto original = Oklch::fromColour(colour);
            expectWithinAbsoluteError(unselected.L, original.L, 0.005f);
            expectWithinAbsoluteError(unselected.C, original.C, 0.005f);
            expect(selected.L > unselected.L + 0.05f, "selected is lighter");
            // Blues can't keep full chroma that light in sRGB, so they sit on its boundary
            expectWithinAbsoluteError(selected.C, jmin(original.C, Oklch::maxChroma(selected.L, original.H)), 0.005f);
        }

        beginTest("A clip body is its lane's slate, lighter than the lane, more when selected");
        for (const bool trackSelected : {false, true}) {
            const auto lane = Oklch::fromColour(Colors::Timeline::lane(trackSelected));
            const auto body = Oklch::fromColour(ClipComponent::getFill(Colors::Timeline::lane(trackSelected), false));
            const auto selected = Oklch::fromColour(ClipComponent::getFill(Colors::Timeline::lane(trackSelected), true));
            expect(body.L > lane.L + 0.02f && selected.L > body.L + 0.02f);
            expectWithinAbsoluteError(body.C, lane.C, 0.005f);
            expectWithinAbsoluteError(body.H, lane.H, 3.0f);
        }

        auto& engine = *te::Engine::getEngines()[0];
        auto edit = te::Edit::createSingleTrackEdit(engine);
        uZX::PsgData data {{{{uZX::PsgRegType::VolumeA, 12}}}, {50.0, 1}};
        auto clip = PsgClip::insertTo(*te::getAudioTracks(*edit)[0], data,
                                      {{te::TimePosition(), te::TimeDuration::fromSeconds(1.0)}, {}}, "clip");
        te::SelectionManager selection(engine);
        EditViewState view(*edit, selection);

        // The header spans x 0..2000 of a track body showing 1000..1400 of it.
        Component trackBody;
        trackBody.setSize(400, ClipHeader::height);
        PsgClipHeader header(view, clip);
        trackBody.addAndMakeVisible(header);
        header.setBounds(-1000, 0, 2000, ClipHeader::height);
        const auto legendColumns = [&] {
            Image image(Image::ARGB, 2000, ClipHeader::height, true);
            {
                Graphics g(image);
                header.paint(g);
            }
            Range<int> columns;
            for (int x = 0; x < image.getWidth(); ++x)
                if (image.getPixelAt(x, ClipHeader::height / 2) == Colors::PSG::A)
                    columns = columns.isEmpty() ? Range<int>(x, x + 1) : columns.getUnionWith(x);
            return columns;
        };

        beginTest("Studio shows the legend on the selected clip, at the right of the view");
        expect(legendColumns().isEmpty(), "an unselected clip has no legend");
        selection.selectOnly(clip.get());
        const auto columns = legendColumns();
        expect(! columns.isEmpty(), "the selected clip has a legend");
        expect(columns.getStart() > 1300 && columns.getEnd() < 1400, "the legend ends at the view's right edge");

        beginTest("Clicking the header selects the clip and leaves the playhead where it is");
        const auto click = [&] {
            const auto now = Time::getCurrentTime();
            const Point<float> pos {1200.0f, 9.0f};
            header.mouseDown({Desktop::getInstance().getMainMouseSource(), pos, ModifierKeys::leftButtonModifier,
                              MouseInputSource::defaultPressure, MouseInputSource::defaultOrientation,
                              MouseInputSource::defaultRotation, MouseInputSource::defaultTiltX,
                              MouseInputSource::defaultTiltY, &header, &header, now, pos, now, 1, false});
        };
        auto& transport = edit->getTransport();
        transport.setPosition(te::TimePosition::fromSeconds(0.25));
        selection.deselectAll();
        click();
        expect(selection.isSelected(clip.get()));
        expectEquals(transport.getPosition().inSeconds(), 0.25);

        beginTest("Clicking a clip's body moves the playhead and selects nothing");
        {
            TimelineGrid grid(view);
            TrackPitchAxis axis(*clip->getTrack());
            PsgClipComponent body(view, grid, clip, axis);
            body.setBounds(0, 0, 400, 100);
            selection.deselectAll();
            const auto now = Time::getCurrentTime();
            const Point<float> pos {200.0f, 50.0f};
            body.mouseDown({Desktop::getInstance().getMainMouseSource(), pos, ModifierKeys::leftButtonModifier,
                            MouseInputSource::defaultPressure, MouseInputSource::defaultOrientation,
                            MouseInputSource::defaultRotation, MouseInputSource::defaultTiltX,
                            MouseInputSource::defaultTiltY, &body, &body, now, pos, now, 1, false});
            expect(! selection.isSelected(clip.get()), "only the header selects the clip");
            expect(std::abs(transport.getPosition().inSeconds() - grid.playheadTimeAtX(200, {}).inSeconds()) < 1e-9
                       && std::abs(transport.getPosition().inSeconds() - 0.25) > 1e-3,
                   "the playhead moves to the click: " + String(transport.getPosition().inSeconds()));
            transport.setPosition(te::TimePosition::fromSeconds(0.25));
        }

        beginTest("The Player, where clips cannot be selected, always shows the legend");
        selection.deselectAll();
        view.disableClipSelection = true;
        expect(! legendColumns().isEmpty());
        click();
        expect(! selection.isSelected(clip.get()), "the Player selects no clips");
        expectEquals(transport.getPosition().inSeconds(), 0.25, "nor does its header move the playhead");
    }
};

static ClipHeaderTests clipHeaderTests;

//==============================================================================
/** The timeline grid runs under a clip's contents: over its fill, but not over its notes. */
class ClipGridTests : public juce::UnitTest {
public:
    ClipGridTests() : UnitTest("ClipGrid", "MoTool") {}

    void runTest() override {
        beginTest("Grid lines cross a clip's empty part and pass under an opaque note");
        auto& engine = *te::Engine::getEngines()[0];
        auto edit = te::Edit::createSingleTrackEdit(engine);
        edit->tempoSequence.getTimeSig(0)->numerator = 2;  // a bar line mid-view, so ticks of every level show
        // Channel A at full volume, an opaque note, for two seconds of 50 fps frames
        uZX::PsgData data {{}, {50.0, 1}};
        for (int i = 0; i < 100; ++i)
            data.frames.push_back({{uZX::PsgRegType::Mixer, 0x3e}, {uZX::PsgRegType::VolumeA, 15},
                                   {uZX::PsgRegType::TonePeriodFineA, 0x1c}, {uZX::PsgRegType::TonePeriodCoarseA, 1}});
        auto clip = PsgClip::insertTo(*te::getAudioTracks(*edit)[0], data,
                                      {{te::TimePosition(), te::TimeDuration::fromSeconds(2.0)}, {}}, "grid");
        te::SelectionManager selection(engine);
        EditViewState view(*edit, selection);
        view.zoom.setViewWidthPx(1000);
        view.zoom.setRange({te::TimePosition(), te::TimeDuration::fromSeconds(2.0)});  // frames 10 px wide
        TimelineGrid grid(view);
        const auto wereLanes = getNoteLanes(engine);
        setNoteLanes(engine, NoteLanes::hidden);
        TrackPitchAxis axis(*clip->getTrack());
        PsgClipComponent component(view, grid, clip, axis);
        component.setBounds(0, 0, 1000, 200);
        Image image(Image::ARGB, 1000, 200, true);
        {
            Graphics g(image);
            component.paint(g);
        }
        setNoteLanes(engine, wereLanes);

        // A tick clear of its neighbours, so the column right of it shows the clip without the grid
        const auto ticks = grid.getTicks();
        auto tick = std::find_if(ticks.begin(), ticks.end(), [&](const auto& t) {
            return t.x > 0 && t.x < 998 && std::none_of(ticks.begin(), ticks.end(), [&](const auto& o) { return o.x == t.x + 1; });
        });
        expect(tick != ticks.end(), "the view has grid ticks");
        if (tick == ticks.end())
            return;

        int onNote = 0, onFill = 0, gridOverNote = 0, gridOnFill = 0;
        for (int y = 0; y < image.getHeight(); ++y) {
            const auto beside = image.getPixelAt(tick->x + 1, y), at = image.getPixelAt(tick->x, y);
            if (beside == Colors::PSG::A) {
                ++onNote;
                gridOverNote += at != beside;
            } else if (beside.isOpaque()) {
                ++onFill;
                gridOnFill += at != beside;
            }
        }
        expect(onNote > 0 && onFill > 0, "the column crosses the note and the empty clip");
        expectEquals(gridOverNote, 0, "the grid must not be drawn over the note");
        expectEquals(gridOnFill, onFill, "the grid must show on the clip's empty fill");

        beginTest("The finest ticks show through the lanes' rows; where a tick crosses a lane line the brighter shows");
        {
            setNoteLanes(engine, NoteLanes::piano);
            clip->chooseKey({Scale::Tonic(9), Scale::ScaleType::IonianOrMajor});  // A major, for a lighter root row
            component.setBounds(0, 0, 1000, 600);  // tall enough to shade every row
            Image lanes(Image::ARGB, 1000, 600, true);
            {
                Graphics g(lanes);
                component.paint(g);
            }
            setNoteLanes(engine, wereLanes);

            const auto background = component.getBackground();
            const auto tickOn = [](Colour c, size_t level) {
                return c.overlaidWith(Colors::Timeline::trackGridTickColors[level]);
            };
            const auto dark = background.overlaidWith(Colors::Timeline::darkLane), light = background,
                       root = background.overlaidWith(Colors::Timeline::rootLane);
            const auto lightLine = tickOn(light, 0), octaveLine = tickOn(background, 1);
            // Blended by the renderer, not by Colour: a unit or two apart
            const auto nearly = [](Colour a, Colour b) {
                return std::abs(a.getRed() - b.getRed()) <= 2 && std::abs(a.getGreen() - b.getGreen()) <= 2
                    && std::abs(a.getBlue() - b.getBlue()) <= 2;
            };
            const auto hasTick = [&](int x) {
                return std::any_of(ticks.begin(), ticks.end(), [x](const auto& t) { return t.x == x; });
            };
            // The rows and lines, counted in a column without ticks
            int column = 61;
            while (column < 999 && (hasTick(column) || hasTick(column + 1)))
                ++column;
            int lightRows = 0, rootRows = 0, darkRows = 0, lightLines = 0, octaveLines = 0, otherRows = 0;
            for (int y = 0; y < lanes.getHeight(); ++y) {
                const auto c = lanes.getPixelAt(column, y);
                const bool isLight = c == light, isRoot = nearly(c, root), isDark = nearly(c, dark);
                lightRows += isLight;
                rootRows += isRoot;
                darkRows += isDark;
                lightLines += c == lightLine;
                octaveLines += c == octaveLine;
                otherRows += ! isLight && ! isRoot && ! isDark && c != lightLine && c != octaveLine && c != Colors::PSG::A;
            }
            expect(lightRows > darkRows && darkRows > rootRows && rootRows > 2,
                   "seven light rows an octave, five dark and a root: " + String(lightRows) + ", " + String(darkRows)
                       + ", " + String(rootRows));
            expect(lightLines > 0 && octaveLines > 0 && lightLines + octaveLines < 30,
                   "a line between E and F and under each C, none between the others: " + String(lightLines) + ", "
                       + String(octaveLines));
            expectEquals(otherRows, 0, "no row of the lanes blends into its neighbours");

            // Every tick right of the names, with no other tick beside it, against every row and line it crosses
            int blended = 0, hidden = 0;
            size_t levelsSeen = 0;
            for (const auto& tick : ticks) {
                if (tick.x <= 60 || tick.x >= 998 || hasTick(tick.x + 1))
                    continue;
                for (int y = 0; y < lanes.getHeight(); ++y) {
                    const auto beside = lanes.getPixelAt(tick.x + 1, y), at = lanes.getPixelAt(tick.x, y);
                    if (beside == lightLine || beside == octaveLine) {
                        const size_t lineLevel = beside == lightLine ? 0 : 1;
                        blended += at != (tick.level > lineLevel ? tickOn(background, tick.level) : beside);
                    } else if (beside == light || nearly(beside, dark) || nearly(beside, root)) {
                        // The finest under the row's overlay, the others over it
                        const auto overlay = beside == light        ? Colours::transparentBlack
                                             : nearly(beside, dark) ? Colors::Timeline::darkLane
                                                                    : Colors::Timeline::rootLane;
                        const auto expected = tick.level == 0 ? tickOn(background, 0).overlaidWith(overlay)
                                                              : tickOn(background, tick.level);
                        hidden += ! nearly(at, expected);
                    }
                }
                levelsSeen |= size_t(1) << tick.level;
            }
            expect(levelsSeen == 0b111, "ticks of every level cross the lanes");
            expectEquals(hidden, 0, "every tick shows on every row: the finest through it, the others over it");
            expectEquals(blended, 0, "where a tick crosses a lane line, the brighter of the two shows");
        }
    }
};

static ClipGridTests clipGridTests;

}  // namespace MoTool::Tests
