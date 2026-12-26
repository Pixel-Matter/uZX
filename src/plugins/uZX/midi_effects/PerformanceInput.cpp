#include "PerformanceInput.h"

#include "NoteFrame.h"

namespace MoTool::uZX {

void setUpPerformanceInput(juce::MPEInstrument& instrument) {
    // JUCE's legacy mode, on all sixteen channels. Which note of a channel its wheel, pressure and timbre go to
    // is JUCE's default
    instrument.enableLegacyMode(notePitchBendRange(1));
}

}  // namespace MoTool::uZX
