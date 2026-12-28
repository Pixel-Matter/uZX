#pragma once

#include <JuceHeader.h>

namespace MoTool::uZX {

//==============================================================================
/**
    Represents an MPE voice that an MPEEffect can use
    to output MPE MIDI messages emulating chiptune instrument.

    A voice plays a single sound at a time, and a synthesiser holds an array of
    voices so that it can play polyphonically.

    Uses CRTP for compile-time polymorphism to avoid virtual function call overhead
    in audio rendering callbacks.

    Based on JUCE's MPESynthesiserVoice class but for MPE2MPE rather than MPE2Audio.

    @see MPEEffect, MPENote

    @tags{Audio}
*/
template <class Derived, class OwnerMidiFx>
class MPEEffectVoice {
public:
    //==============================================================================
    /** Constructor. */
    MPEEffectVoice(OwnerMidiFx& owner) : midiFx(owner) {}

    /** Default constructor for compatibility. */
    MPEEffectVoice() = delete;

    /** Destructor. */
    ~MPEEffectVoice() = default;

    inline Derived& self() {
        return static_cast<Derived&>(*this);
    }

    inline const Derived& self() const {
        return static_cast<const Derived&>(*this);
    }

    /** Returns the MPENote that this voice is currently playing.
        Returns an invalid MPENote if no note is playing
        (you can check this using MPENote::isValid() or isActive()).
    */
    MPENote getCurrentlyPlayingNote() const noexcept { return currentlyPlayingNote; }

    /** Returns true if the voice is currently playing the given MPENote
        (as identified by the note's initial note number and MIDI channel).
    */
    bool isCurrentlyPlayingNote(MPENote note) const noexcept {
        return isActive() && currentlyPlayingNote.noteID == note.noteID;
    }

    bool isPlayingButReleased() const noexcept {
        return isActive() && currentlyPlayingNote.keyState == MPENote::off;
    }

    /** Returns true if this voice is currently busy playing a sound.
        By default this just checks whether getCurrentlyPlayingNote()
        returns a valid MPE note
    */
    bool isActive() const { return currentlyPlayingNote.isValid(); }

    /** This will be set to an incrementing counter value in MPEEffect::startVoice()
        and can be used to determine the order in which voices started.
    */
    uint32 noteOnOrder = 0;

    /** Which of its owner's instruments it plays: InstrumentSound::instrument of its note. */
    int instrument = 0;

protected:
    //==============================================================================
    /** Resets the state of this voice after a sound has finished playing.

        The subclass must call this when it finishes playing a note and becomes available
        to play new ones.

        It must either call it in the stopNote() method, or if the voice is tailing off,
        then it should call it later during the renderNextBlock method, as soon as it
        finishes its tail-off.

        It can also be called at any time during the render callback if the sound happens
        to have finished, e.g. if it's playing a sample and the sample finishes.
    */
    void clearCurrentNote() noexcept {
        currentlyPlayingNote = MPENote();
    }

    //==============================================================================
    double currentPlayRate = 0.0;
    MPENote currentlyPlayingNote;
    OwnerMidiFx& midiFx;

private:
    //==============================================================================
    template <class Voice, class OwnerMidiFxType>
    friend class VoiceManager;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MPEEffectVoice)
};


}  // namespace MoTool::uZX
