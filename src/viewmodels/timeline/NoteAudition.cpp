#include "NoteAudition.h"

namespace MoTool {

NoteAudition::~NoteAudition() {
    stop();
}

void NoteAudition::play(tracktion::AudioTrack& track, tracktion::MidiChannel channel, int key, int velocity) {
    stopTimer();
    if (track_ == track && channel_ == channel && key_ == key)
        return;
    stop();
    if (! channel.isValid() || key < 0 || key > 127)
        return;
    // Whatever the engine's switch for guide notes says: this note was asked for. With a velocity of 0 it
    // would be the end of a note
    const bool stopOthersFirst = false, whateverTheSetting = true, endsByItself = false;
    track.playGuideNote(key, channel, jlimit(1, 127, velocity), stopOthersFirst, whateverTheSetting, endsByItself);
    track_ = &track;
    channel_ = channel;
    key_ = key;
}

void NoteAudition::stop() {
    stopTimer();
    // The engine ends every guide note of the track on that channel: one at a time is all there is
    if (auto* sounding = track_.get())
        sounding->turnOffGuideNotes(channel_);
    track_ = nullptr;
    key_ = -1;
}

void NoteAudition::stopSoon() {
    if (isPlaying())
        startTimer(moment);
}

void NoteAudition::timerCallback() {
    stop();
}

}  // namespace MoTool
