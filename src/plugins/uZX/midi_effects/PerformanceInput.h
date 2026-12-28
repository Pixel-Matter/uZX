#pragma once

#include <JuceHeader.h>

#include <array>
#include <optional>

namespace MoTool::uZX {

//==============================================================================
/**
    Performance MIDI: what an instrument is played, by a keyboard, a clip or a controller, and how it reads
    the channels of it. See docs/design/midi-ay-pipeline.md.
*/

/** Sets up JUCE's bookkeeping of the held notes, each with its channel's pressure and timbre (controller 74).
    To JUCE every channel is an ordinary one, whichever way PerformanceBends reads the wheels, and it is given
    no message that PerformanceBends takes. */
void setUpPerformanceInput(juce::MPEInstrument& instrument);

//==============================================================================
/**
    The pitch wheels of performance MIDI: where the wheel of each channel is, and how far it bends which notes.
    The one place that knows what the two ways an instrument reads its channels are to a wheel:

    - As MPE, the lower zone that the stream is too (notePitchBendRange): a wheel of the channels 2 to 16
      bends the notes of its own channel, by up to 48 semitones, and the wheel of channel 1 every note, by up
      to 2.
    - With every channel an ordinary one: a wheel bends the notes of its own channel, by up to 2 semitones.

    A sender's pitch bend sensitivity (registered parameter 0) sets another depth, which is not saved. As MPE it
    is followed on channel 1 alone: a clip's bends are written for 48 semitones whatever a sender says.
*/
class PerformanceBends
{
public:
    PerformanceBends() noexcept { setMpe(true); }

    /** Reads the channels as MPE, or each as an ordinary one. The wheels stay where they are, and their depths
        return to what that way starts with. */
    void setMpe(bool mpe) noexcept;
    bool isMpe() const noexcept { return mpe_; }

    /** Takes a pitch wheel message, or a controller of the parameters a sender chooses and sets (6, 38 and 98
        to 101), of which pitch bend sensitivity sets a depth where it is followed. Returns false for any other
        message. */
    bool decode(const juce::MidiMessage& m) noexcept;

    /** The semitones a note played on a channel, 1 to 16, is bent by now. */
    double getBend(int channel) const noexcept;

private:
    bool mpe_ = true;
    std::array<double, 16> wheels_{};  // -1 to 1, by channel
    std::array<double, 16> depths_{};  // the semitones of a wheel at full throw, by channel
    juce::MidiRPNDetector parameters_;  // which parameter each channel has chosen
};

//==============================================================================
/** Which instrument of the project's palette each channel of performance MIDI selects, by a controller
    (InstrumentPalette::selectorController). An all-notes-off or an all-sound-off, as a stop or a jump sends, forgets
    the channel's: what is played by hand after a clip is not the clip's last instrument. */
class InstrumentSelectors
{
public:
    /** Takes a selector. Returns false for any other message, also one that ends the channel's notes, which it
        reads and leaves to the notes. */
    bool decode(const juce::MidiMessage& m) noexcept;
    void reset() noexcept { slots_ = {}; }

    /** The slot a note that starts on a channel, 1 to 16, plays; none where no selector said. As MPE, a channel without one of
        its own has channel 1's, the zone's. */
    std::optional<int> get(int channel, bool mpe) const noexcept;

private:
    std::array<std::optional<int>, 16> slots_{};  // by channel
};

//==============================================================================
/** Where the mod wheel (controller 1) of each channel of performance MIDI is, 0..1. A reset of a channel's controllers
    returns its wheel. */
class ModWheels
{
public:
    /** Takes a wheel's message. Returns false for any other, also a reset, which it reads and leaves to the others. */
    bool decode(const juce::MidiMessage& m) noexcept;

    /** The wheel of a note played on a channel, 1 to 16. As MPE that is channel 1's, the zone's, where it is further up. */
    float get(int channel, bool mpe) const noexcept;

private:
    std::array<float, 16> wheels_{};  // by channel
};

//==============================================================================
/** The priority of a note played on a channel, 1 to 16, until controller 86 on that channel sets another: who
    plays when more notes sound than the chip has channels.

    - As MPE, the same for every note, as a channel is where a note landed and not its rank: the middle of the
      controller's range, so controller 86 can put a channel over the others or under them.
    - With every channel an ordinary one, the channel's number: the higher channel plays first. */
constexpr int performancePriority(bool mpe, int channel) noexcept {
    return mpe ? 64 : channel;
}

}  // namespace MoTool::uZX
