#include "FramesView.h"

#include "../../../chip/PatchPlayer.h"
#include "../../../gui/common/LookAndFeel.h"
#include "../aychip/EnvelopeShape.h"
#include "../midi_effects/NoteFrame.h"
#include "InstrumentLayers.h"

namespace MoTool::uZX {

namespace {

constexpr double testNote = 60.0;

enum class LaneKind { Level, Movement, Switch, Choice };

LaneKind kindOf(size_t lane) {
    const auto& [target, id, name, min, max] = stepLanes[lane];
    return min < 0 ? LaneKind::Movement : max == 1 ? LaneKind::Switch : max == 7 ? LaneKind::Choice : LaneKind::Level;
}

/** What a lane needs. The height that is left is shared as these are, but for the switches. */
int getLeastHeight(LaneKind kind) {
    switch (kind) {
        case LaneKind::Level: return 40;
        case LaneKind::Movement: return 40;
        case LaneKind::Switch: return 12;
        case LaneKind::Choice: return 24;
    }
    jassertfalse;
    return 0;
}

NoteVoice playFrame(const PatchPlayer& player, size_t layer, bool attack) {
    NoteVoice voice;
    voice.pitch = testNote;
    voice.level = 1.0f;
    voice.attack = attack;
    voice.timbre = player.timbre(layer);
    player.render(layer, voice);
    return voice;
}

}  // namespace

//==============================================================================
FramesView::FramesView() {
    setWantsKeyboardFocus(false);
}

FramesView::~FramesView() {
    cancelPendingUpdate();
    instrument_.removeListener(this);
}

void FramesView::show(const ValueTree& instrument, size_t layerNumber) {
    instrument_.removeListener(this);
    instrument_ = instrument;
    layerNumber_ = layerNumber;
    instrument_.addListener(this);
    play();
}

int FramesView::getNeededHeight() {
    int height = rulerHeight;
    for (size_t lane = 0; lane < stepLanes.size(); ++lane)
        height += laneGap + getLeastHeight(kindOf(lane));
    return height;
}

//==============================================================================
ValueTree FramesView::getLayer() const { return InstrumentLayers::getLayer(instrument_, layerNumber_); }

LaneSteps FramesView::getSteps(size_t lane) const { return InstrumentSteps::get(getLayer(), stepLanes[lane]); }

void FramesView::play() {
    frames_ = {};
    const auto patch = instrument_.isValid() ? InstrumentLayers::compilePatch(instrument_) : ChipPatch();
    if (layerNumber_ < patch.numLayers) {
        // The layer as its knobs set it, which what moves its pitches is measured from
        auto still = patch;
        still.numRoutes = 0;
        still.layers[layerNumber_].envelope.on = true;
        PatchPlayer player;
        player.noteOn(still, noteFrameRate);
        player.nextFrame();
        const auto rest = playFrame(player, layerNumber_, true);

        player.reset();
        player.noteOn(patch, noteFrameRate);
        for (int i = 0; i < numFrames; ++i) {
            if (i == keyUp_)
                player.noteOff();
            player.nextFrame();
            if (i > 0 && player.isFinished(layerNumber_))
                break;
            const auto voice = playFrame(player, layerNumber_, i == 0);
            const auto& timbre = voice.timbre;
            const bool pitched = timbre.tone || timbre.drivesEnvelope;
            auto& frame = frames_[(size_t) i];
            frame.sounds = true;
            for (size_t lane = 0; lane < stepLanes.size(); ++lane) {
                const auto set = [&](float value, bool heard) {
                    frame.values[lane] = value;
                    frame.heard[lane] = heard;
                };
                switch (stepLanes[lane].target) {
                    case PatchTarget::LayerLevel:
                        // An envelope sounds at its own level
                        set(std::nearbyint(voice.level * (float) Steps::fullLevel), (timbre.tone || timbre.noise) && ! timbre.envelope);
                        break;
                    case PatchTarget::LayerPitch:
                    case PatchTarget::InstrumentPitch: set((float) (voice.pitch - rest.pitch), pitched); break;
                    case PatchTarget::ToneOn: set(timbre.tone ? 1.0f : 0.0f, timbre.tone); break;
                    case PatchTarget::NoiseOn: set(timbre.noise ? 1.0f : 0.0f, timbre.noise); break;
                    case PatchTarget::NoisePitch: set(timbre.noisePitch - rest.timbre.noisePitch, timbre.noise); break;
                    case PatchTarget::EnvelopeOn: set(timbre.envelope ? 1.0f : 0.0f, timbre.envelope); break;
                    case PatchTarget::EnvelopePitch:
                        set(timbre.envelope ? (float) (voice.pitch + voice.envelopeOffset - rest.pitch - rest.envelopeOffset) : 0.0f,
                            timbre.envelope);
                        break;
                    case PatchTarget::EnvelopeShape: set((float) timbre.envelopeShape, timbre.envelope); break;
                }
            }
        }
    }

    for (size_t lane = 0; lane < stepLanes.size(); ++lane) {
        float most = 0.0f;
        for (const auto& frame : frames_)
            most = jmax(most, std::abs(frame.values[lane]));
        for (int value : getSteps(lane).values)
            most = jmax(most, (float) std::abs(value));
        ranges_[lane] = most <= 12.5f ? 12 : most <= 24.5f ? 24 : 48;
    }
    repaint();
}

std::optional<float> FramesView::getPlayed(size_t lane, int frame) const {
    const auto& played = frames_[(size_t) frame];
    return played.sounds ? std::optional(played.values[lane]) : std::nullopt;
}

void FramesView::setKeyUp(int frame) {
    frame = jlimit(1, numFrames, frame);
    if (std::exchange(keyUp_, frame) != frame)
        play();
}

//==============================================================================
void FramesView::resized() {
    auto area = getLocalBounds().withTrimmedTop(rulerHeight);
    int growing = 0;
    for (size_t lane = 0; lane < stepLanes.size(); ++lane)
        growing += kindOf(lane) == LaneKind::Switch ? 0 : getLeastHeight(kindOf(lane));
    const int spare = jmax(0, getHeight() - getNeededHeight());
    for (size_t lane = 0; lane < stepLanes.size(); ++lane) {
        area.removeFromTop(laneGap);
        const int least = getLeastHeight(kindOf(lane));
        const int more = kindOf(lane) == LaneKind::Switch ? 0 : spare * least / growing;
        lanes_[lane] = area.removeFromTop(least + more).withTrimmedLeft(labelWidth);
    }
}

Rectangle<int> FramesView::getCell(size_t lane, int frame) const {
    const auto area = getLaneArea(lane);
    return {area.getX() + frame * frameWidth, area.getY(), frameWidth, area.getHeight()};
}

std::optional<size_t> FramesView::laneAt(int y) const {
    for (size_t lane = 0; lane < stepLanes.size(); ++lane)
        if (y >= getLaneArea(lane).getY() && y < getLaneArea(lane).getBottom())
            return lane;
    return {};
}

int FramesView::frameAt(float x) {
    return jlimit(0, numFrames - 1, (int) std::floor((x - (float) labelWidth) / (float) frameWidth));
}

float FramesView::yOf(size_t lane, float value) const {
    const auto area = getLaneArea(lane).toFloat();
    const auto& [target, id, name, min, max] = stepLanes[lane];
    if (min < 0)
        return jlimit(area.getY(), area.getBottom(), area.getCentreY() - value / (float) ranges_[lane] * area.getHeight() * 0.5f);
    return area.getBottom() - value / (float) max * area.getHeight();
}

String FramesView::describe(size_t lane, float value) {
    switch (kindOf(lane)) {
        case LaneKind::Level: return String((int) value);
        case LaneKind::Switch: return value > 0.0f ? "On" : "Off";
        case LaneKind::Choice: return EnvelopeShape::getShortLabels()[(size_t) value].data();
        case LaneKind::Movement: break;
    }
    const auto rounded = String(std::abs(value), std::abs(value - std::round(value)) < 0.05f ? 0 : 1);
    return (value > 0.0f ? "+" : value < 0.0f ? String::fromUTF8("−") : String()) + rounded;
}

//==============================================================================
void FramesView::paint(Graphics& g) {
    g.setFont(Fonts::ui(Fonts::caption));
    for (size_t lane = 0; lane < stepLanes.size(); ++lane)
        paintLane(g, lane);
    paintRuler(g);
}

void FramesView::paintRuler(Graphics& g) const {
    for (int frame = 0; frame < numFrames; frame += 8) {
        g.setColour(Colors::Theme::textSecondary);
        g.drawText(String(frame), labelWidth + frame * frameWidth + 5, 0, 24, rulerHeight, Justification::centredLeft, false);
    }
    // The key is let go
    const int x = labelWidth + keyUp_ * frameWidth;
    g.setColour(Colors::Theme::highlight);
    fillVerticalLine(g, jmin(x, getWidth() - 1), (float) rulerHeight, (float) getLaneArea(stepLanes.size() - 1).getBottom());
    Path mark;
    mark.addTriangle((float) x - 4.0f, (float) rulerHeight - 6.0f, (float) x + 4.0f, (float) rulerHeight - 6.0f, (float) x, (float) rulerHeight);
    g.fillPath(mark);
}

void FramesView::paintLane(Graphics& g, size_t lane) const {
    const auto area = getLaneArea(lane);
    const auto kind = kindOf(lane);
    const auto steps = getSteps(lane);
    const bool hovered = hover_.has_value() && hover_->y == (int) lane;

    auto label = area.withX(0).withWidth(labelWidth - Space::tight);
    g.setColour(steps.values.empty() ? Colors::Theme::textSecondary : Colors::Theme::textPrimary);
    g.drawText(stepLanes[lane].name, label, Justification::centredLeft, false);
    const int hoveredStep = hovered ? hover_->x / steps.framesPerStep : 0;
    if (hovered) {
        // The step under the pointer, or what is played there
        const bool isStep = hoveredStep < (int) steps.values.size();
        const auto value = isStep ? std::optional((float) steps.values[(size_t) hoveredStep]) : getPlayed(lane, hover_->x);
        if (value.has_value())
            g.drawText(describe(lane, *value), label, Justification::centredRight, false);
    }

    g.setColour(Colors::Theme::background);
    g.fillRect(area);
    g.setColour(Colors::Theme::backgroundAlt);
    for (int frame = 8; frame < numFrames; frame += 8)
        g.fillRect(area.getX() + frame * frameWidth, area.getY(), 1, area.getHeight());
    if (kind == LaneKind::Movement)
        g.fillRect(area.getX(), area.getCentreY(), area.getWidth(), 1);

    if (steps.loopEnd > steps.loopStart) {
        const int left = area.getX() + steps.loopStart * steps.framesPerStep * frameWidth;
        const int right = area.getX() + steps.loopEnd * steps.framesPerStep * frameWidth;
        const auto loop = Rectangle<int>(left, area.getY(), right - left, area.getHeight()).getIntersection(area);
        g.setColour(Colors::Theme::primary.withAlpha(0.15f));
        g.fillRect(loop);
        g.setColour(Colors::Timeline::loopEndOn);
        g.fillRect(loop.withWidth(1));
        if (right <= area.getRight())
            g.fillRect(loop.withLeft(loop.getRight() - 1));
    }

    const float choiceHeight = (float) area.getHeight() / 8.0f;
    const auto barOf = [&](float value, float x, float width) -> Rectangle<float> {
        switch (kind) {
            case LaneKind::Switch: return value > 0.0f ? Rectangle<float>(x, (float) area.getY() + 2.0f, width, (float) area.getHeight() - 4.0f)
                                                       : Rectangle<float>();
            case LaneKind::Choice: return {x, (float) area.getBottom() - (value + 1.0f) * choiceHeight, width, choiceHeight};
            default: break;
        }
        const float from = yOf(lane, 0.0f), to = yOf(lane, value);
        return Rectangle<float>::leftTopRightBottom(x, jmin(from, to), x + width, jmax(from, to));
    };

    for (int i = 0; i < numFrames; ++i) {
        const auto& frame = frames_[(size_t) i];
        if (! frame.sounds)
            continue;
        g.setColour(Colors::Theme::primary.withAlpha(frame.heard[lane] ? 0.75f : 0.25f));
        g.fillRect(barOf(frame.values[lane], (float) getCell(lane, i).getX(), (float) frameWidth - 1.0f));
    }

    // The steps, by their number: from a loop's end on, not where they are played
    for (size_t i = 0; i < steps.values.size(); ++i) {
        const auto x = (float) (area.getX() + (int) i * steps.framesPerStep * frameWidth);
        const auto width = jmin((float) (steps.framesPerStep * frameWidth), (float) area.getRight() - x) - 1.0f;
        if (width <= 0.0f)
            break;
        const auto value = (float) steps.values[i];
        const auto y = kind == LaneKind::Switch ? (value > 0.0f ? (float) area.getY() : (float) area.getBottom() - 2.0f)
                     : kind == LaneKind::Choice ? (float) area.getBottom() - (value + 0.5f) * choiceHeight - 1.0f
                                                : jlimit((float) area.getY(), (float) area.getBottom() - 2.0f, yOf(lane, value) - 1.0f);
        g.setColour(hovered && (int) i == hoveredStep ? Colors::Theme::highlight : Colors::Theme::textPrimary);
        g.fillRect(x, y, width, 2.0f);
    }
}

//==============================================================================
void FramesView::setHover(std::optional<Point<int>> hover) {
    if (std::exchange(hover_, hover) != hover)
        repaint();
}

void FramesView::mouseMove(const MouseEvent& e) {
    const auto lane = laneAt(e.y);
    setHover(lane.has_value() && e.x >= labelWidth ? std::optional(Point<int>(frameAt(e.position.x), (int) *lane)) : std::nullopt);
}

void FramesView::mouseExit(const MouseEvent&) { setHover({}); }

void FramesView::mouseDown(const MouseEvent& e) {
    if (e.y < rulerHeight)
        setKeyUp(frameAt(e.position.x));
}

void FramesView::mouseDrag(const MouseEvent& e) {
    if (e.getMouseDownY() < rulerHeight)
        setKeyUp(frameAt(e.position.x));
}

String FramesView::getTooltip() {
    const auto at = getMouseXYRelative();
    if (at.y < rulerHeight)
        return "Frames of a test note, 50 a second. Drag to move the frame its key is let go in";
    return {};
}

}  // namespace MoTool::uZX
