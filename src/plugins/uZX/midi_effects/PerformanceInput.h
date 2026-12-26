#pragma once

#include <JuceHeader.h>

namespace MoTool::uZX {

//==============================================================================
/**
    Performance MIDI: what an instrument is played, by a keyboard, a clip or a controller, and how it reads
    the channels of it. See docs/design/midi-ay-pipeline.md.
*/

/** How an instrument reads the channels of the MIDI it is played, performance MIDI. It sets up JUCE's
    bookkeeping of the notes, and is the one place that says so.

    Every channel is an ordinary one, with any number of notes. Its pitch wheel bends by the range of channel 1
    of the stream, a keyboard's, and goes with its pressure and timbre to the note last played on the channel. */
void setUpPerformanceInput(juce::MPEInstrument& instrument);

}  // namespace MoTool::uZX
