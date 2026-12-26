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
    an all-notes-off ends them. JUCE is given no pitch wheel: the bend of a note is PerformanceBends' to say. */
void setUpPerformanceInput(juce::MPEInstrument& instrument);

//==============================================================================
/**
    The pitch wheels of performance MIDI: where the wheel of each channel is, and how far it bends which notes.
    The one place that knows the two ways an instrument reads its channels:

    - As MPE, the lower zone that the stream is too (notePitchBendRange). On the channels 2 to 16, where a clip
      in MPE mode and an MPE controller play a note each, a wheel bends the notes of its own channel, by up to
      48 semitones. The wheel of channel 1, where a keyboard plays, bends every note by up to 2 semitones: the
      notes of channel 1, and the others on top of their own bend.
    - With every channel an ordinary one: a wheel bends the notes of its own channel, by up to 2 semitones.

    A wheel bends all the notes it reaches alike, and a note that starts takes the wheels as they stand.
*/
class PerformanceBends
{
public:
    /** Reads the channels as MPE, or each as an ordinary one. The wheels stay where they are. */
    void setMpe(bool mpe) noexcept { mpe_ = mpe; }
    bool isMpe() const noexcept { return mpe_; }

    /** Takes a pitch wheel message. Returns false for any other. */
    bool decode(const juce::MidiMessage& m) noexcept;

    /** The semitones a note played on a channel, 1 to 16, is bent by now. */
    double getBend(int channel) const noexcept;

private:
    bool mpe_ = true;
    std::array<double, 16> wheels_{};  // -1 to 1, by channel
};

}  // namespace MoTool::uZX
