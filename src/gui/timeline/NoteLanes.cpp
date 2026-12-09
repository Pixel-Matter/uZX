#include "NoteLanes.h"

#include "../common/LookAndFeel.h"
#include "../../models/PsgParameter.h"

#include <cmath>

namespace MoTool {

namespace {

// A line under every lane needs a few pixels, names about a line of small text. When a single
// lane is too short, one per octave can still be shown, down to a few pixels an octave: the line
// under each C, and C's name. Keys need lanes tall enough to tell apart.
constexpr float minLaneHeight = 4.0f, minOctaveHeight = 3.0f, minLabelHeight = 8.0f, minKeyHeight = 4.0f;

// Right of a piano's black keys, a white key holds its name, C4.
constexpr float blackKeyWidth = 22.0f, keyNameGap = 2.0f;
constexpr float laneLabelGap = 3.0f;

/** A key for each lane, `width` long, the black ones `blackKeyWidth`. Shorter black keys make a short
    keyboard: the white keys meet halfway along the black key between them, as on a piano. Black keys as
    long as the white make blocks, each as tall as its lane, as at the edge of a piano roll. Either way
    the groups of two and three black keys tell where C is. */
void paintKeys(Graphics& g, const std::vector<NoteLane>& lanes, const NotesLayout& layout, float width,
               float blackWidth) {
    const auto damage = g.getClipBounds().toFloat();
    g.setColour(Colors::Theme::light.withAlpha(0.85f));
    g.fillRect(0.0f, 0.0f, width, layout.height);
    for (const auto& lane : lanes) {
        // Whole pixels, so neighbouring keys neither overlap nor leave seams.
        const float top = std::round(layout.normToY(lane.hi)), bottom = std::round(layout.normToY(lane.lo));
        if (bottom < damage.getY() || top > damage.getBottom())
            continue;

        if (MidiMessage::isMidiNoteBlack(lane.note)) {
            g.setColour(Colors::Theme::dark.withAlpha(0.85f));
            g.fillRect(0.0f, top, blackWidth, bottom - top);
            g.setColour(Colors::Theme::dark.withAlpha(0.5f));
            g.drawHorizontalLine(roundToInt((top + bottom) * 0.5f), blackWidth, width);  // none past a block
        } else if (lane.note % 12 == 0 || lane.note % 12 == 5) {  // B|C and E|F have no black key between
            g.setColour(Colors::Theme::dark.withAlpha(0.5f));
            g.drawHorizontalLine(roundToInt(bottom), 0.0f, width);
        }
    }
}

constexpr float octaveLabelHeight = 10.0f;

}  // namespace

LaneDetail getLaneDetail(float noteHeight) {
    auto level = [noteHeight](float minLane, float minOctave) {
        return noteHeight >= minLane             ? LaneDetail::All
               : noteHeight * 12.0f >= minOctave ? LaneDetail::Octave
                                                 : LaneDetail::None;
    };
    return {level(minLaneHeight, minOctaveHeight), level(minLabelHeight, minLabelHeight)};
}

NotesLayout makeNotesLayout(Range<float> pitchRange, float height) {
    const float octaves = pitchRange.getLength() * PsgParamType{PsgParamType::TonePeriodA}.getScale().octaves();
    return {pitchRange, height / (octaves * 12.0f), height};
}

std::optional<LaneView> makeLaneView(const TrackPitchAxis& axis, float height) {
    if (axis.getLanes().empty())
        return std::nullopt;
    const auto layout = makeNotesLayout(axis.getPitchRange(), height);
    const auto detail = getLaneDetail(layout.noteHeight);
    if (detail.lines == LaneDetail::None)
        return std::nullopt;
    return LaneView{layout, detail};
}

void paintNoteLanes(Graphics& g, const LaneView& view, const TrackPitchAxis& axis, std::optional<int> tonic,
                    Colour background) {
    const auto& layout = view.layout;
    const auto damage = g.getClipBounds();
    const auto left = static_cast<float>(damage.getX()), right = static_cast<float>(damage.getRight());
    // As the timeline grid's finest and medium ticks look on the clip
    const auto laneLine = background.overlaidWith(Colors::Timeline::trackGridTickColors[0]);
    const auto octaveLine = background.overlaidWith(Colors::Timeline::trackGridTickColors[1]);

    for (const auto& lane : axis.getLanes()) {
        const int top = roundToInt(layout.normToY(lane.hi)), bottom = roundToInt(layout.normToY(lane.lo));
        if (bottom < damage.getY() || top > damage.getBottom())
            continue;

        if (tonic && lane.note % 12 == *tonic && view.detail.lines == LaneDetail::All) {
            // In the lines' colour and on their rows, from the line above to its own: one even stripe,
            // with no soft edge or gap against them. Its own line, an octave's on C, goes over it.
            g.setColour(laneLine);
            g.fillRect(damage.getX(), top, damage.getWidth(), bottom - top + 1);
        }
        // Octaves start on C whatever the key; the lines are opaque, so the timeline grid under them
        // does not add up to a brighter dot where they cross
        const bool octave = lane.note % 12 == 0;
        if (view.detail.lines == LaneDetail::All || octave) {
            g.setColour(octave ? octaveLine : laneLine);
            g.drawHorizontalLine(bottom, left, right);
        }
    }
}

void paintNoteKeys(Graphics& g, const LaneView& view, const TrackPitchAxis& axis, NoteKeys keys, float width,
                   Colour background) {
    const auto& layout = view.layout;
    const auto damage = g.getClipBounds().toFloat();

    if (layout.noteHeight < minKeyHeight) {
        // No keys: the lines the clips draw at this height go on across the column, and on each, the
        // line under C, its C is named.
        paintNoteLanes(g, view, axis, std::nullopt, background);
        if (view.detail.labels == LaneDetail::None)
            return;
        g.setFont(Font(FontOptions(9.0f)));
        g.setColour(Colors::Theme::light.withAlpha(0.45f));
        for (const auto& lane : axis.getLanes()) {
            // The name hangs above the lane's bottom boundary and overflows the lane.
            const Rectangle<float> name(laneLabelGap, layout.normToY(lane.lo) - octaveLabelHeight,
                                        width - laneLabelGap, octaveLabelHeight);
            // One cut by an edge reads as dashes; past the bottom one, its line is out of view too
            if (lane.note % 12 == 0 && name.getY() >= 0.0f && name.getBottom() <= layout.height
                && damage.intersects(name))
                g.drawText(lane.label, name, Justification::bottomLeft, false);
        }
        return;
    }

    paintKeys(g, axis.getLanes(), layout, width, keys == NoteKeys::piano ? blackKeyWidth : width);
    // A C's name alone would spill over the keys around it, which show where C is anyway.
    if (view.detail.labels != LaneDetail::All)
        return;

    // The white keys are named, each on its own key right of a piano's black keys, each C the boldest;
    // the black keys are not. The names say which pitch a key is: the key a note plays in is its clip's.
    constexpr float nameX = blackKeyWidth + keyNameGap;
    g.setFont(Font(FontOptions(jmin(11.0f, layout.noteHeight - 2.0f))));
    for (const auto& lane : axis.getLanes()) {
        const float top = layout.normToY(lane.hi), bottom = layout.normToY(lane.lo);
        if (bottom < damage.getY() || top > damage.getBottom() || MidiMessage::isMidiNoteBlack(lane.note))
            continue;
        g.setColour(Colors::Theme::dark.withAlpha(lane.note % 12 == 0 ? 0.8f : 0.45f));
        g.drawText(lane.label, Rectangle<float>(nameX, top, width - nameX, bottom - top), Justification::centredLeft,
                   false);
    }
}

PopupMenu buildNoteKeysMenu(tracktion::Engine& engine) {
    PopupMenu menu;
    const auto current = getNoteKeys(engine);
    const auto add = [&](const String& name, NoteKeys keys) {
        menu.addItem(name, true, current == keys, [&engine, keys] { setNoteKeys(engine, keys); });
    };
    add("Piano Keys", NoteKeys::piano);
    add("Key Blocks", NoteKeys::blocks);
    add("Hidden", NoteKeys::hidden);
    return menu;
}

PopupMenu buildKeysColumnMenu(tracktion::Engine& engine) {
    auto menu = buildNoteKeysMenu(engine);
    menu.addSeparator();
    menu.addItem("Note Lanes", true, areNoteLanesShown(engine), [&engine] {
        setNoteLanesShown(engine, ! areNoteLanesShown(engine));
    });
    return menu;
}

void paintTicksOverLanes(Graphics& g, const LaneView& view, TimelineGrid& grid, int clipX, Colour background) {
    const auto damage = g.getClipBounds();
    for (const auto& tick : grid.getTicks()) {
        const int x = tick.x - clipX;  // ticks are in the track body's x
        if (tick.level == 0 || tick.level >= Colors::Timeline::trackGridTickColors.size() || x < damage.getX()
            || x >= damage.getRight())
            continue;
        g.setColour(background.overlaidWith(Colors::Timeline::trackGridTickColors[tick.level]));
        g.drawVerticalLine(x, 0.0f, view.layout.height);
    }
}

}  // namespace MoTool
