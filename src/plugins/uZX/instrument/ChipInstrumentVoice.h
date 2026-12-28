#pragma once

#include "../../../chip/PatchPlayer.h"
#include "../midi_effects/MPEEffectVoice.h"
#include "../midi_effects/NoteFrame.h"

namespace MoTool::uZX {

//==============================================================================
/**
    One note of a chip instrument: an MPE note played through the instrument's patch.

    This is the MPE side only. What the patch does to the note, frame by frame, is PatchPlayer's, which
    knows no MIDI: the voice gives it the note's pitch and velocity, and adds the note's pressure after.

    @see MPEEffectVoice, PatchPlayer, ChipInstrumentFx
*/
template <class OwnerMidiFx>
class ChipInstrumentVoice
    : public MPEEffectVoice<ChipInstrumentVoice<OwnerMidiFx>, OwnerMidiFx>
{
public:
    ChipInstrumentVoice(OwnerMidiFx& owner)
        : MPEEffectVoice<ChipInstrumentVoice<OwnerMidiFx>, OwnerMidiFx>(owner) {}

    //==============================================================================
    /** Called by VoiceManager when a new note starts on this voice. The parameters are read once, here. */
    void noteStarted() {
        auto& params = this->midiFx.oscParams;
        ampLevel = params.ampLevel.getLiveValue() / 100.0f;
        player.noteOn(params.patch(), noteFrameRate);
        triggerNote = true;
    }

    /** Called by VoiceManager when the currently playing note stops. */
    void noteStopped(bool allowTailOff) {
        if (allowTailOff)
            player.noteOff();
        else
            player.reset();  // not clearCurrentNote(): the note ends in renderFrame, where the encoder sees it gone
    }

    /** Called when the note's pressure, pitchbend or timbre changes (MPE): each frame reads them from the note. */
    void notePressureChanged() {}
    void notePitchbendChanged() {}
    void noteTimbreChanged() {}

    /** The note as it is played, before the patch: what the next frame starts from. */
    NoteVoice playedVoice() const {
        const auto& note = this->currentlyPlayingNote;
        return {
            .channel = note.midiChannel,
            .key = note.initialNote,
            .pitch = note.initialNote + note.totalPitchbendInSemitones,
            .level = note.noteOnVelocity.asUnsignedFloat(),
            .attack = triggerNote,
            // Not in the frame it starts in: a note that is let go before its first frame is still heard to start
            .released = this->isPlayingButReleased() && !triggerNote,
            .timbre = player.timbre(),
        };
    }

    /** Plays the next frame on the voice as it is played, with what its channel's controllers say: adds it to
        the frame, or ends the note once its patch has. */
    void renderFrame(NoteVoice voice, NoteFrame& frame) {
        player.render(voice);

        // The frame a note starts in always goes out, so the note is heard to start
        if (player.isFinished() && !triggerNote) {
            player.reset();
            this->clearCurrentNote();
            return;
        }
        triggerNote = false;

        // The instrument's law from before it had a patch: velocity scales what the patch leaves of the level,
        // and pressure is added beside it, both under the Level knob. Until velocity and pressure are modifiers.
        const auto pressure = this->currentlyPlayingNote.pressure.asUnsignedFloat();
        voice.level = jlimit(0.0f, 1.0f, ampLevel * (voice.level + pressure));
        frame.add(voice);
    }

private:
    PatchPlayer player;
    float ampLevel = 1.0f;  // the Level knob, 0..1
    bool triggerNote = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChipInstrumentVoice)
};

}  // namespace MoTool::uZX
