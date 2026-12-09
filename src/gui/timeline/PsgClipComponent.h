#include <JuceHeader.h>

#include <optional>

#include "ClipComponents.h"
#include "NoteLanes.h"
#include "PsgParamEditorComponent.h"
#include "../../models/PsgClip.h"
#include "../common/GUIPaintMeasurer.h"

namespace MoTool {

//==============================================================================
/** Frame hover popup text as coloured runs: A/B/C, Env and Noise as a borderless
    table with right-aligned numbers, in legend colours, half-alpha unless this frame
    changed the value. With hex, periods and volumes are zero-padded hex. With a tuning grid, a
    column after the Hz names the grid's note nearest each pitch and how many cents the pitch is
    above or below it, as `F#4 +12¢`. */
std::vector<std::pair<String, Colour>> formatPsgFrame(const PsgParamFrameData&, double chipClockHz, bool hex,
                                                      const PeriodGrid& grid = {}, struct PsgFrameColumns* columns = nullptr);

/** The widths, in characters, of the columns formatPsgFrame() laid its rows out in, for rows under them. */
struct PsgFrameColumns
{
    int period = 4, hz = 0, note = 0, cents = 0;
};

/** The frame hover's lines for a clip's timers at a frame, as coloured runs; empty when none runs there.
    A line for each running timer: what began this stretch of it if it began at this frame (start or mod),
    the pitch and duty of what it writes, its base value and timer lane; then a line for each register it
    holds, with the lane or the one value it writes. In the colour of what the timer drives, half-alpha
    unless its command is at this frame. A timer's pitch and note stand in `columns`, under the chip's. */
std::vector<std::pair<String, Colour>> formatTimerFrame(const ClipTimers&, int frameIndex, double chipClockHz,
                                                        bool hex, const PeriodGrid& grid = {},
                                                        const PsgFrameColumns& columns = {});

/** Everything the frame hover says of the clip's frame sounding at `time`: where the frame is, as
    `Time mm:ss:ff   Frame n   Bar bar.beat.frame`; the chip's rows, with the notes of the clip's tuning; then
    its timers'. Empty before the clip's first frame. */
std::vector<std::pair<String, Colour>> describePsgClipFrame(PsgClip&, te::TimePosition time, bool hex);

/** The frame hover's popup showing these runs, sized to them. */
std::unique_ptr<Component> createPsgFrameHover(const std::vector<std::pair<String, Colour>>& runs);

//==============================================================================
/** A PSG clip's warnings: its fps against the project's, and its tuning's clock against its track's. */
StringArray getPsgClipWarnings(PsgClip&);
/** A PSG clip's tuning table and key, "?" after a detection tie nobody settled. */
String getPsgClipInfo(const PsgClip&);
/** The A B C E N channel legend: its width, then the swatches from area's left edge, area's height tall. */
int getPsgLegendWidth();
void paintPsgLegend(Graphics& g, Rectangle<int> area);

//==============================================================================
class PsgClipComponent : public MidiClipComponent,
                         private juce::ValueTree::Listener,
                         private juce::ChangeListener,
                         private juce::Timer {
public:
    /** `axis` is the pitch axis of the clip's track row: the notes and the lanes are placed on it. */
    PsgClipComponent(EditViewState& evs, TimelineGrid& g, te::Clip::Ptr c, TrackPitchAxis& axis);
    ~PsgClipComponent() override;

    PsgClip* getPsgClip();

    void paint(Graphics& g) override;
    void mouseDown(const MouseEvent& e) override;
    void mouseMove(const MouseEvent& e) override;
    void mouseExit(const MouseEvent& e) override;
    /** The Notes view's notes, as paint() draws them for the view. */
    void paintNotes(Graphics& g);
    /** The row's lanes, drawn under the notes in the Notes view, the tonic of the clip's key filled. */
    void paintNoteLanes(Graphics& g);

    /** Where the painters draw: see PsgClipComponent.cpp. */
    struct PaintView;

protected:
    /** Whether paint() blits the content from cached tiles: while the view follows playback,
        when it scrolls every frame by whole pixels. */
    virtual bool shouldCacheContent() const;

private:
    /** The view's part of the clip, in this component's coordinates. */
    PaintView getViewPaintView() const;
    /** The track's view of its PSG clips: notes, not registers. */
    bool isNotesView() const;
    /** Note lanes and notes, or registers. */
    void paintContent(Graphics& g, const PaintView& view);
    void paintRegisters(Graphics& g, const PaintView& view);
    void paintNotes(Graphics& g, const PaintView& view);
    void paintTicksOverLanes(Graphics& g);
    /** None when the lanes are off, the row has none, or they are too short to draw. */
    std::optional<LaneView> getLaneView() const;
    /** The pitch class of the tonic whose lanes the clip fills: of its own key, else of the project's. */
    int getKeyTonic();
    /** paintContent() from cached images: the note lanes, and the notes or registers over them. */
    void paintCachedContent(Graphics& g, const PaintView& view);

    /** The notes or registers, cached as images in fixed-width tiles along x, and the note lanes
        as a one-pixel column of them. Scrolling blits them; the tile about to scroll in is painted
        ahead, a slice each frame. */
    class ContentTiles;
    std::unique_ptr<ContentTiles> tiles_;
    int contentRevision_ = 0;  // changes of the content other than the clip's geometry and the zoom
    int projectKeyTonic_ = 0;  // the project key's tonic, followed in valueTreePropertyChanged()

    void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) override;
    void changeListenerCallback(ChangeBroadcaster*) override;
    void timerCallback() override;
    /** Without clip headers (the Player), the warnings go over the notes' top-left corner. */
    void paintWarnings(Graphics& g);

    /** Hover popup text for the frame under local x; empty before the first frame. */
    std::vector<std::pair<String, Colour>> describeFrameAt(int x);
    void showFrameHover();
    void hideFrameHover();

    std::unique_ptr<Component> frameHover_;
    std::optional<Point<float>> hoverMouse_;  // where the mouse last moved to over the clip
    friend class PsgClipPaintingTest;

    TrackPitchAxis& pitchAxis_;

    /** The noise band, pre-rendered once per height at full opacity and one pixel wide: each frame's
        band is a stretched blit of it, not a gradient evaluated per pixel. */
    Image noiseBand_;

    // void onVBlank() {
    //     // Throttle to ~30fps (skip every other vblank on 60Hz display)
    //     if (++vblankCounter_ < vblankDivider_)
    //         return;
    //     vblankCounter_ = 0;

    //     if (needsRepaint_) {
    //         needsRepaint_ = false;
    //         repaint();
    //     }
    // }

    // // Mark for repaint on next VBlank instead of immediate
    // void visibilityChanged() override {
    //     MidiClipComponent::visibilityChanged();
    //     needsRepaint_ = true;
    // }

    // void moved() override {
    //     MidiClipComponent::moved();
    //     needsRepaint_ = true;
    // }

    // void resized() override {
    //     MidiClipComponent::resized();
    //     needsRepaint_ = true;
    // }

    GUIPaintMeasurer paintMeasurer_;
    // VBlankAttachment vblankAttachment_;
    // bool needsRepaint_ = true;
    // int vblankCounter_ = 0;
    // int vblankDivider_ = 2;  // 60Hz / 2 = 30fps
};

/** A PSG clip's header: fps and clock warnings, tuning and key, and the channel legend. */
class PsgClipHeader : public ClipHeader,
                      private juce::ValueTree::Listener {
public:
    PsgClipHeader(EditViewState&, te::Clip::Ptr);
    ~PsgClipHeader() override;

    void mouseDown(const MouseEvent& e) override;

    /** A B C E N swatches from area's left edge, each area's height tall. */
    void paintLegend(Graphics& g, Rectangle<int> area) override;

protected:
    StringArray getWarnings() override;
    String getInfo() override;
    int getLegendWidth() override;

private:
    void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) override;
};

//==============================================================================
/** The channel legend on its backing, for views without clip headers (the Player). */
class PsgLegendComponent : public Component {
public:
    PsgLegendComponent();
    void paint(Graphics& g) override;
};

}  // namespace MoTool
