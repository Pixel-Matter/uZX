#include "NoteLanes.h"

#include "../common/LookAndFeel.h"
#include "../../models/PsgParameter.h"

#include <cmath>

namespace MoTool {

namespace {

// Every lane, its row and its key, needs a few pixels; when a lane is too short, an octave can still be
// shown down to a few pixels: the line under each C. A name needs about a line of small text: each white
// key's on its key, or, on keys too short, each C's over an octave.
constexpr float minRowHeight = 3.0f, minOctaveHeight = 3.0f, minLabelHeight = 8.0f;

// Right of a piano's black keys, a white key holds its name, C4, at its right end.
constexpr float blackKeyWidth = 22.0f, keyNameGap = 2.0f;
constexpr float laneLabelGap = 3.0f;

/** A key for each lane, `width` long, the black ones `blackKeyWidth`. Shorter black keys make a short
    keyboard: the white keys meet halfway along the black key between them, as on a piano. Black keys as
    long as the white make blocks, each as tall as its lane, as at the edge of a piano roll. Either way
    the groups of two and three black keys tell where C is. Black and white are the lanes' dark and other
    rows under `pattern` in `key`: a piano's, or for blocks, a scale's. */
void paintKeys(Graphics& g, const std::vector<NoteLane>& lanes, const NotesLayout& layout, float width,
               float blackWidth, NoteLanes pattern, const DetectedKey& key, int lineWidth,
               std::optional<int> pressedNote) {
    const auto damage = g.getClipBounds().toFloat();
    const auto isBlack = [&](int note) { return getLaneRow(note, pattern, key) == LaneRow::dark; };
    g.setColour(Colors::Theme::light.withAlpha(0.85f));
    g.fillRect(0.0f, 0.0f, width, layout.height);
    for (const auto& lane : lanes)
        if (lane.note == pressedNote && ! isBlack(lane.note)) {
            // Right of the black keys beside it, to their middles
            const auto yOf = [&](float edge) { return std::round(layout.normToY(edge)); };
            const float half = (lane.hi - lane.lo) * 0.5f;
            const float top = yOf(lane.hi + (isBlack(lane.note + 1) ? half : 0.0f));
            const float bottom = yOf(lane.lo - (isBlack(lane.note - 1) ? half : 0.0f));
            g.setColour(Colors::Theme::primary);
            g.fillRect(0.0f, yOf(lane.hi), width, yOf(lane.lo) - yOf(lane.hi));
            g.fillRect(blackWidth, top, width - blackWidth, bottom - top);
        }
    for (const auto& lane : lanes) {
        // Whole pixels, so neighbouring keys neither overlap nor leave seams.
        const float top = std::round(layout.normToY(lane.hi)), bottom = std::round(layout.normToY(lane.lo));
        if (bottom < damage.getY() || top > damage.getBottom())
            continue;

        if (isBlack(lane.note)) {
            g.setColour(lane.note == pressedNote ? Colors::Theme::primary : Colors::Theme::dark.withAlpha(0.85f));
            g.fillRect(0.0f, top, blackWidth, bottom - top);
            g.setColour(Colors::Theme::dark.withAlpha(0.5f));
            // none past a block
            fillHorizontalLine(g, roundToInt((top + bottom) * 0.5f), blackWidth, width, lineWidth);
        } else if (! isBlack(lane.note - 1)) {  // two white keys, as B|C and E|F on a piano
            g.setColour(Colors::Theme::dark.withAlpha(0.5f));
            fillHorizontalLine(g, roundToInt(bottom), 0.0f, width, lineWidth);
        }
    }
}

constexpr float octaveLabelHeight = 10.0f;

/** Octaves start on C whatever the key: a line under each, as the timeline grid's medium ticks look on
    `background`. Opaque, so the grid under it does not add up to a brighter dot where they cross. */
void paintOctaveLines(Graphics& g, const LaneView& view, const std::vector<NoteLane>& lanes, Colour background) {
    const auto damage = g.getClipBounds().toFloat();
    g.setColour(background.overlaidWith(Colors::Timeline::trackGridTickColors[1]));
    for (const auto& lane : lanes)
        if (lane.note % 12 == 0)
            fillHorizontalLine(g, roundToInt(view.layout.normToY(lane.lo)), damage.getX(), damage.getRight(),
                               view.lineWidth);
}

}  // namespace

LaneRow getLaneRow(int note, NoteLanes lanes, const DetectedKey& key) {
    const int interval = note - static_cast<int>(key.tonic);
    if ((interval % 12 + 12) % 12 == 0)
        return LaneRow::root;
    // By pitch class: the keys ask for the note under their lowest lane's, which is below 0 for note 0
    const bool dark = lanes == NoteLanes::scale ? ! Scale(key.scale).isIntervalInScale(interval)
                                                : MidiMessage::isMidiNoteBlack((note % 12 + 12) % 12);
    return dark ? LaneRow::dark : LaneRow::light;
}

LaneDetail getLaneDetail(float noteHeight) {
    return noteHeight >= minRowHeight                ? LaneDetail::rows
           : noteHeight * 12.0f >= minOctaveHeight ? LaneDetail::octaves
                                                   : LaneDetail::none;
}

NotesLayout makeNotesLayout(Range<float> pitchRange, float height) {
    const float octaves = pitchRange.getLength() * PsgParamType{PsgParamType::TonePeriodA}.getScale().octaves();
    return {pitchRange, height / (octaves * 12.0f), height};
}

std::optional<LaneView> makeLaneView(const std::vector<NoteLane>& lanes, const NotesLayout& layout, int lineWidth) {
    if (lanes.empty())
        return std::nullopt;
    const auto detail = getLaneDetail(layout.noteHeight);
    if (detail == LaneDetail::none)
        return std::nullopt;
    return LaneView{layout, detail, lineWidth};
}

std::optional<LaneView> makeLaneView(const TrackPitchAxis& axis, float height, int lineWidth) {
    return makeLaneView(axis.getLanes(), makeNotesLayout(axis.getPitchRange(), height), lineWidth);
}

void paintNoteLanes(Graphics& g, const LaneView& view, const std::vector<NoteLane>& lanes, NoteLanes mode,
                    const DetectedKey& key, Colour background) {
    const auto& layout = view.layout;
    const auto damage = g.getClipBounds();
    const auto left = static_cast<float>(damage.getX()), right = static_cast<float>(damage.getRight());
    // Overlays, so the finest ticks of the timeline grid, under the lanes, show on every row
    const auto overlay = [](LaneRow row) {
        return row == LaneRow::root ? Colors::Timeline::rootLane : Colors::Timeline::darkLane;
    };

    if (view.detail != LaneDetail::rows) {  // too short to shade: the octave lines alone
        paintOctaveLines(g, view, lanes, background);
        return;
    }
    if (mode == NoteLanes::grid) {  // no rows: the line rows alike are parted by, under every lane
        g.setColour(background.overlaidWith(Colors::Timeline::trackGridTickColors[0]));
        for (const auto& lane : lanes)
            fillHorizontalLine(g, roundToInt(layout.normToY(lane.lo)), left, right, view.lineWidth);
        paintOctaveLines(g, view, lanes, background);
        return;
    }

    std::optional<LaneRow> below;
    for (const auto& lane : lanes) {
        const auto row = getLaneRow(lane.note, mode, key);
        const bool likeBelow = below == row;
        below = row;
        const int top = roundToInt(layout.normToY(lane.hi)), bottom = roundToInt(layout.normToY(lane.lo));
        if (bottom < damage.getY() || top > damage.getBottom())
            continue;
        if (row != LaneRow::light) {
            g.setColour(overlay(row));
            g.fillRect(damage.getX(), top, damage.getWidth(), bottom - top);
        }
        // Rows alike are parted by a line under the upper one, as the keys B and C, or E and F, are; others
        // by their shades. Opaque, the finest ticks' colour on that row: one under it shows no brighter dot.
        if (likeBelow) {
            const auto shade = row == LaneRow::light ? background : background.overlaidWith(overlay(row));
            g.setColour(shade.overlaidWith(Colors::Timeline::trackGridTickColors[0]));
            fillHorizontalLine(g, bottom, left, right, view.lineWidth);
        }
    }
    paintOctaveLines(g, view, lanes, background);
}

void paintNoteKeys(Graphics& g, const LaneView& view, const std::vector<NoteLane>& lanes,
                   const std::optional<DetectedKey>& key, NoteKeys keys, NoteLanes mode, float width,
                   Colour background, std::optional<int> pressedNote) {
    const auto& layout = view.layout;
    const auto damage = g.getClipBounds().toFloat();

    if (view.detail != LaneDetail::rows) {
        // No keys: the octave lines the clips draw at this height go on across the column, and over each,
        // the line under C, its C is named. The key's root, which the clips mark, is not the column's.
        if (mode != NoteLanes::hidden)
            paintOctaveLines(g, view, lanes, background);
        if (layout.noteHeight * 12.0f < minLabelHeight)
            return;
        g.setFont(Font(FontOptions(9.0f)));
        g.setColour(Colors::Theme::light.withAlpha(0.45f));
        for (const auto& lane : lanes) {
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

    // Key Blocks follow Scale lanes while the row's clips share a key, as Live's piano ruler follows its
    // clip's scale: the notes out of it black, its root's the boldest name. Else a piano's keys, C's the boldest.
    const auto scaleKey = keys == NoteKeys::blocks && mode == NoteLanes::scale ? key : std::nullopt;
    const auto pattern = scaleKey ? NoteLanes::scale : NoteLanes::piano;
    const auto patternKey = scaleKey.value_or(DetectedKey {Scale::Tonic::C});
    paintKeys(g, lanes, layout, width, keys == NoteKeys::piano ? blackKeyWidth : width, pattern, patternKey,
              view.lineWidth, pressedNote);
    // A C's name alone would spill over the keys around it, which show where C is anyway.
    if (layout.noteHeight < minLabelHeight)
        return;

    // The white keys are named, each at its key's right end, right of a piano's black keys; the black keys
    // are not. A block's sharp, white in a scale, takes the width a natural's name leaves.
    g.setFont(Font(FontOptions(jmin(11.0f, layout.noteHeight - 2.0f))));
    for (const auto& lane : lanes) {
        const float top = layout.normToY(lane.hi), bottom = layout.normToY(lane.lo);
        const auto row = getLaneRow(lane.note, pattern, patternKey);
        if (bottom < damage.getY() || top > damage.getBottom() || row == LaneRow::dark)
            continue;
        g.setColour(Colors::Theme::dark.withAlpha(row == LaneRow::root ? 0.8f : 0.45f));
        g.drawText(lane.label, Rectangle<float>(0.0f, top, width - keyNameGap, bottom - top),
                   Justification::centredRight, false);
    }
}

std::optional<int> getNoteKeyAt(const LaneView& view, const std::vector<NoteLane>& lanes, NoteKeys keys,
                                Point<float> position) {
    for (const auto& lane : lanes) {
        const float top = std::round(view.layout.normToY(lane.hi)), bottom = std::round(view.layout.normToY(lane.lo));
        if (position.y < top || position.y >= bottom)
            continue;
        if (keys == NoteKeys::piano && position.x >= blackKeyWidth
            && getLaneRow(lane.note, NoteLanes::piano, {Scale::Tonic::C}) == LaneRow::dark)
            return position.y < (top + bottom) * 0.5f ? lane.note + 1 : lane.note - 1;
        return lane.note;
    }
    return std::nullopt;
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

PopupMenu buildNoteLanesMenu(tracktion::Engine& engine) {
    PopupMenu menu;
    const auto current = getNoteLanes(engine);
    const auto add = [&](const String& name, NoteLanes lanes) {
        menu.addItem(name, true, current == lanes, [&engine, lanes] { setNoteLanes(engine, lanes); });
    };
    add("Piano Pattern", NoteLanes::piano);
    add("Scale", NoteLanes::scale);
    add("Grid Only", NoteLanes::grid);
    add("Hidden", NoteLanes::hidden);
    return menu;
}

PopupMenu buildKeysColumnMenu(tracktion::Engine& engine) {
    // Both have a Hidden: each under its name
    PopupMenu menu;
    const auto addSection = [&menu](const String& name, const PopupMenu& items) {
        menu.addSectionHeader(name);
        for (PopupMenu::MenuItemIterator i(items); i.next();)
            menu.addItem(i.getItem());
    };
    addSection("Keys", buildNoteKeysMenu(engine));
    menu.addSeparator();
    addSection("Note Lanes", buildNoteLanesMenu(engine));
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
        fillVerticalLine(g, x, 0.0f, view.layout.height, view.lineWidth);
    }
}

}  // namespace MoTool
