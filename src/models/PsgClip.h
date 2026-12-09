#pragma once

#include <JuceHeader.h>
#include <memory>

#include "ClipTimers.h"
#include "CustomClip.h"
#include "PsgList.h"
#include "../formats/psg/PsgFile.h"
#include "tuning/TuningDetector.h"

#include <array>
#include <optional>
#include <utility>
#include <vector>

namespace te = tracktion;

namespace MoTool {

class PsgClip : public te::MidiClip, public CustomClip {
public:
    using Ptr = juce::ReferenceCountedObjectPtr<PsgClip>;

    PsgClip(const juce::ValueTree& v, te::EditItemID id, te::ClipOwner& parent_)
        : te::MidiClip(v, id, parent_)
        , timers_(state)
    {}

    void initialise() override;

    String getSelectableDescription() override;

    Colour getDefaultColour() const override {
        return Colours::blue;
    }

    /** Colour a new clip gets on the track at this index: hues rotate in
        OKLCH at constant lightness and chroma. */
    static Colour colourForTrackIndex(int trackIndex);

    PsgList& getPsg() const noexcept {
        jassert(psgList != nullptr);
        return *psgList;
    }

    /** The clip's timers, as a TAYM has them: timed register writes between its frames. Empty for a plain
        PSG clip. */
    ClipTimers& getTimers() noexcept { return timers_; }
    const ClipTimers& getTimers() const noexcept { return timers_; }

    /** The MIDI that plays the clip: its frames as PSG controllers, and its timers' commands with them. */
    [[nodiscard]] juce::MidiMessageSequence createPlaybackMidiSequence(te::MidiList::TimeBase);

    /** Calls fn(from, to, data) for each stretch of machine frames, from `from` to before `to`, in which the
        chip's parameters stay the same: a stored frame's, with the volumes the timers running then hold.
        The last stretch ends at `endIndex`. What the clip's notes are ranged and counted from. */
    template <typename Fn>
    void forEachSoundingState(int endIndex, Fn&& fn) const {
        const auto& frames = getPsg().getFrames();
        for (int i = 0; i < frames.size(); ++i) {
            const int start = frames[i]->getFrameIndex();
            const int end = i + 1 < frames.size() ? frames[i + 1]->getFrameIndex() : endIndex;
            timers_.forEachStretch(start, end, [&] (int from, int to) {
                auto data = frames[i]->getData();
                timers_.applyVolumes(data, from);
                fn(from, to, data);
            });
        }
    }

    /** Empty frames inside the clip before its first frame: the clip starts on a bar line and the
        tune that many frames later, as a bar that begins with rests before a pickup. A clip's
        offset cannot do it: the engine holds an offset at zero or more, so a clip never starts
        before its content. Frame indices stay the tune's own. */
    int getLeadInFrames() const { return juce::jmax(0, (int) state.getProperty(IDs::psgLeadIn, 0)); }
    void setLeadInFrames(int frames, juce::UndoManager*);

    /** The clip's frames as a register dump at the rate the clip plays at, a frame per frame index
        up to the last one that changes a register: the registers that changed, and the envelope
        shape wherever it restarts. What the tempo detection reads. */
    uZX::PsgData getRegisterDump() const;

    /** Returns the normalized pitch range across all frames in the clip.
        Cached and automatically invalidated when PSG data changes. */
    juce::Range<float> getPitchRange() const;
    /** False when the clip draws no note: getPitchRange() is then the whole axis, which says nothing. */
    bool hasPitches() const { getPitchRange(); return hasPitches_; }

    //==============================================================================
    /** The clips of this clip's tune, this one included: the PSG clips of its edit imported
        with it, such as the chips of a Turbo Sound tune. Just this one when it came alone. */
    juce::Array<PsgClip*> getTuneClips() const;
    /** Makes the clips one tune: tuning and key are detected, and chosen, over all of them. */
    static void linkAsOneTune(const juce::Array<PsgClip*>& clips);

    /** Tuning table and key detection over the tune's clips (see getTuneClips), run once
        per change of their histograms. */
    const TuningDetection& getTuningDetection() const;
    /** Advances whenever getTuningDetection() is recomputed. */
    int getTuningDetectionRevision() const { getTuningDetection(); return detectionRevision_; }
    /** This clip's own pitches, cached until its data or its end frame (clip offset and
        length at the effective frame rate) changes. */
    const PitchHistogram& getPitchHistogram() const;

    /** The grid and key in effect: the user's choice stored in the clip state, else the
        detection. A stored choice this build cannot read (an unknown table name, an A4 or
        tonic out of range) is ignored. A clip without audible pitches has neither table
        nor key unless the user chose one. `uncertain` is a detection tie no choice settled. */
    struct Tuning {
        PeriodGrid grid;    // empty when there is no table
        String tableLabel;  // empty when there is no table
        std::optional<BuiltinTuningType> table;  // set when a built-in table is in effect
        std::optional<TuningFit> fit;            // set when a fitted tuning is in effect
        DetectedKey key;    // meaningful only when hasKey
        /** The 24 keys ranked on this grid: a chosen table names the notes differently
            from the detected one, so the ranking follows the grid in effect. */
        std::vector<DetectedKey> keys;
        bool keyTie = false;  // on this grid; meaningless without notes
        bool hasKey = false;
        bool tableChosen = false;
        bool keyChosen = false;
        bool uncertain = false;
        int revision = 0;   // changes whenever any field above may have changed

        /** The clip's key, or `projectKey` for a clip without one. */
        DetectedKey keyOr(const DetectedKey& projectKey) const { return hasKey ? key : projectKey; }
    };

    /** Cached until the detection or the clip's tuning properties change. */
    const Tuning& getTuning() const;

    /** A choice applies to every clip of the tune. */
    void chooseTuningTable(BuiltinTuningType table);
    /** A fitted tuning, from TuningDetection::fits or re-expressed by atClock(). */
    void chooseFit(const TuningFit& fit);
    void chooseKey(const DetectedKey& key);
    void clearTuningChoice();

    static Ptr insertTo(
        te::ClipOwner& owner,
        uZX::PsgFile& psgFile,
        te::ClipPosition position
    );

    static Ptr insertTo(
        te::ClipOwner& owner,
        uZX::PsgData& data,
        te::ClipPosition position,
        String name = {}
    );

protected:
    // Tracktion rebuilds playback when its own clip types move or their notes change. A PSG clip's
    // events come from its PSG list, so it asks for the rebuild when the list or its position changes.
    void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeChildAdded(juce::ValueTree&, juce::ValueTree&) override;
    void valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree&, int) override;

private:
    /** Reads the timers again and tells whoever draws the clip. */
    void timersChanged();

    /** The PSG list's tree or one inside it: frames, frame rate, frames per beat. */
    bool isInPsgList(const juce::ValueTree&) const;

    std::unique_ptr<PsgList> psgList;
    ClipTimers timers_;
    mutable juce::Range<float> cachedPitchRange_ { 0.0f, 1.0f };
    mutable bool hasPitches_ = false;
    mutable int pitchRangeVersion_ = -1;
    mutable std::optional<PitchHistogram> histogram_;
    mutable std::pair<int, int> histogramKey_ {-1, -1};  // data version, end frame
    mutable int histogramRevision_ = 0;
    mutable std::optional<TuningDetection> detection_;
    mutable std::vector<std::pair<const PsgClip*, int>> detectionKey_;  // tune clips and histogram revisions
    mutable int detectionRevision_ = 0;
    mutable std::optional<Tuning> tuning_;
    mutable int tuningDetectionRevision_ = -1;
    mutable std::array<juce::var, 7> tuningChoice_;
    mutable int tuningRevision_ = 0;

    Tuning resolveTuning() const;
    int getHistogramEndIndex() const;
    PitchHistogram buildPitchHistogram(int endIndex) const;

    void loadFrom(uZX::PsgData &data);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PsgClip)
};

/** Tuning table and key detected over clips that play together, such as the chips of a
    Turbo Sound tune: each chip plays only part of the music, the key is in all of them. */
TuningDetection detectTuningTogether(const juce::Array<PsgClip*>& clips);

}  // namespace MoTool