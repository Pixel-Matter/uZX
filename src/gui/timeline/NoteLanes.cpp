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

/** Octaves start on C whatever the key: a line under each, as the timeline grid's medium ticks look on
    `background`. Opaque, so the grid under it does not add up to a brighter dot where they cross. */
void paintOctaveLines(Graphics& g, const LaneView& view, const TrackPitchAxis& axis, Colour background) {
    const auto damage = g.getClipBounds().toFloat();
    g.setColour(background.overlaidWith(Colors::Timeline::trackGridTickColors[1]));
    for (const auto& lane : axis.getLanes())
        if (lane.note % 12 == 0)
            g.drawHorizontalLine(roundToInt(view.layout.normToY(lane.lo)), damage.getX(), damage.getRight());
}

}  // namespace

LaneRow getLaneRow(int note, NoteLanes lanes, const DetectedKey& key) {
    const int interval = note - static_cast<int>(key.tonic);
    if ((interval % 12 + 12) % 12 == 0)
        return LaneRow::root;
    const bool dark = lanes == NoteLanes::scale ? ! Scale(key.getScaleType()).isIntervalInScale(interval)
                                                : MidiMessage::isMidiNoteBlack(note);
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

std::optional<LaneView> makeLaneView(const TrackPitchAxis& axis, float height) {
    if (axis.getLanes().empty())
        return std::nullopt;
    const auto layout = makeNotesLayout(axis.getPitchRange(), height);
    const auto detail = getLaneDetail(layout.noteHeight);
    if (detail == LaneDetail::none)
        return std::nullopt;
    return LaneView{layout, detail};
}

void paintNoteLanes(Graphics& g, const LaneView& view, const TrackPitchAxis& axis, NoteLanes mode,
                    const DetectedKey& key, Colour background) {
    const auto& layout = view.layout;
    const auto damage = g.getClipBounds();
    const auto left = static_cast<float>(damage.getX()), right = static_cast<float>(damage.getRight());
    // Overlays, so the finest ticks of the timeline grid, under the lanes, show on every row
    const auto overlay = [](LaneRow row) {
        return row == LaneRow::root ? Colors::Timeline::rootLane : Colors::Timeline::lightLane;
    };

    std::optional<LaneRow> below;
    for (const auto& lane : axis.getLanes()) {
        const auto row = getLaneRow(lane.note, mode, key);
        const bool likeBelow = below == row;
        below = row;
        const int top = roundToInt(layout.normToY(lane.hi)), bottom = roundToInt(layout.normToY(lane.lo));
        if (bottom < damage.getY() || top > damage.getBottom())
            continue;
        if (view.detail != LaneDetail::rows) {
            // Too short to shade: the root's row alone, a band of a pixel at least, so the key shows at any zoom
            if (row == LaneRow::root) {
                g.setColour(overlay(row));
                g.fillRect(damage.getX(), jmin(top, bottom - 1), damage.getWidth(), jmax(1, bottom - top));
            }
            continue;
        }
        if (row != LaneRow::dark) {
            g.setColour(overlay(row));
            g.fillRect(damage.getX(), top, damage.getWidth(), bottom - top);
        }
        // Rows alike are parted by a line under the upper one, as the keys B and C, or E and F, are; others
        // by their shades. Opaque, the finest ticks' colour on that row: one under it shows no brighter dot.
        if (likeBelow) {
            const auto shade = row == LaneRow::dark ? background : background.overlaidWith(overlay(row));
            g.setColour(shade.overlaidWith(Colors::Timeline::trackGridTickColors[0]));
            g.drawHorizontalLine(bottom, left, right);
        }
    }
    paintOctaveLines(g, view, axis, background);
}

void paintNoteKeys(Graphics& g, const LaneView& view, const TrackPitchAxis& axis, NoteKeys keys, NoteLanes lanes,
                   float width, Colour background) {
    const auto& layout = view.layout;
    const auto damage = g.getClipBounds().toFloat();

    if (view.detail != LaneDetail::rows) {
        // No keys: the octave lines the clips draw at this height go on across the column, and over each,
        // the line under C, its C is named. The key's root, which the clips mark, is not the column's.
        if (lanes != NoteLanes::hidden)
            paintOctaveLines(g, view, axis, background);
        if (layout.noteHeight * 12.0f < minLabelHeight)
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
    if (layout.noteHeight < minLabelHeight)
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

PopupMenu buildNoteLanesMenu(tracktion::Engine& engine) {
    PopupMenu menu;
    const auto current = getNoteLanes(engine);
    const auto add = [&](const String& name, NoteLanes lanes) {
        menu.addItem(name, true, current == lanes, [&engine, lanes] { setNoteLanes(engine, lanes); });
    };
    add("Piano Pattern", NoteLanes::piano);
    add("Scale", NoteLanes::scale);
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
        g.drawVerticalLine(x, 0.0f, view.layout.height);
    }
}

}  // namespace MoTool
