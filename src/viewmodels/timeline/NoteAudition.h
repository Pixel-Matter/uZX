#pragma once

#include <JuceHeader.h>

namespace MoTool {

//==============================================================================
/**
    A note tried by hand: it sounds through a track's devices, as a key held on a keyboard does, until it is
    stopped. It is no note of a clip: nothing is written, and what the transport plays goes on beside it.

    One note at a time. play() ends the note that sounds, on whatever track it does, before it strikes
    another; a key that sounds already is not struck again. stop() ends the note, stopSoon() ends it a moment
    later, for a note nobody holds (a key press, a double-click), and so does the destructor. A track that
    is gone by then is left alone.

    The note is one of the engine's guide notes (tracktion::AudioTrack::playGuideNote), a live message into
    the track's playback graph. With the transport stopped it is heard where the edit has a playback context,
    as the app's edits have.
*/
class NoteAudition : private juce::Timer
{
public:
    NoteAudition() = default;
    ~NoteAudition() override;

    /** How long a note sounds on after stopSoon(), in ms. */
    static constexpr int moment = 250;

    /** The MIDI channel to try a clip's note on: channel 1, where a keyboard plays. A clip in MPE mode plays
        its notes on channels 2 to 16, so the end of a tried note ends no note of the clip on the same key. */
    static tracktion::MidiChannel getLiveChannel() { return tracktion::MidiChannel(1); }

    /** Strikes a key on a track, after ending the note that sounds. The same key on the same track and
        channel sounds on, and is held from now: a stop that was to come soon does not come. */
    void play(tracktion::AudioTrack& track, tracktion::MidiChannel channel, int key, int velocity);
    /** Ends the note that sounds, if one does. */
    void stop();
    /** Ends the note that sounds a moment from now, unless it is struck or stopped before that. */
    void stopSoon();

    bool isPlaying() const { return track_ != nullptr; }

private:
    void timerCallback() override;

    tracktion::SafeSelectable<tracktion::AudioTrack> track_;  // of the note that sounds
    tracktion::MidiChannel channel_;
    int key_ = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NoteAudition)
};

}  // namespace MoTool
