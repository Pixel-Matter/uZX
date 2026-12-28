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
    /** Called by VoiceManager when a new note starts on this voice. Its patch is asked for once, here. */
    void noteStarted() {
        player.noteOn(this->midiFx.patchFor(this->currentlyPlayingNote.midiChannel), noteFrameRate);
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

    /** Plays the next frame, of this number since the start of time, with its channel's mod wheel at 0..1: adds a
        voice to it for each layer that has an oscillator on, numbered as its part, or ends the note once its patch
        has. `direct` is given each voice as it is played, before the patch, to change what its channel's
        controllers say. */
    template <typename Direct>
    void renderFrame(NoteFrame& frame, int number, float modWheel, Direct&& direct) {
        const auto& note = this->currentlyPlayingNote;
        const auto pressure = note.pressure.asUnsignedFloat();
        player.nextFrame({.key = static_cast<double>(note.initialNote),
                          .velocity = note.noteOnVelocity.asUnsignedFloat(),
                          .pressure = pressure,
                          .timbre = note.timbre.asUnsignedFloat(),
                          .modWheel = modWheel,
                          .frame = number});

        // The frame a note starts in always goes out, so the note is heard to start
        if (player.isFinished() && !triggerNote) {
            player.reset();
            this->clearCurrentNote();
            return;
        }

        // The first layer last: to the mixer the later of two is the better
        for (size_t layer = player.patch().numLayers; layer-- > 0;) {
            if (player.isFinished(layer) && !triggerNote)
                continue;
            NoteVoice voice {
                .channel = note.midiChannel,
                .key = note.initialNote,
                .part = static_cast<int>(layer),
                .pitch = note.initialNote + note.totalPitchbendInSemitones,
                .level = note.noteOnVelocity.asUnsignedFloat(),
                .attack = triggerNote,
                // Not in the frame it starts in: a note that is let go before its first frame is still heard to start
                .released = this->isPlayingButReleased() && !triggerNote,
                .timbre = player.timbre(layer),
            };
            direct(voice);
            player.render(layer, voice);
            // A layer that is silent leaves its channel to others
            if (const auto& t = voice.timbre; !(t.tone || t.noise || t.envelope || t.drivesEnvelope))
                continue;
            // The instrument's law from before it had a patch: velocity scales what the patch leaves of the level,
            // and pressure is added beside it, both under the layer's Level. As modifiers they come on top of that.
            voice.level = jlimit(0.0f, 1.0f, voice.level + player.patch().layers[layer].level * pressure);
            frame.add(voice);
        }
        triggerNote = false;
    }

private:
    PatchPlayer player;
    bool triggerNote = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChipInstrumentVoice)
};

}  // namespace MoTool::uZX
