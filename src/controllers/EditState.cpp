#include "EditState.h"
#include "../models/EditUtilities.h"
#include "../models/Ids.h"
#include "../models/PsgClip.h"
#include "../models/PsgFrameRetimer.h"

#include <limits>

using namespace std::literals;

namespace MoTool {

// ZoomViewState

namespace {
    // Every zoom stops at the limits rather than refusing to move
    te::TimeDuration clampTimePerPixel(te::TimeDuration t) {
        return jlimit(ZoomViewState::MinTimePerPixel, ZoomViewState::MaxTimePerPixel, t);
    }

    // Time per pixel scale for a wheel or keyboard zoom step; positive zooms in
    double zoomStepScale(double factor) {
        return std::pow(2.0, -factor * ZoomViewState::wheelDoublings);
    }
}

ZoomViewState::ZoomViewState(te::Edit& e, ValueTree s)
  : edit(e), state(s)
{
    // Saved with the edit, but kept out of undo: scrolling and zooming are not edits
    viewStartTime.referTo(state, IDs::viewStartTime, nullptr, 0s);
    viewTimePerPixel.referTo(state, IDs::viewTimePerPixel, nullptr, 60s / (double) viewWidthPx.load());
    // No time fits a pixel of a scale that is zero, negative or not a number: a damaged file's, taken as none
    if (const auto scale = viewTimePerPixel.get().inSeconds(); ! std::isfinite(scale) || scale <= 0.0)
        viewTimePerPixel.resetToDefault();
    viewY.referTo(state, IDs::viewY, nullptr, 0);
    viewUnitHeight.referTo(state, IDs::viewUnitHeight, nullptr, 0);
    followPlayback.referTo(state, IDs::followPlayback, nullptr, true);
    edit.getTransport().state.addListener(this);
    edit.getTransport().addListener(this);
    state.addListener(this);

    // A view made while the tune plays, as the clip editor's is for a clip opened then, missed playback's
    // start: its playhead is where the tune is heard now, from its first frame
    if (auto& transport = edit.getTransport(); transport.isPlaying() || transport.isRecording()) {
        lastTransportPosition = transport.getPosition();
        lastJumpPosition = jmax(te::TimePosition(), Helpers::getHeardPosition(edit));
        reportHeardPosition();
    }
}

ZoomViewState::~ZoomViewState() {
    state.removeListener(this);
    edit.getTransport().removeListener(this);
    edit.getTransport().state.removeListener(this);
}

void ZoomViewState::addListener(Listener* l) {
    listeners.add(l);
}

void ZoomViewState::removeListener(Listener* l) {
    listeners.remove(l);
}

bool ZoomViewState::isZoomProperty(const juce::Identifier& id) {
    return id == IDs::viewStartTime || id == IDs::viewTimePerPixel;
}

bool ZoomViewState::hasSavedView() const {
    return state.hasProperty(IDs::viewTimePerPixel);
}

te::TimeRange ZoomViewState::getRange() const {
    return { viewStartTime, getViewSpan() };
}

void ZoomViewState::setRange(te::TimeRange range) {
    continuousZoom_ = false;
    applyView(range.getStart(), range.getLength() / getViewWidthPx());
}

void ZoomViewState::applyView(te::TimePosition start, te::TimeDuration timePerPixel) {
    viewStartTime = start;
    viewTimePerPixel = timePerPixel;
    markAndUpdate(updateViewRange);
}

void ZoomViewState::setViewWidthPx(int w) noexcept {
    if (w <= 0)
        return;
    viewWidthPx.store(w);
    markAndUpdate(updateViewRange);
    handleUpdateNowIfNeeded();
}

te::TimePosition ZoomViewState::getStart() const noexcept {
    return viewStartTime;
}

void ZoomViewState::setStart(te::TimePosition start) {
    viewStartTime = start;
}

double ZoomViewState::getViewY() const {
    return viewY;
}

void ZoomViewState::setViewY(double y) {
    viewY = y;
}

bool ZoomViewState::hasViewY() const {
    return state.hasProperty(IDs::viewY);
}

double ZoomViewState::getUnitHeight() const {
    return viewUnitHeight;
}

void ZoomViewState::setUnitHeight(double height) {
    viewUnitHeight = height;
}

te::TimeDuration ZoomViewState::getViewSpan() const {
    return viewTimePerPixel.get() * getViewWidthPx();
}

te::TimeDuration ZoomViewState::getTimePerPixel() const {
    return viewTimePerPixel.get();
}

float ZoomViewState::timeToX(te::TimePosition time) const {
    return (float) ((time - viewStartTime) / viewTimePerPixel);
}

te::TimePosition ZoomViewState::xToTime(int x) const {
    return viewStartTime + viewTimePerPixel.get() * (double) x;
}

float ZoomViewState::durationToPixels(te::TimeDuration duration) const {
    return (float)(duration / viewTimePerPixel.get());
}

bool ZoomViewState::jumpToPosition(te::TimePosition pos) {
    if (!getRange().containsInclusive(pos)) {
        auto newViewX1 = jmax(te::TimePosition(), pos - getViewSpan() / 2.0);
        setStart(newViewX1);
        return true;
    }
    return false;
}

bool ZoomViewState::jumpToCurrentPosition() {
    return jumpToPosition(getPlayheadPosition());
}

void ZoomViewState::pageToPosition(te::TimePosition pos) {
    const auto span = getViewSpan();
    if (const auto pages = (int) std::floor((pos - viewStartTime.get()) / span); pages != 0)
        setStart(jmax(te::TimePosition(), viewStartTime.get() + span * (double) pages));
}

te::TimePosition ZoomViewState::getPlayheadPosition() const {
    if (offlineFrames)
        return framePlayhead;
    auto& transport = edit.getTransport();
    if (!transport.isPlaying() && !transport.isRecording())
        return transport.getPosition();
    if (framePlayheadValid && areFramesRunning())
        return framePlayhead;
    return getHeardPosition();
}

te::TimePosition ZoomViewState::getHeardPosition() const {
    // After a jump, wait at the new position until it is heard rather than stepping back before it.
    // ponytail: a loop wrap counts as a jump, so the playhead leaves the loop end one latency early;
    // map the wrap if that shows with long latencies.
    return std::max(Helpers::getHeardPosition(edit), lastJumpPosition);
}

void ZoomViewState::reportHeardPosition() {
    const auto heard = getHeardPosition();
    playheadClock.report(heard.inSeconds(), Time::getMillisecondCounterHiRes(), heard > lastJumpPosition);
}

bool ZoomViewState::areFramesRunning() const {
    return Time::getMillisecondCounterHiRes() - lastFrameMs < framesStopAfterMs;
}

void ZoomViewState::advanceFrame(double timestampSec) {
    // Every frame, playing or not, so the frames' period and times are ready when playback starts
    displayFrames.add(timestampSec, Time::getMillisecondCounterHiRes());

    auto& transport = edit.getTransport();
    if (!transport.isPlaying() && !transport.isRecording())
        return;  // nothing moves by itself

    // ponytail: frameLead is a fixed one frame of display pipeline; tune it by eye against the sound,
    // or measure the presentation time per platform if that varies.
    // Where the playhead is by the time the frame is seen
    lastFrameMs = Time::getMillisecondCounterHiRes();
    auto pos = te::TimePosition::fromSeconds(
        playheadClock.positionAt(displayFrames.getFrameMs() + displayFrames.getPeriod() * frameLead * 1000.0));
    // In or before the loop, playback wraps at its end, but the wrap report comes later; past it, it plays on
    if (const auto loopEnd = transport.getLoopRange().getEnd(); transport.looping && lastTransportPosition < loopEnd)
        pos = std::min(pos, loopEnd);
    framePlayhead = pos;
    framePlayheadValid = true;

    handlePlaybackScrolling();
    markAndUpdate(updatePlayhead);
    handleUpdateNowIfNeeded();
}

void ZoomViewState::showOfflineFrame(te::TimePosition pos) {
    offlineFrames = true;
    framePlayhead = pos;
    followPlayhead(pos);
    markAndUpdate(updatePlayhead);
    handleUpdateNowIfNeeded();
}

void ZoomViewState::zoomHorizontally(double factor) {
    zoomToTimePerPixel(getTimePerPixel() * zoomStepScale(factor), true);  // a held key is one history step
}

void ZoomViewState::zoomToTimePerPixel(te::TimeDuration timePerPixel, bool continuous) {
    timePerPixel = clampTimePerPixel(timePerPixel);
    // Already at this scale with the playhead in view, as when a zoom key is pressed again during playback:
    // re-centring would only jolt the view and stall its scrolling. Off screen, it brings the playhead back
    if (approximatelyEqual(timePerPixel.inSeconds(), getTimePerPixel().inSeconds())
        && getRange().contains(getPlayheadPosition()))
        return;
    const auto newSpan = timePerPixel * getViewWidthPx();
    applyZoom(jmax(te::TimePosition(), getPlayheadPosition() - newSpan / 2.0), timePerPixel, continuous);
    handlePlaybackScrolling();
    handleUpdateNowIfNeeded();
}

void ZoomViewState::zoomToLevel(ZoomLevel level) {
    const auto pos = getPlayheadPosition();
    const auto& tempo = edit.tempoSequence.getTempoAt(pos);
    const auto ladder = Helpers::makeSnapLadder(edit, pos, TimecodeDisplayMode::barsBeatsFrames);
    const int beat = ladder.getBeatLevel();
    auto interval = ladder.getApproxInterval(beat, tempo, false);
    switch (level) {
        case ZoomLevel::frames:
            interval = ladder.getApproxInterval(0, tempo, false);
            break;
        case ZoomLevel::rows:
            interval = beat > 0 && ladder.getKind(beat - 1) == SnapLadder::LevelKind::subdivision
                           ? ladder.getApproxInterval(beat - 1, tempo, false)
                           : interval / 4.0;
            break;
        case ZoomLevel::beats:
            break;
        case ZoomLevel::bars:
            interval = ladder.getApproxInterval(ladder.getBarLevel(), tempo, false);
            break;
    }
    // A row is a step closer than the others, so its frames are wide enough for the note decorations
    zoomToTimePerPixel(interval / (level == ZoomLevel::rows ? 32.0 : 16.0));
}

void ZoomViewState::rememberZoom(ZoomSnapshot snapshot) {
    if (zoomHistory_.size() == maxZoomHistory)
        zoomHistory_.erase(zoomHistory_.begin());
    zoomHistory_.push_back(snapshot);
}

void ZoomViewState::applyZoom(te::TimePosition start, te::TimeDuration timePerPixel, bool continuous) {
    continuousZoom_ = continuousZoom_ && continuous;
    if (approximatelyEqual(start.inSeconds(), getStart().inSeconds())
        && approximatelyEqual(timePerPixel.inSeconds(), getTimePerPixel().inSeconds()))
        return;
    const auto now = Time::getMillisecondCounter();
    if (!continuousZoom_ || now - lastZoomGestureMs_ >= zoomGestureGapMs)
        rememberZoom({getStart(), getTimePerPixel()});
    continuousZoom_ = continuous;
    lastZoomGestureMs_ = now;
    applyView(start, timePerPixel);
}

void ZoomViewState::zoomToRange(te::TimeRange range) {
    continuousZoom_ = false;
    if (!range.isEmpty()) {
        applyZoom(jmax(te::TimePosition(), range.getStart()), range.getLength() / getViewWidthPx());
        handleUpdateNowIfNeeded();
    }
}

void ZoomViewState::zoomBack() {
    continuousZoom_ = false;
    if (!canZoomBack())
        return;
    const auto previous = zoomHistory_.back();
    zoomHistory_.pop_back();
    suspendFollow();  // the restored view stays during playback
    applyView(previous.start, previous.timePerPixel);
    handleUpdateNowIfNeeded();
}

void ZoomViewState::zoomAroundX(double factor, int anchorX) {
    zoomAroundXByScale(zoomStepScale(factor), anchorX);
}

void ZoomViewState::magnifyAroundX(float scale, int anchorX) {
    if (!std::isfinite(scale) || scale <= 0.0f)
        return;
    zoomAroundXByScale(1.0 / scale, anchorX);
}

void ZoomViewState::zoomAroundXByScale(double timePerPixelScale, int anchorX) {
    if (isFollowingPlayhead())
        anchorX = roundToInt(timeToX(getPlayheadPosition()));  // else following would jump the view back to it
    const auto anchorTime = xToTime(anchorX);
    const auto newTimePerPixel = clampTimePerPixel(getTimePerPixel() * timePerPixelScale);
    applyZoom(jmax(te::TimePosition(), anchorTime - newTimePerPixel * (double) anchorX), newTimePerPixel, true);
    handleUpdateNowIfNeeded();
}

void ZoomViewState::scrollBy(double pixels) {
    continuousZoom_ = false;
    setStart(jmax(te::TimePosition(), getStart() + getTimePerPixel() * pixels));
}

void ZoomViewState::scrollByWheel(const MouseWheelDetails& wheel) {
    suspendFollow();
    scrollBy(-wheelPixels * (std::abs(wheel.deltaY) >= std::abs(wheel.deltaX) ? wheel.deltaY : wheel.deltaX));
}

void ZoomViewState::beginDrag() {
    continuousZoom_ = false;
    dragZoomRecorded_ = false;
    dragScrolls_ = dragZooms_ = false;
    userDraggingView = true;
    dragStartViewStart = getStart();
    dragStartTimePerPixel = getTimePerPixel();
}

void ZoomViewState::dragBy(int anchorX, int deltaX, int deltaY) {
    if (!dragScrolls_ && !dragZooms_) {  // the axes aren't locked yet
        if (deltaX * deltaX + deltaY * deltaY < dragLockDistancePx * dragLockDistancePx)
            return;
        dragScrolls_ = std::abs(deltaX) * dragLockRatio >= std::abs(deltaY);
        dragZooms_ = std::abs(deltaY) * dragLockRatio >= std::abs(deltaX);
    }
    if (!dragScrolls_)
        deltaX = 0;
    if (!dragZooms_)
        deltaY = 0;

    suspendFollow();
    auto newTimePerPixel = clampTimePerPixel(dragStartTimePerPixel * std::pow(2.0, deltaY * 0.01));
    auto anchorTime = dragStartViewStart + dragStartTimePerPixel * (double) anchorX;
    auto newStart = jmax(te::TimePosition(), anchorTime - newTimePerPixel * (double) (anchorX + deltaX));
    if (!dragZoomRecorded_ && !approximatelyEqual(newTimePerPixel.inSeconds(), dragStartTimePerPixel.inSeconds())) {
        rememberZoom({dragStartViewStart, dragStartTimePerPixel});
        dragZoomRecorded_ = true;
    }
    applyView(newStart, newTimePerPixel);
}

void ZoomViewState::endDrag() {
    userDraggingView = false;
}

void ZoomViewState::valueTreePropertyChanged(ValueTree& tree, const Identifier& prop) {
    if (tree == state && isZoomProperty(prop)) {
        markAndUpdate(updateViewRange);
    } else if (tree == state && prop == IDs::followPlayback) {
        markAndUpdate(updateFollow);
    } else if (auto& tc = edit.getTransport(); tree == tc.state && prop == te::IDs::position) {
        if (!approximatelyEqual((double) tc.state[te::IDs::position], tc.getPosition().inSeconds())) {
            // because this callback could be called before tc.position is updated from state
            tc.position.forceUpdateOfCachedValue();
        }
        // DBG("ZoomViewState::valueTreePropertyChanged position: " << tc.getPosition().inSeconds()
            // << " dragging: " << (int) tc.isUserDragging()
            // << " playing: " << (int) tc.isPlaying());
        auto pos = tc.getPosition();
        const bool jumped = !tc.isPositionUpdatingFromPlayhead() || pos < lastTransportPosition;
        if (jumped) {
            lastJumpPosition = pos;
            framePlayheadValid = false;  // show the jump now, not the frame's old position
            resumeFollow();
        }
        lastTransportPosition = pos;
        reportHeardPosition();
        // While frames run they move the playhead and the view; reports only feed the clock
        if (jumped || !areFramesRunning()) {
            handlePlaybackScrolling();
            markAndUpdate(updatePlayhead);
        }
    }
    handleUpdateNowIfNeeded();
}

bool ZoomViewState::isFollowingPlayhead() const {
    if (offlineFrames)
        return true;  // as in playback, which lets clips scroll their cached content
    auto& transport = edit.getTransport();
    return (transport.isPlaying() || transport.isRecording()) && !userDraggingView
        && (followForced || (followPlayback.get() && !followSuspended));
}

void ZoomViewState::setFollowsPlayback(bool shouldFollow) {
    followPlayback = shouldFollow;  // tells listeners through the state
    resumeFollow();
}

namespace {
    constexpr auto followByPageSetting = "followByPage";
}

bool ZoomViewState::followsByPage() const {
    return edit.engine.getPropertyStorage().getPropertiesFile().getBoolValue(followByPageSetting, false);
}

void ZoomViewState::setFollowsByPage(bool byPage) {
    edit.engine.getPropertyStorage().getPropertiesFile().setValue(followByPageSetting, byPage);
    markAndUpdate(updateFollow);
}

void ZoomViewState::suspendFollow() {
    auto& transport = edit.getTransport();
    if (!followSuspended && (transport.isPlaying() || transport.isRecording())) {
        followSuspended = true;
        markAndUpdate(updateFollow);
    }
}

void ZoomViewState::resumeFollow() {
    if (followSuspended) {
        followSuspended = false;
        markAndUpdate(updateFollow);
    }
}

void ZoomViewState::handlePlaybackScrolling() {
    auto& transport = edit.getTransport();
    if (transport.isPlaying() || transport.isRecording()) {
        if (isFollowingPlayhead())  // else the user holds or has just scrolled the view
            followPlayhead(getPlayheadPosition());
    } else if (jumpToStoppedPlayhead && !transport.isUserDragging() && !userDraggingView) {
        // assuming autojump to current position when stopped
        // DBG("ZoomViewState::handlePlaybackScrolling, jumping to pos (not dragging, not playing)");
        jumpToCurrentPosition();
    } else {
        // DBG("ZoomViewState::handlePlaybackScrolling, skipping jump (user is dragging)");
    }
}

void ZoomViewState::followPlayhead(te::TimePosition pos) {
    // How far past the view start the playhead runs, and where a new view puts it
    const bool byPage = followsByPage() && !followForced && !offlineFrames;
    const auto keepWithin = byPage ? getViewSpan() : getViewSpan() / 3.0;
    const auto lead = byPage ? te::TimeDuration() : keepWithin;
    if (pos < viewStartTime || pos > viewStartTime + keepWithin) {
        // On the timeline's whole pixels, so what is drawn keeps its place within a pixel and
        // clips can blit their cached content (PsgClipComponent) in line with the ruler and the playhead
        const auto timePerPixel = getTimePerPixel();
        auto newX1 = te::TimePosition() + timePerPixel * std::floor(jmax(te::TimePosition(), pos - lead)
                                                                         .inSeconds() / timePerPixel.inSeconds());
        if (newX1 != viewStartTime)
            setStart(newX1);
    }
}

void ZoomViewState::startVideo() {
    resumeFollow();
    lastJumpPosition = lastTransportPosition = edit.getTransport().getPosition();
    framePlayheadValid = false;
    reportHeardPosition();
}

void ZoomViewState::stopVideo() {
    resumeFollow();
    framePlayheadValid = false;
    lastFrameMs = -1.0e9;  // stopped, the transport moves the playhead again
    // the playhead goes back to the transport position, which does not change on stop
    markAndUpdate(updatePlayhead);
}

void ZoomViewState::handleAsyncUpdate() {
    if (compareAndReset(updatePlayhead)) {
        // DBG("ZoomViewState::handleAsyncUpdate, dispatching playheadMoved, pos: "
            // << edit.getTransport().getPosition().inSeconds());
        listeners.call(&ZoomViewState::Listener::playheadMoved);
    }
    if (compareAndReset(updateViewRange)) {
        listeners.call(&ZoomViewState::Listener::viewRangeChanged);
    }
    if (compareAndReset(updateFollow))
        listeners.call(&ZoomViewState::Listener::followChanged);
}

//==============================================================================
// VizOptions

namespace {
    constexpr auto vizLayoutSetting = "vizLayout";
    constexpr auto vizColoursSetting = "vizColours";
    constexpr auto vizScopesSetting = "vizScopes";
    constexpr auto vizDecorationsSetting = "vizDecorations";

    template <typename Enum>
    Enum loadVizEnum(PropertiesFile& p, const char* name, Enum fallback, const StringArray& names) {
        const int value = p.getIntValue(name, (int) fallback);
        return isPositiveAndBelow(value, names.size()) ? (Enum) value : fallback;
    }
}

VizOptions VizOptions::load(PropertiesFile& p) {
    VizOptions o;
    o.layout = loadVizEnum(p, vizLayoutSetting, o.layout, layoutNames);
    o.colours = loadVizEnum(p, vizColoursSetting, o.colours, colourNames);
    o.scopes = loadVizEnum(p, vizScopesSetting, o.scopes, scopesNames);
    o.decorations = loadVizEnum(p, vizDecorationsSetting, o.decorations, decorationsNames);
    return o;
}

void VizOptions::save(PropertiesFile& p) const {
    p.setValue(vizLayoutSetting, (int) layout);
    p.setValue(vizColoursSetting, (int) colours);
    p.setValue(vizScopesSetting, (int) scopes);
    p.setValue(vizDecorationsSetting, (int) decorations);
}

//==============================================================================
// EditViewState

namespace {
    ValueTree viewSettings(te::Edit& e, const Identifier& type, bool detached) {
        auto settings = e.state.getOrCreateChildWithName(type, nullptr);
        return detached ? settings.createCopy() : settings;
    }
}

void EditViewState::showAsPlayer(bool viz, VizOptions options) {
    showHeaders = false;
    showClipHeaders = false;
    vizMode = viz;
    zoom.setFollowForced(viz);  // Viz mode is for watching the tune play
    vizOptions = options;
    showFooters = ! viz || options.showsScopes();
}

EditViewState::EditViewState(te::Edit& e, te::SelectionManager& s, bool detached)
  : state(viewSettings(e, IDs::EDITVIEWSTATE, detached))
  , zoom(e, viewSettings(e, IDs::ZOOMVIEWSTATE, detached))
  , selectionManager(s), edit(e)
{
    preservePsgTimingOnTempoChange.referTo(state, IDs::preservePsgTimingOnTempoChange, nullptr, true);
    snapPlayheadToGrid.referTo(state, IDs::snapPlayheadToGrid, nullptr, true);
    headersWidth.referTo(state, IDs::headersWidth, nullptr, minHeadersWidth);
    vizScopesWidth.referTo(state, IDs::vizScopesWidth, nullptr, footerWidth);
    vizScopesShare.referTo(state, IDs::vizScopesShare, nullptr, 35);
    footersWidth.referTo(state, IDs::footersWidth, nullptr, footerWidth);
    clipEditorClip.referTo(state, IDs::clipEditorClip, nullptr);
    clipEditorHeight.referTo(state, IDs::clipEditorHeight, nullptr, 240);
}

ValueTree EditViewState::getClipEditorZoomState() {
    return state.getOrCreateChildWithName(IDs::CLIPEDITORZOOM, nullptr);
}

void EditViewState::forgetMissingOpenClip(te::Edit& e) {
    auto settings = e.state.getChildWithName(IDs::EDITVIEWSTATE);
    const auto id = te::EditItemID::fromProperty(settings, IDs::clipEditorClip);
    if (id.isValid() && te::findClipForID(e, id) == nullptr)
        settings.removeProperty(IDs::clipEditorClip, nullptr);
}

void EditViewState::setPreservePsgTimingOnTempoChange(bool shouldPreserve) {
    preservePsgTimingOnTempoChange = shouldPreserve;
}

bool EditViewState::shouldPreservePsgTimingOnTempoChange() const {
    return preservePsgTimingOnTempoChange.get();
}

void EditViewState::setSnapPlayheadToGrid(bool shouldSnap) {
    snapPlayheadToGrid = shouldSnap;
}

bool EditViewState::shouldSnapPlayheadToGrid() const {
    return snapPlayheadToGrid.get();
}

int EditViewState::getTrackHeaderWidth() const {
    // clamped: older Player builds saved 0
    return showHeaders ? jlimit(minHeadersWidth, maxHeadersWidth, headersWidth.get()) : 0;
}

namespace {
// The settings file's names for NoteLanes and NoteKeys, in their order
const StringArray noteLanesNames {"piano", "scale", "grid", "hidden"};
const StringArray noteKeysNames {"piano", "blocks", "hidden"};
}

NoteLanes getNoteLanes(tracktion::Engine& engine) {
    auto& settings = engine.getPropertyStorage().getPropertiesFile();
    // Before the modes there was a switch: the lanes, which the piano pattern replaces, or none
    const auto* defaultName = settings.getBoolValue("showNoteLanes", true) ? "piano" : "hidden";
    const int index = noteLanesNames.indexOf(settings.getValue("noteLanes", defaultName));
    return index < 0 ? NoteLanes::piano : static_cast<NoteLanes>(index);
}

NoteLanes getNoteLanes(const EditViewState& view) {
    const auto lanes = getNoteLanes(view.edit.engine);
    return view.vizMode && lanes != NoteLanes::hidden ? NoteLanes::grid : lanes;
}

void setNoteLanes(tracktion::Engine& engine, NoteLanes lanes) {
    engine.getPropertyStorage().getPropertiesFile().setValue("noteLanes", noteLanesNames[static_cast<int>(lanes)]);
}

NoteKeys getNoteKeys(tracktion::Engine& engine) {
    auto& settings = engine.getPropertyStorage().getPropertiesFile();
    // Before the modes there was a switch: a piano keyboard, or the lanes' names, which the blocks replace
    const auto* defaultName = settings.getBoolValue("noteLanesAsPianoKeys") ? "piano" : "blocks";
    const int index = noteKeysNames.indexOf(settings.getValue("noteKeys", defaultName));
    return index < 0 ? NoteKeys::blocks : static_cast<NoteKeys>(index);
}

void setNoteKeys(tracktion::Engine& engine, NoteKeys keys) {
    engine.getPropertyStorage().getPropertiesFile().setValue("noteKeys", noteKeysNames[static_cast<int>(keys)]);
}

int getNoteKeysWidth(tracktion::Engine& engine) {
    return getNoteKeys(engine) == NoteKeys::hidden ? 0 : EditViewState::pianoKeysWidth;
}

int EditViewState::getTrackKeysWidth() const {
    if (! showsNotes())
        return 0;
    for (auto* track : te::getClipTracks(edit)) {
        if (TrackViewState::getPsgView(track->state) != TrackViewState::PsgView::notes)
            continue;
        for (auto* clip : track->getClips())
            if (dynamic_cast<PsgClip*>(clip) != nullptr)
                return getNoteKeysWidth(edit.engine);
    }
    return 0;
}

//==============================================================================
// TrackViewState

TrackViewState::TrackViewState(ValueTree trackState)
  : state(ensure(trackState)), height(state, IDs::height, nullptr, 160)  // layout, not an edit
{
    constrainer.setMinimumHeight(56);
    constrainer.setMinimumOnscreenAmounts(0, 0, std::numeric_limits<int>::max(), 0);
    state.addListener(this);
}


TrackViewState::~TrackViewState()
{
    state.removeListener(this);
}

int TrackViewState::getHeight() const noexcept
{
    return height.get();
}

void TrackViewState::setTrackHeight(int h)
{
    height = h;
}

void TrackViewState::addListener(Listener* l)
{
    listeners.add(l);
}

void TrackViewState::removeListener(Listener* l)
{
    listeners.remove(l);
}

ComponentBoundsConstrainer& TrackViewState::getConstrainer()
{
    return constrainer;
}

TrackViewState::PsgView TrackViewState::getPsgView(const ValueTree& trackState)
{
    const int view = trackState.getChildWithName(IDs::VIEWSTATE).getProperty(IDs::paintMode, 0);
    return view == 1 ? PsgView::registers : PsgView::notes;
}

void TrackViewState::setPsgView(ValueTree trackState, PsgView view)
{
    ensure(trackState).setProperty(IDs::paintMode, static_cast<int>(view), nullptr);
}

ValueTree TrackViewState::ensure(ValueTree trackState)
{
    if (auto existing = trackState.getChildWithName(IDs::VIEWSTATE); existing.isValid())
        return existing;
    auto vt = ValueTree(IDs::VIEWSTATE);
    trackState.addChild(vt, -1, nullptr);
    return vt;
}

void TrackViewState::valueTreePropertyChanged(ValueTree& v, const Identifier& id)
{
    if (v == state && (id == IDs::height || id == IDs::paintMode))
        listeners.call(&Listener::trackViewStateChanged);
}

} // namespace MoTool
