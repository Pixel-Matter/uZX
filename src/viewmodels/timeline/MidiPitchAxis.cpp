#include "MidiPitchAxis.h"

#include <cmath>

namespace MoTool {

namespace {

/** The height of a lane within its limits. One that is no number, as a damaged file may hold, is the default. */
int limitKeyHeight(double keyHeight) {
    return std::isnan(keyHeight) ? MidiPitchAxis::defaultKeyHeight
                                 : roundToInt(jlimit(static_cast<double>(MidiPitchAxis::minKeyHeight),
                                                     static_cast<double>(MidiPitchAxis::maxKeyHeight), keyHeight));
}

/** The bottom key of a view within its limits. A scroll that is no number is the lowest. */
double limitBottomKey(int viewHeight, double bottomKey, int keyHeight) {
    const double highest = jmax(0, MidiPitchAxis::numKeys * keyHeight - viewHeight) / static_cast<double>(keyHeight);
    return std::isfinite(bottomKey) ? jlimit(0.0, highest, bottomKey) : 0.0;
}

}  // namespace

MidiPitchAxis::MidiPitchAxis(int viewHeight, double bottomKey, double keyHeight)
    : viewHeight_(jmax(0, viewHeight))
    , keyHeight_(limitKeyHeight(keyHeight))
    , bottomKey_(limitBottomKey(viewHeight_, bottomKey, keyHeight_)) {}

MidiPitchAxis MidiPitchAxis::centredOn(int viewHeight, int lowestKey, int highestKey, double keyHeight) {
    // Key positions: the lanes end at the top of the highest, and the view spans its height in keys
    const double middle = (lowestKey + highestKey + 1) * 0.5;
    return {viewHeight, middle - jmax(0, viewHeight) / (2.0 * limitKeyHeight(keyHeight)), keyHeight};
}

MidiPitchAxis MidiPitchAxis::scrolledBy(float pixels) const {
    return {viewHeight_, bottomKey_ + static_cast<double>(pixels) / keyHeight_, static_cast<double>(keyHeight_)};
}

MidiPitchAxis MidiPitchAxis::zoomedAround(float y, double keyHeight) const {
    if (limitKeyHeight(keyHeight) == keyHeight_)
        return *this;  // to the bit, however often a wheel's small turns ask
    const double above = static_cast<double>(viewHeight_) - static_cast<double>(y);  // the view's bottom edge
    return {viewHeight_, bottomKey_ + above / keyHeight_ - above / limitKeyHeight(keyHeight), keyHeight};
}

const std::vector<NoteLane>& MidiPitchAxis::getLanes() {
    static const std::vector<NoteLane> lanes = [] {
        std::vector<NoteLane> all;
        all.reserve(numKeys);
        for (int key = 0; key < numKeys; ++key)
            all.push_back({static_cast<float>(key), static_cast<float>(key + 1), key, getNoteName(key)});
        return all;
    }();
    return lanes;
}

int MidiPitchAxis::getBottomPx() const {
    return roundToInt(bottomKey_ * keyHeight_);
}

NotesLayout MidiPitchAxis::makeLayout() const {
    // A view without a height spans a pixel: a range of no length could place no pitch
    const auto height = static_cast<float>(jmax(1, viewHeight_));
    const float bottom = static_cast<float>(getBottomPx()) / keyHeight_;
    return {{bottom, bottom + height / keyHeight_}, static_cast<float>(keyHeight_), height};
}

float MidiPitchAxis::yOfKey(int key) const {
    return static_cast<float>(viewHeight_ + getBottomPx() - (key + 1) * keyHeight_);
}

juce::Range<double> MidiPitchAxis::getKeyRange() const {
    return {bottomKey_, bottomKey_ + static_cast<double>(viewHeight_) / keyHeight_};
}

double MidiPitchAxis::getLaneNumber(float y) const {
    // How far `y` is above the bottom of the lowest key. A lane holds its top edge and not its bottom one
    const double above = static_cast<double>(viewHeight_ + getBottomPx()) - static_cast<double>(y);
    return std::ceil(above / keyHeight_) - 1.0;
}

std::optional<int> MidiPitchAxis::keyAtY(float y) const {
    const double lane = getLaneNumber(y);
    if (! (lane >= NoteEdits::lowestKey && lane <= NoteEdits::highestKey))
        return std::nullopt;
    return static_cast<int>(lane);
}

int MidiPitchAxis::laneAtY(float y) const {
    const double lane = getLaneNumber(y);
    const double furthest = 2.0 * numKeys;
    return std::isnan(lane) ? -static_cast<int>(furthest) : static_cast<int>(jlimit(-furthest, furthest, lane));
}

}  // namespace MoTool
