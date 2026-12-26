#pragma once

#include <JuceHeader.h>

#include <array>

namespace MoTool::uZX {

//==============================================================================
/**
    Performance MIDI: what an instrument is played, by a keyboard, a clip or a controller, and how it reads
    the channels of it. See docs/design/midi-ay-pipeline.md.
*/

/** Sets up JUCE's bookkeeping of the notes an instrument is played: which are held, each with the pressure and
    the timbre (controller 74) of the channel it was played on.

    To JUCE every channel is an ordinary one with any number of notes, whichever way PerformanceBends reads the
    wheels: a channel's pressure and timbre go to the note last played on it, its pedals hold its own notes and
    an all-notes-off ends them. The bend of a note is PerformanceBends' to say: whoever keeps the notes with
    JUCE gives it no message that PerformanceBends takes, as MPEInstrumentFx::handleMidiEvent does. */
void setUpPerformanceInput(juce::MPEInstrument& instrument);

//==============================================================================
/**
    The pitch wheels of performance MIDI: where the wheel of each channel is, and how far it bends which notes.
    The one place that knows what the two ways an instrument reads its channels are to a wheel; what they are
    to a note's priority is performancePriority's to say, below:

    - As MPE, the lower zone that the stream is too (notePitchBendRange). On the channels 2 to 16, where a clip
      in MPE mode and an MPE controller play a note each, a wheel bends the notes of its own channel, by up to
      48 semitones. The wheel of channel 1, where a keyboard plays, bends every note by up to 2 semitones: the
      notes of channel 1, and the others on top of their own bend.
    - With every channel an ordinary one: a wheel bends the notes of its own channel, by up to 2 semitones.

    A wheel bends all the notes it reaches alike, and a note that starts takes the wheels as they stand.

    Those are the depths until a sender says its own, with MIDI's pitch bend sensitivity: the registered
    parameter 0, which the controllers 101 and 100 choose, and whose semitones controller 6 has and cents
    controller 38. With every channel an ordinary one it sets the depth of its own channel's wheel. As MPE, on
    channel 1 it sets the depth of the wheel that bends every note. On the channels 2 to 16 it is taken and not
    followed: a clip's bends are written for 48 semitones whatever a sender says, and a clip's notes and a
    controller's share those channels. Nothing saves a depth: its sender says it again.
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
/** The priority of a note played on a channel, 1 to 16, until controller 86 on that channel sets another: who
    plays when more notes sound than the chip has channels. The one place that knows what the two ways an
    instrument reads its channels are to it:

    - As MPE, the same for every note. A channel is where a note landed, not its rank: a clip's notes are dealt
      the channels 2 to 16 by the keys that came before them, and a keyboard and a click on a note play on
      channel 1. The value is the middle of the controller's range, so controller 86 can put a channel's notes
      over the others or under them.
    - With every channel an ordinary one, the channel's number: the higher channel plays first.
*/
constexpr int performancePriority(bool mpe, int channel) noexcept {
    return mpe ? 64 : channel;
}

}  // namespace MoTool::uZX
