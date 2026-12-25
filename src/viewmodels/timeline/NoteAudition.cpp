#include "NoteAudition.h"

namespace MoTool {

NoteAudition::~NoteAudition() {
    stop();
}

void NoteAudition::play(tracktion::AudioTrack& onTrack, tracktion::MidiChannel onChannel, int keyToPlay, int velocity) {
    stopTimer();
    if (track == onTrack && channel == onChannel && key == keyToPlay)
        return;
    stop();
    if (! onChannel.isValid() || keyToPlay < 0 || keyToPlay > 127)
        return;
    // Whatever the engine's switch for guide notes says: this note was asked for. With a velocity of 0 it
    // would be the end of a note
    const bool stopOthersFirst = false, whateverTheSetting = true, endsByItself = false;
    onTrack.playGuideNote(keyToPlay, onChannel, jlimit(1, 127, velocity), stopOthersFirst, whateverTheSetting, endsByItself);
    track = &onTrack;
    channel = onChannel;
    key = keyToPlay;
}

void NoteAudition::stop() {
    stopTimer();
    // The engine ends every guide note of the track on that channel: one at a time is all there is
    if (auto* sounding = track.get())
        sounding->turnOffGuideNotes(channel);
    track = nullptr;
    key = -1;
}

void NoteAudition::stopSoon() {
    if (isPlaying())
        startTimer(moment);
}

void NoteAudition::timerCallback() {
    stop();
}

}  // namespace MoTool
