#include "FramesView.h"

#include "../../../chip/PatchPlayer.h"
#include "../../../gui/common/EnvelopeShapes.h"
#include "../../../gui/common/LookAndFeel.h"
#include "../aychip/EnvelopeShape.h"
#include "../midi_effects/NoteFrame.h"
#include "InstrumentLayers.h"

namespace MoTool::uZX {

namespace {

constexpr double testNote = 60.0;

enum class LaneKind { Level, Movement, Switch, Choice, Place };

LaneKind kindOf(size_t lane) {
    const auto& [target, id, name, min, max] = stepLanes[lane];
    return min < 0    ? LaneKind::Movement
           : max == 1 ? LaneKind::Switch
           : max == 7 ? LaneKind::Choice
           : max == 3 ? LaneKind::Place
                      : LaneKind::Level;
}

/** What a lane needs. The height that is left is shared as these are, but for the switches. */
int getLeastHeight(LaneKind kind) {
    switch (kind) {
        case LaneKind::Level: return 36;
        case LaneKind::Movement: return 36;
        case LaneKind::Switch: return 12;
        case LaneKind::Choice: return 24;
        case LaneKind::Place: return 20;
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
FramesView::FramesView(UndoManager& undo) : undo_(undo) {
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
    stroke_.reset();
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
        layer_ = patch.layers[layerNumber_];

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
                    case PatchTarget::LayerPitch: set((float) (voice.pitch - rest.pitch), pitched); break;
                    case PatchTarget::ToneOn: set(timbre.tone ? 1.0f : 0.0f, timbre.tone); break;
                    case PatchTarget::NoiseOn: set(timbre.noise ? 1.0f : 0.0f, timbre.noise); break;
                    case PatchTarget::NoisePitch: set(timbre.noisePitch - rest.timbre.noisePitch, timbre.noise); break;
                    case PatchTarget::EnvelopeOn: set(timbre.envelope ? 1.0f : 0.0f, timbre.envelope); break;
                    case PatchTarget::EnvelopePitch:
                        set(timbre.envelope ? (float) (voice.pitch + voice.envelopeOffset - rest.pitch - rest.envelopeOffset) : 0.0f,
                            timbre.envelope);
                        break;
                    case PatchTarget::EnvelopeShape: set((float) timbre.envelopeShape, timbre.envelope); break;
                    case PatchTarget::LayerPan:
                        set(voice.pan ? 1.0f + 2.0f * *voice.pan : (float) LayerPanEnum::Any,
                            voice.pan && (timbre.tone || timbre.noise || timbre.envelope));
                        break;
                    default: jassertfalse; break;  // no steps move it
                }
            }
        }
    }

    for (size_t lane = 0; lane < stepLanes.size(); ++lane) {
        if (stroke_.has_value() && stroke_->lane == lane)
            continue;  // the scale stays under a pointer that draws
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

std::optional<size_t> FramesView::laneAt(float y) const {
    for (size_t lane = 0; lane < stepLanes.size(); ++lane)
        if (y >= (float) getLaneArea(lane).getY() && y < (float) getLaneArea(lane).getBottom())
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
    if (kindOf(lane) == LaneKind::Place)  // the middle of its row, and the lane's bottom for none
        return area.getBottom() - jmax(0.0f, value - 0.5f) / (float) max * area.getHeight();
    return area.getBottom() - value / (float) max * area.getHeight();
}

int FramesView::valueAt(size_t lane, float y) const {
    const auto area = getLaneArea(lane).toFloat();
    const auto& [target, id, name, min, max] = stepLanes[lane];
    const float up = (area.getBottom() - y) / area.getHeight();  // 0 at the bottom, 1 at the top
    const auto kind = kindOf(lane);
    if (kind == LaneKind::Place)  // no row is for none
        return jlimit(min + 1, max, min + 1 + (int) std::floor(up * (float) max));
    const float value = min < 0                    ? (up - 0.5f) * 2.0f * (float) ranges_[lane]
                      : kind == LaneKind::Choice ? std::floor(up * (float) (max + 1))
                                                 : up * (float) max;
    return jlimit(min, max, roundToInt(value));
}

String FramesView::describe(size_t lane, float value) {
    switch (kindOf(lane)) {
        case LaneKind::Level: return String((int) value);
        case LaneKind::Switch: return value > 0.0f ? "On" : "Off";
        case LaneKind::Choice: return EnvelopeShape::getLongLabels()[(size_t) value].data();
        case LaneKind::Place: return String::fromUTF8(LayerPanEnum::labels[(size_t) value].data());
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
    g.setColour(Colors::Theme::textSecondary);
    const auto write = [&](const String& text, int frame, int width) {
        g.drawText(text, labelWidth + frame * frameWidth + 5, 0, width, rulerHeight, Justification::centredLeft, false);
    };
    for (int frame = 0; frame < keyUp_; frame += 8)
        write(String(frame), frame, 24);
    if ((numFrames - keyUp_) * frameWidth >= 48)
        write("Release", keyUp_, 44);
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

    // The lane's name, or in its place the step under the pointer, or what is played there
    auto label = area.withX(0).withWidth(labelWidth - Space::tight);
    std::optional<float> value;
    if (hovered) {
        const auto step = InstrumentSteps::stepAt(steps, hover_->x, keyUp_);
        value = step.has_value() ? std::optional((float) steps.values[(size_t) *step]) : getPlayed(lane, hover_->x);
    }
    if (value.has_value() && kind == LaneKind::Choice) {
        drawEnvelopeShape(g, (EnvelopeShapeEnum::Enum) *value, label.removeFromRight(16).withSizeKeepingCentre(16, 8).toFloat(),
                          Colors::Theme::textPrimary);
    } else {
        g.setColour(value.has_value() || ! steps.values.empty() ? Colors::Theme::textPrimary : Colors::Theme::textSecondary);
        g.drawText(value.has_value() ? describe(lane, *value) : String(stepLanes[lane].name), label, Justification::centredRight, false);
    }

    g.setColour(Colors::Theme::background);
    g.fillRect(area);
    g.setColour(Colors::Theme::highlight.withAlpha(0.08f));
    g.fillRect(area.withLeft(area.getX() + keyUp_ * frameWidth));
    g.setColour(Colors::Theme::backgroundAlt);
    for (int frame = 8; frame < numFrames; frame += 8)
        g.fillRect(area.getX() + frame * frameWidth, area.getY(), 1, area.getHeight());
    if (kind == LaneKind::Movement)
        g.fillRect(area.getX(), area.getCentreY(), area.getWidth(), 1);

    if (steps.loops() && ! steps.holds()) {
        const auto held = steps.hasRelease() ? area.withWidth(keyUp_ * frameWidth) : area;
        const int left = area.getX() + steps.loopStart * steps.framesPerStep * frameWidth;
        const int right = area.getX() + steps.loopEnd * steps.framesPerStep * frameWidth;
        const auto loop = Rectangle<int>(left, area.getY(), right - left, area.getHeight()).getIntersection(held);
        g.setColour(Colors::Theme::primary.withAlpha(0.15f));
        g.fillRect(loop);
        g.setColour(Colors::Timeline::loopEndOn);
        g.fillRect(loop.withWidth(jmin(1, loop.getWidth())));
        if (right <= held.getRight())
            g.fillRect(loop.withLeft(loop.getRight() - 1));
    }

    if (kind == LaneKind::Choice) {
        paintShapes(g, lane, steps);
        return;
    }
    const auto barOf = [&](float value, float x, float width) -> Rectangle<float> {
        if (kind == LaneKind::Switch)
            return value > 0.0f ? Rectangle<float>(x, (float) area.getY() + 2.0f, width, (float) area.getHeight() - 4.0f) : Rectangle<float>();
        if (kind == LaneKind::Place) {
            const float height = (float) area.getHeight() / (float) stepLanes[lane].max;
            return value > 0.0f ? Rectangle<float>(x, yOf(lane, value) - 0.5f * height, width, height) : Rectangle<float>();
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

    paintSteps(g, lane, steps);
}

void FramesView::paintShapes(Graphics& g, size_t lane, const LaneSteps& steps) const {
    const auto area = getLaneArea(lane).toFloat();
    const auto hovered = hover_.has_value() && hover_->y == (int) lane
                           ? InstrumentSteps::stepAt(steps, hover_->x, keyUp_) : std::nullopt;
    // As in the other lanes: light where a step is drawn, grey where one repeats or stays
    const auto colourOf = [&](int frame) {
        if (steps.values.empty())
            return Colors::Theme::primary.withAlpha(frames_[(size_t) frame].heard[lane] ? 1.0f : 0.25f);
        const auto step = InstrumentSteps::stepAt(steps, frame, keyUp_);
        const bool inRelease = steps.hasRelease() && frame >= keyUp_;
        return ! step.has_value() || (! inRelease && *step != frame / steps.framesPerStep) ? Colors::Theme::textDisabled
             : step == hovered                                                             ? Colors::Theme::highlight
                                                                                           : Colors::Theme::textPrimary;
    };
    /** The end of the frames from one on that have the same of something. */
    const auto endOf = [](int from, int end, const auto& of) {
        int to = from + 1;
        while (to < end && of(to) == of(from))
            ++to;
        return to;
    };
    const auto shapeOf = [&](int frame) { return frames_[(size_t) frame].sounds ? (int) frames_[(size_t) frame].values[lane] : -1; };
    const auto across = [&](int from, int to) {
        return area.withX(area.getX() + (float) (from * frameWidth)).withWidth((float) ((to - from) * frameWidth));
    };
    for (int from = 0, to = 0; from < numFrames; from = to) {
        to = endOf(from, numFrames, shapeOf);
        if (shapeOf(from) < 0)
            continue;
        for (int part = from, end = 0; part < to; part = end) {
            end = endOf(part, to, colourOf);
            Graphics::ScopedSaveState state(g);
            g.reduceClipRegion(across(part, end).toNearestInt());
            drawEnvelopeShape(g, (EnvelopeShapeEnum::Enum) shapeOf(from), across(from, to).reduced(0.5f, 4.0f), colourOf(part),
                              jmax(1, (to - from) / 2));
        }
    }
}

void FramesView::paintSteps(Graphics& g, size_t lane, const LaneSteps& steps) const {
    if (steps.values.empty())
        return;
    const auto area = getLaneArea(lane);
    const auto kind = kindOf(lane);
    const auto hovered = hover_.has_value() && hover_->y == (int) lane
                           ? InstrumentSteps::stepAt(steps, hover_->x, keyUp_) : std::nullopt;
    const int length = steps.framesPerStep;
    for (int frame = 0, end = 0; frame < numFrames; frame = end) {
        // To the end of the step, which the release cuts short
        const bool inRelease = steps.hasRelease() && frame >= keyUp_;
        const int start = inRelease ? keyUp_ : 0;
        end = start + ((frame - start) / length + 1) * length;
        end = jmin(end, numFrames, steps.hasRelease() && ! inRelease ? keyUp_ : numFrames);

        // A step where it is drawn, and paler what it leads to: the loop again, or the last one that stays
        const auto step = InstrumentSteps::stepAt(steps, frame, keyUp_);
        const bool isRepeat = ! step.has_value() || (! inRelease && *step != frame / length);
        if (isRepeat && (! frames_[(size_t) frame].sounds || (! step.has_value() && steps.addUp)))
            continue;
        const auto value = (float) (step.has_value() ? steps.values[(size_t) *step] : steps.values.back());
        const auto y = kind == LaneKind::Switch ? (value > 0.0f ? (float) area.getY() : (float) area.getBottom() - 2.0f)
                                                : jlimit((float) area.getY(), (float) area.getBottom() - 2.0f, yOf(lane, value) - 1.0f);
        g.setColour(step.has_value() && step == hovered ? Colors::Theme::highlight
                    : isRepeat ? Colors::Theme::textDisabled : Colors::Theme::textPrimary);
        g.fillRect((float) (area.getX() + frame * frameWidth), y, (float) ((end - frame) * frameWidth) - 1.0f, 2.0f);
    }
}

//==============================================================================
void FramesView::setHover(std::optional<Point<int>> hover) {
    if (std::exchange(hover_, hover) != hover)
        repaint();
}

void FramesView::mouseMove(const MouseEvent& e) {
    const auto lane = laneAt(e.position.y);
    setHover(lane.has_value() && e.x >= labelWidth ? std::optional(Point<int>(frameAt(e.position.x), (int) *lane)) : std::nullopt);
}

void FramesView::mouseExit(const MouseEvent&) { setHover({}); }

void FramesView::mouseDown(const MouseEvent& e) {
    if (e.y < rulerHeight) {
        setKeyUp(frameAt(e.position.x));
        return;
    }
    const auto lane = laneAt(e.position.y);
    if (! lane.has_value() || ! getLayer().isValid())
        return;
    const int frame = frameAt(e.position.x);
    if (e.mods.isPopupMenu()) {
        showMenu(makeMenu(*lane, frame));
        return;
    }
    if (e.x < labelWidth)
        return;
    stroke_ = Stroke {*lane, e.position, {}};
    const auto steps = getSteps(*lane);
    const auto step = InstrumentSteps::stepAt(steps, frame, keyUp_);
    if (kindOf(*lane) == LaneKind::Place && step.has_value() && steps.values[(size_t) *step] == valueAt(*lane, e.position.y)) {
        // A press on the place a step has takes it away, and a drag does from the others
        stroke_->painted = (int) LayerPanEnum::Any;
    } else if (kindOf(*lane) == LaneKind::Switch) {
        // The press switches its step, and a drag gives the others the same
        const int value = step.has_value()        ? steps.values[(size_t) *step]
                          : steps.values.empty() ? getValueWithout(*lane)
                                                 : steps.values.back();
        stroke_->painted = value > 0 ? 0 : 1;
    }
    undo_.beginNewTransaction("Draw Steps");
    drawTo(e.position);
}

void FramesView::mouseDrag(const MouseEvent& e) {
    if (stroke_.has_value())
        drawTo(e.position);
    else if (e.getMouseDownY() < rulerHeight)
        setKeyUp(frameAt(e.position.x));
}

void FramesView::mouseUp(const MouseEvent&) {
    if (stroke_.has_value()) {
        stroke_.reset();
        play();  // for the scale
    }
}

int FramesView::getValueWithout(size_t lane) const {
    switch (stepLanes[lane].target) {
        case PatchTarget::LayerLevel: return Steps::fullLevel;
        case PatchTarget::ToneOn: return layer_.tone.on ? 1 : 0;
        case PatchTarget::NoiseOn: return layer_.noise.on ? 1 : 0;
        case PatchTarget::EnvelopeOn: return layer_.envelope.on ? 1 : 0;
        case PatchTarget::EnvelopeShape: return static_cast<int>(layer_.envelope.shape);
        case PatchTarget::LayerPan: return static_cast<int>(layer_.pan);
        default: return 0;
    }
}

void FramesView::drawTo(Point<float> to) {
    if (! getLayer().isValid())
        return;  // undone under the pointer
    const auto lane = stroke_->lane;
    auto steps = getSteps(lane);
    const auto from = std::exchange(stroke_->last, to);
    const int first = frameAt(from.x), last = frameAt(to.x), way = first <= last ? 1 : -1;
    for (int frame = first; frame != last + way; frame += way) {
        const float part = first == last ? 1.0f : (float) (frame - first) / (float) (last - first);
        if (const auto step = InstrumentSteps::makeStepAt(steps, frame, keyUp_, getValueWithout(lane)))
            steps.values[(size_t) *step] = stroke_->painted.value_or(valueAt(lane, from.y + (to.y - from.y) * part));
    }
    setHover(Point<int>(frameAt(to.x), (int) lane));
    InstrumentSteps::set(getLayer(), stepLanes[lane], steps, &undo_);
}

PopupMenu FramesView::makeMenu(size_t lane, int frame) {
    const auto steps = getSteps(lane);
    const int count = (int) steps.values.size();
    const int step = InstrumentSteps::stepAt(steps, frame, keyUp_).value_or(jmax(0, count - 1));
    const bool any = count > 0, release = steps.hasRelease(), inRelease = release && step >= steps.loopEnd;
    // Changes the lane's steps when it is chosen: those it has by then, unless the view is gone
    const auto change = [this, lane](const String& name, std::function<void(LaneSteps&)> apply) {
        return [view = SafePointer<FramesView>(this), lane, name, apply = std::move(apply)] {
            if (view == nullptr || ! view->getLayer().isValid())
                return;
            auto changed = view->getSteps(lane);
            apply(changed);
            view->undo_.beginNewTransaction(name);
            InstrumentSteps::set(view->getLayer(), stepLanes[lane], changed, &view->undo_);
        };
    };

    PopupMenu menu;
    menu.addItem("Loop from Here", any && ! inRelease, false,
                 change("Loop Steps", [step](LaneSteps& s) { InstrumentSteps::loopFrom(s, step); }));
    menu.addItem("Loop to Here", any && ! inRelease, false,
                 change("Loop Steps", [step](LaneSteps& s) { InstrumentSteps::loopTo(s, step); }));
    menu.addItem("No Loop", steps.loops() && ! steps.holds(), false, change("Loop Steps", InstrumentSteps::clearLoop));
    menu.addSeparator();
    PopupMenu speeds;
    for (int frames : {1, 2, 3, 4, 5, 6, 8, 12, 16})
        speeds.addItem(String(frames), true, frames == steps.framesPerStep,
                       change("Frames per Step", [frames](LaneSteps& s) { s.framesPerStep = frames; }));
    menu.addSubMenu("Frames per Step", speeds, any);
    if (kindOf(lane) == LaneKind::Movement || kindOf(lane) == LaneKind::Level)
        menu.addItem("Steps Add Up", any, steps.addUp, change("Steps Add Up", [](LaneSteps& s) { InstrumentSteps::setAddUp(s, ! s.addUp); }));
    menu.addSeparator();
    menu.addItem("End Here", step + 1 < (release && ! inRelease ? steps.loopEnd : count), false,
                 change("End Steps", [step](LaneSteps& s) { InstrumentSteps::endAt(s, step); }));
    menu.addItem("Clear Release", release, false, change("Clear Release", InstrumentSteps::clearRelease));
    menu.addItem("Clear Steps", any, false, change("Clear Steps", [](LaneSteps& s) { s = {}; }));
    return menu;
}

String FramesView::getTooltip() {
    const auto at = getMouseXYRelative();
    if (stroke_.has_value())
        return {};
    if (at.y < rulerHeight)
        return "Drag to move the release";
    if (const auto lane = laneAt((float) at.y))
        return kindOf(*lane) == LaneKind::Switch ? "Click or drag to switch steps"
             : kindOf(*lane) == LaneKind::Place  ? "Drag to draw, click a step to clear it"
                                                 : "Drag to draw steps";
    return {};
}

}  // namespace MoTool::uZX
