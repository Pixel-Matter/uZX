#include "PsgParamEditorComponent.h"
#include "ClipEditorContent.h"
#include "../common/LookAndFeel.h"

namespace MoTool {

//==============================================================================
// PsgParamEditorWrapper implementation
//==============================================================================
PsgParamEditorWrapper::PsgParamEditorWrapper(EditViewState& evs, TimelineGrid& g)
    : editViewState_(evs)
    , editor_(evs, g)
{
    // Initialize parameter types - most commonly used parameters
    paramTypes_ = {
        PsgParamType::VolumeA,
        PsgParamType::TonePeriodA,
        PsgParamType::ToneIsOnA,
        PsgParamType::NoiseIsOnA,
        PsgParamType::EnvelopeIsOnA,
        PsgParamType::VolumeB,
        PsgParamType::TonePeriodB,
        PsgParamType::ToneIsOnB,
        PsgParamType::NoiseIsOnB,
        PsgParamType::EnvelopeIsOnB,
        PsgParamType::VolumeC,
        PsgParamType::TonePeriodC,
        PsgParamType::ToneIsOnC,
        PsgParamType::NoiseIsOnC,
        PsgParamType::EnvelopeIsOnC,
        PsgParamType::NoisePeriod,
        PsgParamType::EnvelopePeriod,
        PsgParamType::EnvelopeShape,
        PsgParamType::RetriggerEnvelope
    };

    paramList_.setModel(this);
    paramList_.setMultipleSelectionEnabled(false);
    paramList_.setRowHeight(20);
    paramList_.setOutlineThickness(0);
    paramList_.setWantsKeyboardFocus(false);

    addAndMakeVisible(paramList_);
    addAndMakeVisible(editor_);

    // The parameter chosen last: the view keeps it while no editor is there
    const auto chosen = std::find(paramTypes_.begin(), paramTypes_.end(), evs.clipEditorPsgParameter.asEnum());
    const int row = chosen != paramTypes_.end() ? static_cast<int>(chosen - paramTypes_.begin()) : 0;
    paramList_.selectRow(row, false, false);
    editor_.setCurrentParam(PsgParamType(paramTypes_[static_cast<size_t>(row)]));
}

PsgParamEditorWrapper::~PsgParamEditorWrapper() = default;

int PsgParamEditorWrapper::getNumRows() {
    return static_cast<int>(paramTypes_.size());
}

void PsgParamEditorWrapper::paintListBoxItem(int rowNumber, Graphics& g, int width, int height, bool rowIsSelected) {
    if (rowNumber < 0 || rowNumber >= static_cast<int>(paramTypes_.size()))
        return;

    PsgParamType param(paramTypes_[rowNumber]);
    auto label = param.getLabel();

    if (rowIsSelected) {
        g.setColour(Colors::Theme::primary);
        g.fillRect(0, 0, width, height);
    }

    // Text
    g.setColour(Colors::Theme::textPrimary);
    g.drawText(String(label.data(), label.size()), 4, 0, width - 8, height, Justification::centredLeft, true);
}

void PsgParamEditorWrapper::listBoxItemClicked(int row, const MouseEvent&) {
    if (row >= 0 && row < static_cast<int>(paramTypes_.size())) {
        const PsgParamType param(paramTypes_[static_cast<size_t>(row)]);
        editViewState_.clipEditorPsgParameter = param;
        editor_.setCurrentParam(param);
    }
}

void PsgParamEditorWrapper::paint(Graphics& g) {
    // No need to paint background - ListBox handles it
}

void PsgParamEditorWrapper::setClip(PsgClip* clip) {
    editor_.setClip(clip);
}

void PsgParamEditorWrapper::setListWidth(int width) {
    const int newWidth = jmax(0, width);
    if (listWidth_ == newWidth)
        return;
    listWidth_ = newWidth;
    resized();
}

void PsgParamEditorWrapper::resized() {
    auto bounds = getLocalBounds();
    paramList_.setBounds(bounds.removeFromLeft(listWidth_));
    editor_.setBounds(bounds);
}

//==============================================================================

// PsgParamList implementation
PsgParamList::PsgParamList(const PsgClip& c, PsgParamType type)
    : clip(c)
    , paramType(type)
    , frames(clip.getPsg().getFrames())
{
}

PsgParamList::~PsgParamList() {
}

int PsgParamList::size() const {
    return frames.size();
}

ParameterScale PsgParamList::getScale() const {
    return paramType.getScale();
}

int PsgParamList::findIndex(te::TimePosition pos) const {
    if (frames.isEmpty())
        return -1;

    int low = 0;
    int high = frames.size() - 1;

    while (low <= high) {
        int mid = (low + high) / 2;
        if (frames[mid]->getEditTime(clip) < pos)
            low = mid + 1;
        else
            high = mid - 1;
    }
    return low;
}

int PsgParamList::findPrevActiveIndex(int idx) const {
    if (idx < 0 || idx >= frames.size())
        return 0;

    for (int i = idx; i >= 0; --i) {
        if (frames[i]->getData().isSet(paramType))
            return i;
    }
    return 0;
}

bool PsgParamList::isActive(int idx) const {
    if (idx < 0 || idx >= frames.size())
        return false;
    return frames[idx]->getData().isSet(paramType);
}

bool PsgParamList::isSetAnywhere() const {
    for (const auto* frame : frames)
        if (frame->getData().isSet(paramType))
            return true;
    return false;
}

te::TimePosition PsgParamList::getTime(int idx) const {
    if (idx < 0 || idx >= frames.size())
        return te::TimePosition {};
    return frames[idx]->getEditTime(clip);
}

float PsgParamList::getValue(int idx) const {
    if (idx < 0 || idx >= frames.size())
        return 0.0f;
    return paramType.valueToNormalized(frames[idx]->getData().getRaw(paramType));
}

float PsgParamList::getValueAt(te::TimePosition time) const {
    // What the parameter holds then: a frame has the value until the next one, the last frame for good
    int idx = findIndex(time);
    if (idx > 0 && (idx >= size() || getTime(idx) > time))
        --idx;
    return getValue(idx);
}

// PsgParamEditorComponent implementation
PsgParamEditorComponent::PsgParamEditorComponent(EditViewState& evs, TimelineGrid& g)
    : editViewState(evs)
    , grid(g)
    , zoom(g.getZoom())
    , currentParam(PsgParamType::TonePeriodA)  // Initialize to match wrapper's default selection
{
    zoom.addListener(this);
    grid.addListener(this);
    trackState.addListener(this);
}

PsgParamEditorComponent::~PsgParamEditorComponent() {
    trackState.removeListener(this);
    zoom.removeListener(this);
    grid.removeListener(this);
}

void PsgParamEditorComponent::setClip(PsgClip* clip) {
    currentClip = clip;
    const auto* track = clip != nullptr ? clip->getClipTrack() : nullptr;
    trackState = track != nullptr ? track->state : ValueTree();  // the listener goes with it
    repaint();
}

namespace {

/** Whether `tree` is a clip's state or lies in one. */
bool isInClip(ValueTree tree) {
    for (; tree.isValid(); tree = tree.getParent())
        if (te::Clip::isClipState(tree))
            return true;
    return false;
}

}  // namespace

void PsgParamEditorComponent::valueTreePropertyChanged(ValueTree& tree, const Identifier&) {
    if (isInClip(tree))
        repaint();
}

void PsgParamEditorComponent::valueTreeChildAdded(ValueTree&, ValueTree& child) {
    if (isInClip(child))
        repaint();
}

void PsgParamEditorComponent::valueTreeChildRemoved(ValueTree& parent, ValueTree& child, int) {
    if (isInClip(child) || isInClip(parent))
        repaint();
}

void PsgParamEditorComponent::valueTreeChildOrderChanged(ValueTree& parent, int, int) {
    if (parent == trackState || isInClip(parent))
        repaint();
}

PsgClip* PsgParamEditorComponent::getClipToOpenAt(int x) const {
    const auto* open = currentClip.get();
    const auto* track = open != nullptr ? open->getClipTrack() : nullptr;
    if (track == nullptr || x < 0 || x >= getWidth())
        return nullptr;
    const auto time = zoom.xToTime(x);
    if (open->getEditTimeRange().contains(time))
        return nullptr;
    PsgClip* found = nullptr;
    for (auto* clip : track->getClips())
        if (auto* psg = dynamic_cast<PsgClip*>(clip); psg != nullptr && psg->getEditTimeRange().contains(time))
            found = psg;  // of two that overlap, the later in the track, which the tracks draw on top
    return found;
}

void PsgParamEditorComponent::setCurrentParam(PsgParamType param) {
    currentParam = param;
    repaint();
}

void PsgParamEditorComponent::mouseDown(const MouseEvent& e) {
    // A neighbour of the open clip is opened where it lies: the editor's view stays as it is
    if (auto* other = getClipToOpenAt(e.x)) {
        if (ClipEditor::opensClip(e.mods))
            ClipEditor::open(editViewState, *other);
        return;
    }
    if (auto* clip = currentClip.get())
        editViewState.selectionManager.select(clip, e.mods.isShiftDown());
}

float PsgParamEditorComponent::timeToX(te::TimePosition t) const {
    return zoom.timeToX(t);
}

float PsgParamEditorComponent::valueToY(float value) const {
    return 1.0f + (1.0f - value) * (getHeight() - 2);
}

Point<float> PsgParamEditorComponent::getPosition(const PsgParamList& params, int idx) const {
    return {timeToX(params.getTime(idx)), valueToY(params.getValue(idx))};
}

void PsgParamEditorComponent::paintGrid(Graphics& g) {
    g.fillAll(LookAndFeel::getDefaultLookAndFeel().findColour(ResizableWindow::backgroundColourId));

    if (auto ticks = grid.getTicks(); !ticks.empty()) {
        MoLookAndFeel::drawTimelineGrid(g, getLocalBounds(), ticks);
    }
}

void PsgParamEditorComponent::paint(Graphics& g) {
    auto* open = currentClip.get();
    if (open == nullptr || zoom.getRange().isEmpty())
        return;

    paintGrid(g);

    // The open clip's track: where each of its clips lies, and the lines of the other PSG clips, dim
    if (const auto* track = open->getClipTrack()) {
        const auto hasLine = [](const te::Clip& clip) { return dynamic_cast<const PsgClip*>(&clip) != nullptr; };
        ClipEditor::paintTrackClipFrames(g, getLocalBounds(), zoom, *track, open, hasLine);
        for (auto* clip : track->getClips())
            if (auto* psg = dynamic_cast<PsgClip*>(clip); psg != nullptr && psg != open)
                paintCurve(g, *psg, false);
    }

    // The parameter's name, and the open clip lit whatever is selected: a full line and its points
    {
        const String text(std::string(currentParam.getLabel()));
        g.setFont(Fonts::ui(Fonts::caption));
        const auto tw = GlyphArrangement::getStringWidthInt(g.getCurrentFont(), text);
        g.setColour(Colors::Theme::light);
        g.fillRect(8, 0, tw + 8, 16);
        g.setColour(Colors::Theme::dark);
        g.drawText(text, 12, 0, tw + 6, 16, Justification::left, true);
    }
    paintCurve(g, *open, true);
}

void PsgParamEditorComponent::paintCurve(Graphics& g, const PsgClip& clip, bool isOpen) {
    const auto view = zoom.getRange();
    const auto extent = clip.getEditTimeRange();
    const PsgParamList params(clip, currentParam);
    const int numPoints = params.size();
    if (numPoints == 0 || ! view.intersects(extent))
        return;

    const float left = jmax(0.0f, timeToX(extent.getStart()));
    const float right = jmin((float) getWidth(), timeToX(extent.getEnd()));
    const auto colour = isOpen ? Colors::Theme::light : Colors::Theme::light.withAlpha(ClipEditor::dimAlpha);
    // The last frame that sets the parameter at or before where the line starts, else the first frame
    const int start = params.findPrevActiveIndex(
        jmin(numPoints - 1, params.findIndex(jmax(view.getStart(), extent.getStart()))));
    // Within the clip's extent only: a trimmed clip keeps the frames outside it, where another clip may lie
    if (const Graphics::ScopedSaveState saved(g);
        g.reduceClipRegion(Rectangle<float>::leftTopRightBottom(left, 0.0f, right, (float) getHeight())
                               .getSmallestIntegerContainer())) {
        const auto clipBounds = g.getClipBounds();

        const int preStart = params.findPrevActiveIndex(start - 1);
        auto lastY = valueToY(params.getValue(preStart));
        Path curvePath;
        curvePath.startNewSubPath(left, lastY);
        curvePath.preallocateSpace((numPoints - start) * 2 + 3);

        auto p1 = getPosition(params, start);
        curvePath.lineTo(p1.getX(), lastY);
        curvePath.lineTo(p1);
        lastY = p1.y;
        bool isSet = params.isActive(start);  // a parameter the clip never sets has no line
        bool pastView = false;
        for (int index = start; index < numPoints - 1 && ! pastView; ++index) {
            if (!params.isActive(index + 1))
                continue;

            // A value holds until the next frame that sets it
            auto p2 = getPosition(params, index + 1);
            curvePath.lineTo(p2.getX(), lastY);
            curvePath.lineTo(p2);
            lastY = p2.y;
            isSet = true;
            pastView = p2.x > clipBounds.getRight();
        }
        // and the last value to the clip's end: a register keeps what it was given
        if (isSet && ! pastView)
            curvePath.lineTo(right, lastY);

        g.setColour(colour);
        g.strokePath(curvePath, PathStrokeType(1.0f));

        // Where the envelope restarts, on the envelope's rows: a tick down the row at any zoom, since a
        // restart with the same shape leaves the line flat
        if (currentParam == PsgParamType::EnvelopeShape || currentParam == PsgParamType::EnvelopePeriod
            || currentParam == PsgParamType::RetriggerEnvelope) {
            const PsgParamList restarts(clip, PsgParamType::RetriggerEnvelope);
            g.setColour(colour.withMultipliedAlpha(0.4f));
            for (int i = jmax(0, restarts.findIndex(view.getStart()) - 1); i < restarts.size(); ++i) {
                if (! restarts.isActive(i) || restarts.getValue(i) <= 0.0f)
                    continue;
                const auto x = timeToX(restarts.getTime(i));
                if (x > clipBounds.getRight())
                    break;
                g.fillRect(std::floor(x), 0.0f, 1.0f, static_cast<float>(getHeight()));
            }
        }
    }

    // Points for the open clip only, and only when frames are far enough apart: under 1/200 s per pixel
    if (! isOpen || zoom.getTimePerPixel().inSeconds() > 1 / 50.0f / 4.0f)
        return;

    // Whole, also at the clip's edges, for the frames the clip plays
    RectangleList<float> rects, fills;
    rects.ensureStorageAllocated(numPoints - start);
    fills.ensureStorageAllocated(numPoints - start);
    const auto clipBounds = g.getClipBounds();

    for (int i = start; i < numPoints; ++i) {
        if (! params.isActive(i) || params.getTime(i) < extent.getStart())
            continue;
        if (params.getTime(i) >= extent.getEnd())
            break;
        auto pos = getPosition(params, i);
        auto r = Rectangle<float>(pos.x - pointRadius, pos.y - pointRadius, pointRadius * 2, pointRadius * 2).reduced(2);

        if (r.getX() > clipBounds.getRight())
            break;

        rects.addWithoutMerging(r);
        fills.addWithoutMerging(r.reduced(1.0f));
    }

    g.setColour(Colors::Theme::dark);
    g.fillRectList(rects);
    g.setColour(Colors::Theme::light);
    g.fillRectList(fills);
}

bool PsgParamEditorComponent::hitTest(int x, int y) {
    auto* clip = currentClip.get();
    if (clip == nullptr)
        return false;
    if (getClipToOpenAt(x) != nullptr)
        return true;  // anywhere in the extent of a clip to open
    if (! clip->getEditTimeRange().contains(zoom.xToTime(x)))
        return false;  // the open clip's line ends with the clip

    const PsgParamList params(*clip, currentParam);
    if (! params.isSetAnywhere())
        return false;  // no line is drawn
    auto py1 = valueToY(params.getValueAt(zoom.xToTime(x - 3)));
    auto py2 = valueToY(params.getValueAt(zoom.xToTime(x + 3)));

    if (y > std::min(py1, py2) - 4.0f && y < std::max(py1, py2) + 4.0f)
        return true;

    const auto end = zoom.getRange().getEnd();
    for (int i = jmax(0, params.findIndex(zoom.xToTime(x - roundToInt(pointRadius)))); i < params.size(); ++i) {
        if (params.getTime(i) >= end)
            break;

        auto p = getPosition(params, i);
        if (std::abs(x - p.x) < pointRadius && std::abs(y - p.y) < pointRadius + 2)
            return true;
    }

    return false;
}

}  // namespace MoTool
