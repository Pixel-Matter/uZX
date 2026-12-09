#include "NoteLanes.h"

#include "../common/LookAndFeel.h"
#include "../../models/PsgParameter.h"

#include <cmath>

namespace MoTool {

namespace {

constexpr auto noteLanesSetting = "showNoteLanes";
constexpr auto pianoKeysSetting = "noteLanesAsPianoKeys";

// A line under every lane needs a few pixels, names about a line of small text. When a single
// lane is too short, one per octave can still be shown, down to a few pixels an octave: the line
// under each C, and the tonic's name. Piano keys need lanes tall enough to tell apart.
constexpr float minLaneHeight = 4.0f, minOctaveHeight = 3.0f, minLabelHeight = 8.0f, minPianoKeyHeight = 4.0f;

// A black key holds a sharp's name, C#4; right of it, a white key holds its own.
constexpr float whiteKeyWidth = 40.0f, blackKeyWidth = 22.0f, keyNameGap = 2.0f;
constexpr float laneLabelGap = 3.0f, laneLabelWidth = 40.0f;

/** A short keyboard, just enough to show the groups of two and three black keys that tell where
    C is. Each lane is one key; white keys meet halfway along the black key between them, as on a
    piano. */
void paintPianoKeys(Graphics& g, const std::vector<NoteLane>& lanes, const NotesLayout& layout) {
    const auto damage = g.getClipBounds().toFloat();
    g.setColour(Colors::Theme::light.withAlpha(0.85f));
    g.fillRect(0.0f, 0.0f, whiteKeyWidth, layout.height);
    for (const auto& lane : lanes) {
        // Whole pixels, so neighbouring keys neither overlap nor leave seams.
        const float top = std::round(layout.normToY(lane.hi)), bottom = std::round(layout.normToY(lane.lo));
        if (bottom < damage.getY() || top > damage.getBottom())
            continue;

        if (MidiMessage::isMidiNoteBlack(lane.note)) {
            g.setColour(Colors::Theme::dark.withAlpha(0.85f));
            g.fillRect(0.0f, top, blackKeyWidth, bottom - top);
            g.setColour(Colors::Theme::dark.withAlpha(0.5f));
            g.drawHorizontalLine(roundToInt((top + bottom) * 0.5f), blackKeyWidth, whiteKeyWidth);
        } else if (lane.note % 12 == 0 || lane.note % 12 == 5) {  // B|C and E|F have no black key between
            g.setColour(Colors::Theme::dark.withAlpha(0.5f));
            g.drawHorizontalLine(roundToInt(bottom), 0.0f, whiteKeyWidth);
        }
    }
}

/** A lane's place among the key's notes: the tonic is degree 0. Without a key, C major's. */
struct KeyDegrees
{
    explicit KeyDegrees(const std::optional<LaneKey>& key)
        : tonic(key ? key->tonic : 0), scale(key ? key->scale : Scale::ScaleType(Scale::ScaleType::IonianOrMajor)) {}

    int of(int note) const { return ((note - tonic) % 12 + 12) % 12; }
    bool isInKey(int note) const { return scale.isIntervalInScale(of(note)); }

    int tonic;
    Scale scale;
};

constexpr float tonicLabelHeight = 10.0f;

}  // namespace

bool areNoteLanesShown(tracktion::Engine& engine) {
    return engine.getPropertyStorage().getPropertiesFile().getBoolValue(noteLanesSetting, true);
}

void setNoteLanesShown(tracktion::Engine& engine, bool shouldShow) {
    engine.getPropertyStorage().getPropertiesFile().setValue(noteLanesSetting, shouldShow);
}

bool arePianoKeysShown(tracktion::Engine& engine) {
    return engine.getPropertyStorage().getPropertiesFile().getBoolValue(pianoKeysSetting, false);
}

void setPianoKeysShown(tracktion::Engine& engine, bool shouldShow) {
    engine.getPropertyStorage().getPropertiesFile().setValue(pianoKeysSetting, shouldShow);
}

int getNoteKeysWidth(tracktion::Engine& engine) {
    return roundToInt(arePianoKeysShown(engine) ? whiteKeyWidth : laneLabelGap + laneLabelWidth);
}

LaneDetail getLaneDetail(float noteHeight) {
    auto level = [noteHeight](float minLane, float minOctave) {
        return noteHeight >= minLane             ? LaneDetail::All
               : noteHeight * 12.0f >= minOctave ? LaneDetail::Tonic
                                                 : LaneDetail::None;
    };
    return {level(minLaneHeight, minOctaveHeight), level(minLabelHeight, minLabelHeight)};
}

NotesLayout makeNotesLayout(Range<float> pitchRange, float height) {
    const float octaves = pitchRange.getLength() * PsgParamType{PsgParamType::TonePeriodA}.getScale().octaves();
    return {pitchRange, height / (octaves * 12.0f), height};
}

std::optional<LaneView> makeLaneView(tracktion::Engine& engine, const TrackPitchAxis& axis, float height) {
    if (! areNoteLanesShown(engine) || axis.getLanes().empty())
        return std::nullopt;
    const auto layout = makeNotesLayout(axis.getPitchRange(), height);
    auto detail = getLaneDetail(layout.noteHeight);
    if (detail.lines == LaneDetail::None)
        return std::nullopt;
    const bool pianoKeys = arePianoKeysShown(engine) && layout.noteHeight >= minPianoKeyHeight;
    // A tonic's name alone would spill over the keys around it, which show where C is anyway.
    if (pianoKeys && detail.labels == LaneDetail::Tonic)
        detail.labels = LaneDetail::None;
    return LaneView{layout, detail, pianoKeys};
}

void paintNoteLanes(Graphics& g, const LaneView& view, const TrackPitchAxis& axis, Colour background) {
    const auto& layout = view.layout;
    const bool hasKey = axis.getKey().has_value();
    const KeyDegrees degrees(axis.getKey());
    const auto damage = g.getClipBounds();
    const auto left = static_cast<float>(damage.getX()), right = static_cast<float>(damage.getRight());
    // As the timeline grid's finest and medium ticks look on the clip
    const auto laneLine = background.overlaidWith(Colors::Timeline::trackGridTickColors[0]);
    const auto octaveLine = background.overlaidWith(Colors::Timeline::trackGridTickColors[1]);

    for (const auto& lane : axis.getLanes()) {
        const int top = roundToInt(layout.normToY(lane.hi)), bottom = roundToInt(layout.normToY(lane.lo));
        if (bottom < damage.getY() || top > damage.getBottom())
            continue;

        if (hasKey && degrees.of(lane.note) == 0 && view.detail.lines == LaneDetail::All) {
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

void paintNoteKeys(Graphics& g, const LaneView& view, const TrackPitchAxis& axis, float width) {
    const auto& layout = view.layout;
    const auto detail = view.detail;
    const bool pianoKeys = view.pianoKeys;
    const KeyDegrees degrees(axis.getKey());
    // The names start right of the black keys, but a black key's own name starts at its left end
    const float labelX = pianoKeys ? blackKeyWidth + keyNameGap : laneLabelGap;
    const auto damage = g.getClipBounds().toFloat();
    if (pianoKeys)
        paintPianoKeys(g, axis.getLanes(), layout);
    if (detail.labels == LaneDetail::None)
        return;

    g.setFont(Font(FontOptions(detail.labels == LaneDetail::All ? jmin(11.0f, layout.noteHeight - 2.0f) : 9.0f)));
    for (const auto& lane : axis.getLanes()) {
        const float top = layout.normToY(lane.hi), bottom = layout.normToY(lane.lo);
        // A tonic label hangs above the lane's bottom boundary and may overflow a short lane.
        if (bottom < damage.getY() || jmin(top, bottom - tonicLabelHeight) > damage.getBottom())
            continue;

        const bool isTonic = degrees.of(lane.note) == 0;
        if (detail.labels == LaneDetail::All) {
            // On the keys only the key's notes are named, each on its own key: light at a black
            // key's left end, dark right of the black keys on a white one.
            if (pianoKeys && ! degrees.isInKey(lane.note))
                continue;
            const bool onBlackKey = pianoKeys && MidiMessage::isMidiNoteBlack(lane.note);
            const float nameX = onBlackKey ? 0.0f : labelX;
            const auto ink = pianoKeys && ! onBlackKey ? Colors::Theme::dark : Colors::Theme::light;
            g.setColour(ink.withAlpha(isTonic ? 0.8f : 0.45f));
            g.drawText(lane.label,
                       Rectangle<float>(nameX, top, width - nameX, bottom - top),
                       Justification::centredLeft,
                       false);
        } else if (isTonic && bottom >= tonicLabelHeight) {  // one cut by the top edge reads as dashes
            g.setColour(Colors::Theme::light.withAlpha(0.45f));
            g.drawText(lane.label,
                       Rectangle<float>(labelX, bottom - tonicLabelHeight, width - labelX, tonicLabelHeight),
                       Justification::bottomLeft,
                       false);
        }
    }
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
