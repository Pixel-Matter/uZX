#include "NoteEditorComponent.h"

#include "ClipEditorContent.h"
#include "NoteLanes.h"
#include "../common/LookAndFeel.h"

#include <algorithm>
#include <cmath>

namespace MoTool {

namespace {

// Of a note in a clip that is not the open one: as the line of such a clip in the PSG parameters
constexpr float dimAlpha = 0.4f;
// A note narrower than this has no edge drawn: it would be all edge
constexpr float minEdgedWidth = 3.0f;

/** Behind the keys' lanes: a track's lane, as in the tracks, where the lanes' dark rows show. */
Colour getBackground() {
    return Colors::Timeline::lane(false);
}

}  // namespace

NoteEditorComponent::NoteEditorComponent(EditViewState& evs, TimelineGrid& g)
    : editViewState(evs)
    , grid(g)
    , zoom(g.getZoom())
{
    zoom.addListener(this);
    grid.addListener(this);
    trackState.addListener(this);
}

NoteEditorComponent::~NoteEditorComponent() {
    trackState.removeListener(this);
    grid.removeListener(this);
    zoom.removeListener(this);
}

void NoteEditorComponent::setClip(tracktion::MidiClip* clip) {
    openClip = clip;
    const tracktion::AudioTrack::Ptr clipTrack = clip != nullptr ? clip->getAudioTrack() : nullptr;
    if (clipTrack != track) {
        notes.reset();  // before the track it reads
        track = clipTrack;
        trackState = track != nullptr ? track->state : ValueTree();  // the listener goes with it
        if (track != nullptr) {
            notes = std::make_unique<TrackNotes>(*track, editViewState.selectionManager);
            notes->onChange = [this] { repaint(); };
        }
    }
    centreUnscrolledPitch();
    repaint();
}

void NoteEditorComponent::setKeysWidth(int width) {
    const int newWidth = jmax(0, width);
    if (keysWidth == newWidth)
        return;
    keysWidth = newWidth;
    repaint();
}

void NoteEditorComponent::resized() {
    centreUnscrolledPitch();
}

//==============================================================================
/** Pitch */

MidiPitchAxis NoteEditorComponent::getPitchAxis() const {
    return {getNotesArea().getHeight(), zoom.getViewY()};
}

void NoteEditorComponent::centreUnscrolledPitch() {
    const auto* open = openClip.get();
    const int height = getNotesArea().getHeight();
    if (zoom.hasViewY() || open == nullptr || notes == nullptr || height <= 0)
        return;

    std::optional<Range<int>> keys;
    for (const auto& note : notes->getNotes())
        if (note.clip.get() == open)
            keys = keys.value_or(Range<int>(note.key, note.key)).getUnionWith(note.key);
    const auto shown = keys.value_or(Range<int>(MidiPitchAxis::middleC, MidiPitchAxis::middleC));
    zoom.setViewY(MidiPitchAxis::centredOn(height, shown.getStart(), shown.getEnd()).getBottomKey());
    repaint();
}

void NoteEditorComponent::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) {
    // Up and down scrolls what is stacked here, the keys, as it scrolls the rows over the tracks. Sideways,
    // or with Shift or Cmd, a wheel is the time axis's there and here: the panel has it
    if (e.mods.isCommandDown() || e.mods.isShiftDown() || std::abs(wheel.deltaX) > std::abs(wheel.deltaY)) {
        Component::mouseWheelMove(e, wheel);
        return;
    }
    zoom.setViewY(getPitchAxis().scrolledBy(wheel.deltaY * wheelPixels).getBottomKey());
    repaint();
}

//==============================================================================
/** What the track's tree tells: TrackNotes tells of its MIDI clips, and here of every clip's extent */

void NoteEditorComponent::valueTreePropertyChanged(ValueTree& tree, const Identifier&) {
    if (tree.getParent() == trackState && tracktion::Clip::isClipState(tree))
        repaint();
}

void NoteEditorComponent::valueTreeChildAdded(ValueTree& parent, ValueTree& child) {
    if (parent == trackState && tracktion::Clip::isClipState(child))
        repaint();
}

void NoteEditorComponent::valueTreeChildRemoved(ValueTree& parent, ValueTree& child, int) {
    if (parent == trackState && tracktion::Clip::isClipState(child))
        repaint();
}

//==============================================================================
/** Painting */

Rectangle<float> NoteEditorComponent::getNoteBounds(const TrackNotes::Note& note) const {
    const auto left = static_cast<float>(getNotesArea().getX());
    return Rectangle<float>::leftTopRightBottom(left + zoom.timeToX(note.time.getStart()), 0.0f,
                                                left + zoom.timeToX(note.time.getEnd()), 0.0f)
        .withY(getPitchAxis().yOfKey(note.key))
        .withHeight(static_cast<float>(MidiPitchAxis::keyHeight));
}

void NoteEditorComponent::paintNote(Graphics& g, const TrackNotes::Note& note, bool isInOpenClip) const {
    // On whole pixels, as the grid's lines are, and at least one wide. Under its lane's top row, where the
    // line between two lanes is: notes on neighbouring keys stay two
    const auto exact = getNoteBounds(note);
    const float left = std::round(exact.getX());
    const auto bounds = Rectangle<float>::leftTopRightBottom(left, exact.getY() + 1.0f,
                                                             jmax(left + 1.0f, std::round(exact.getRight())),
                                                             exact.getBottom());
    if (! g.getClipBounds().toFloat().intersects(bounds))
        return;

    const float alpha = isInOpenClip ? 1.0f : dimAlpha;
    g.setColour((note.selected ? Colors::Theme::primary : Colors::Theme::light).withAlpha(alpha));
    g.fillRect(bounds);
    // An edge parts notes that stand end to end on a key
    if (bounds.getWidth() >= minEdgedWidth) {
        g.setColour((note.selected ? Colors::Theme::light : Colors::Theme::dark.withAlpha(0.45f))
                        .withMultipliedAlpha(alpha));
        g.drawRect(bounds, 1.0f);
    }
}

void NoteEditorComponent::paint(Graphics& g) {
    const auto background = getBackground();
    g.fillAll(background);
    if (track == nullptr || notes == nullptr)
        return;

    const auto axis = getPitchAxis();
    const auto& lanes = MidiPitchAxis::getLanes();
    const int lineWidth = editViewState.getLineWidth();
    // The keys are a piano's and the lanes are shaded as its keys are, each C's the lighter: the lanes of
    // every clip of the track, whatever key a clip is in
    const auto laneView = makeLaneView(lanes, axis.makeLayout(), lineWidth);
    const DetectedKey keyOfC {Scale::Tonic::C};

    // A view taller than all the keys is empty above the highest
    const int keysTop = jmax(0, roundToInt(axis.yOfKey(NoteEdits::highestKey)));
    if (const Graphics::ScopedSaveState saved(g); laneView && g.reduceClipRegion(getKeysArea().withTop(keysTop)))
        paintNoteKeys(g, *laneView, lanes, std::nullopt, NoteKeys::piano, NoteLanes::piano,
                      static_cast<float>(keysWidth), background);

    // The notes' area: the grid's lines, the lanes over the finest of them, and the grid's other lines again
    // over the lanes, as under the notes of a PSG clip in the tracks
    const auto area = getNotesArea().withTop(keysTop);
    const Graphics::ScopedSaveState saved(g);
    if (! g.reduceClipRegion(area))
        return;
    MoLookAndFeel::drawTimelineGrid(g, area, grid.getTicks(), lineWidth);
    if (laneView) {
        paintNoteLanes(g, *laneView, lanes, NoteLanes::piano, keyOfC, background);
        paintTicksOverLanes(g, *laneView, grid, -area.getX(), background);
    }

    // Where each clip of the track lies, and the notes of those that have notes here
    const auto* open = openClip.get();
    const auto noteClips = notes->getClips();
    const auto hasNotesHere = [&](const tracktion::Clip& clip) {
        return std::ranges::any_of(noteClips, [&](const auto& held) { return held.get() == &clip; });
    };
    ClipEditor::paintTrackClipFrames(g, area, zoom, *track, open, hasNotesHere);
    for (const auto& note : notes->getNotes())
        paintNote(g, note, note.clip.get() == open);
}

}  // namespace MoTool
