#include "TrackPitchAxis.h"

#include "../../models/Ids.h"
#include "../../models/PsgClip.h"
#include "../../models/tuning/ProjectTuning.h"
#include "../../plugins/uZX/aychip/AYPlugin.h"

#include <cmath>
#include <map>

namespace MoTool {

/** A grid's notes and their tone periods, continued past the table's ends.

    Tables stop at C1 and B8, but tone periods reach down to the octave below C1 and up to period 8,
    up to a whole octave above B8. The notes continue past both ends by octaves of the outermost
    table octave, with exact (unrounded) periods so they stay even. */
static std::map<int, double> getNotePeriods(const PeriodGrid& grid) {
    const auto toneScale = PsgParamType{PsgParamType::TonePeriodA}.getScale();
    std::map<int, double> periodOf;
    for (const auto& [period, note] : grid)
        periodOf.try_emplace(note, period);
    if (periodOf.empty())
        return periodOf;
    const int lowest = periodOf.begin()->first, highest = periodOf.rbegin()->first;
    for (int note = lowest - 1; note >= 0; --note) {
        auto octaveUp = periodOf.find(note + 12);
        if (octaveUp == periodOf.end() || octaveUp->second * 2.0 > toneScale.end * 2.0)
            break;
        periodOf[note] = octaveUp->second * 2.0;
    }
    for (int note = highest + 1;; ++note) {
        auto octaveDown = periodOf.find(note - 12);
        if (octaveDown == periodOf.end() || octaveDown->second / 2.0 < 4.0)
            break;
        periodOf[note] = octaveDown->second / 2.0;
    }
    return periodOf;
}

/** A note's name with its octave. Composed rather than getMidiNoteName(): notes above B8 go past MIDI note 127. */
static String getNoteName(int note) {
    return MidiMessage::getMidiNoteName(note % 12, true, false, 4) + String(note / 12 - 1);
}

std::pair<String, int> getNearestNote(const PeriodGrid& grid, double tonePeriod) {
    const auto periodOf = getNotePeriods(grid);
    if (periodOf.empty() || tonePeriod <= 0.0)
        return {};
    // A shorter period sounds higher: the cents above a note are those its period is longer by
    int nearest = periodOf.begin()->first;
    double cents = 1200.0 * std::log2(periodOf.begin()->second / tonePeriod);
    for (const auto& [note, period] : periodOf) {
        const double above = 1200.0 * std::log2(period / tonePeriod);
        if (std::abs(above) < std::abs(cents)) {
            nearest = note;
            cents = above;
        }
    }
    return {getNoteName(nearest), roundToInt(cents)};
}

std::vector<NoteLane> makeNoteLanes(const PeriodGrid& grid) {
    // Grid notes by rising pitch, in the normalized space the painter uses, so a lane is
    // centred exactly where a note on that grid period is drawn.
    const auto toneScale = PsgParamType{PsgParamType::TonePeriodA}.getScale();
    std::vector<std::pair<float, int>> notes;
    notes.reserve(grid.size() + 48);
    int lowest = std::numeric_limits<int>::max(), highest = std::numeric_limits<int>::min();
    for (auto it = grid.rbegin(); it != grid.rend(); ++it) {
        notes.emplace_back(toneScale.valueToNormalized(it->first), it->second);
        lowest = jmin(lowest, it->second);
        highest = jmax(highest, it->second);
    }
    if (notes.size() < 2)
        return {};

    // The lanes continue past the table's ends with the notes its octaves continue to
    const auto periodOf = getNotePeriods(grid);
    std::vector<std::pair<float, int>> below, above;
    for (auto note = periodOf.find(lowest - 1); note != periodOf.end(); note = periodOf.find(note->first - 1))
        below.emplace_back(toneScale.valueToNormalized(static_cast<float>(note->second)), note->first);
    for (auto note = periodOf.find(highest + 1); note != periodOf.end(); note = periodOf.find(note->first + 1))
        above.emplace_back(toneScale.valueToNormalized(static_cast<float>(note->second)), note->first);
    notes.insert(notes.begin(), below.rbegin(), below.rend());
    notes.insert(notes.end(), above.begin(), above.end());

    std::vector<NoteLane> lanes;
    lanes.reserve(notes.size());
    for (size_t i = 0; i < notes.size(); ++i) {
        const float centre = notes[i].first;
        // The outermost lanes mirror their inner neighbour's spacing.
        const float below = i > 0 ? notes[i - 1].first : centre - (notes[i + 1].first - centre);
        const float above = i + 1 < notes.size() ? notes[i + 1].first : centre + (centre - notes[i - 1].first);
        const int note = notes[i].second;
        lanes.push_back({ (below + centre) * 0.5f, (centre + above) * 0.5f, note, getNoteName(note) });
    }
    return lanes;
}

std::optional<double> getTrackChipClock(tracktion::Track& track) {
    if (auto* chip = track.pluginList.findFirstPluginOfType<uZX::AYChipPlugin>())
        return chip->staticParams.chipClock.getStoredValue() * uZX::MHz;
    return std::nullopt;
}

//==============================================================================
TrackPitchAxis::TrackPitchAxis(tracktion::Track& track) : track_(&track), editState_(track.edit.state) {
    editState_.addListener(this);
}

TrackPitchAxis::~TrackPitchAxis() {
    editState_.removeListener(this);
}

Range<float> TrackPitchAxis::getPitchRange() const {
    update();
    return pitchRange_;
}

const std::vector<NoteLane>& TrackPitchAxis::getLanes() const {
    update();
    return lanes_;
}

const std::optional<LaneKey>& TrackPitchAxis::getKey() const {
    update();
    return key_;
}

int TrackPitchAxis::getRevision() const {
    update();
    return revision_;
}

void TrackPitchAxis::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property) {
    // What the clips' ranges and tunings are read from: a clip's own properties, on any track, as a tune's
    // clips are detected together; its frames and timers; the tempo its frames are placed at. And what the
    // project's lanes are: its tuning, and the clock of a chip. Not the view's or the transport's state,
    // which change every frame of playback.
    const auto isIn = [&tree](const juce::Identifier& type) {
        return tree.hasType(type) || tree.getParent().hasType(type);
    };
    if (property == uZX::IDs::clock || tree.hasType(tracktion::IDs::TEMPO) || tracktion::Clip::isClipState(tree)
        || (tree == editState_ && Helpers::isProjectTuningProperty(property))
        || isIn(IDs::PSG) || isIn(IDs::TIMERS))
        invalidate();
}

void TrackPitchAxis::invalidate() {
    stale_ = true;
    triggerAsyncUpdate();
}

void TrackPitchAxis::handleAsyncUpdate() {
    update();
    if (std::exchange(notifiedRevision_, revision_) != revision_ && onChange)
        onChange();
}

void TrackPitchAxis::update() const {
    if (! std::exchange(stale_, false))
        return;

    const auto sameKey = [](const PsgClip::Tuning& a, const PsgClip::Tuning& b) {
        const bool same = a.key.tonic.asUnderlying() == b.key.tonic.asUnderlying() && a.key.minor == b.key.minor;
        return a.hasKey == b.hasKey && (! a.hasKey || same);
    };

    std::optional<Range<float>> range;
    const PsgClip::Tuning* clips = nullptr;  // the clips' own tuning, while those that have one agree
    bool agree = true, hasClips = false;
    if (auto* clipTrack = dynamic_cast<tracktion::ClipTrack*>(track_.get()))
        for (auto* clip : clipTrack->getClips())
            if (auto* psg = dynamic_cast<PsgClip*>(clip)) {
                hasClips = true;
                if (psg->hasPitches())
                    range = range ? range->getUnionWith(psg->getPitchRange()) : psg->getPitchRange();
                const auto& tuning = psg->getTuning();
                if (tuning.grid.empty())
                    continue;  // nothing audible and nothing chosen: no say in the row's tuning
                agree = agree && (clips == nullptr || (clips->grid == tuning.grid && sameKey(*clips, tuning)));
                clips = &tuning;
            }

    PeriodGrid grid;
    std::optional<LaneKey> key;
    if (clips != nullptr && agree) {
        grid = clips->grid;
        if (clips->hasKey)
            key = LaneKey {static_cast<int>(clips->key.tonic), clips->key.getScaleType()};
    } else if (hasClips) {
        const auto project = Helpers::getProjectTuning(track_->edit);
        grid = project.makePeriodGrid(getTrackChipClock(*track_).value_or(tuningGridClock));
        key = LaneKey {static_cast<int>(project.tonic), project.getKey().getScaleType()};
    }

    const auto pitchRange = range.value_or(Range<float> {0.0f, 1.0f});
    const auto sameLaneKey = [](const std::optional<LaneKey>& a, const std::optional<LaneKey>& b) {
        return a.has_value() == b.has_value()
               && (! a || (a->tonic == b->tonic && a->scale.asUnderlying() == b->scale.asUnderlying()));
    };
    if (revision_ > 0 && exactlyEqual(pitchRange.getStart(), pitchRange_.getStart())
        && exactlyEqual(pitchRange.getEnd(), pitchRange_.getEnd()) && grid == grid_ && sameLaneKey(key, key_))
        return;

    if (revision_ == 0 || grid != grid_) {
        lanes_ = makeNoteLanes(grid);
        grid_ = std::move(grid);
    }
    pitchRange_ = pitchRange;
    key_ = key;
    ++revision_;
}

}  // namespace MoTool
