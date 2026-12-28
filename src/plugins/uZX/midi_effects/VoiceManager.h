#pragma once

#include <JuceHeader.h>
#include <functional>
#include <tuple>
#include <vector>

#include "MPEEffectVoice.h"
#include "../../../chip/ChipPatch.h"

namespace MoTool::uZX {

/** What a note that starts plays: one of its owner's instruments, by number, and that one's patch as it is now. */
struct InstrumentSound
{
    int instrument = 0;
    ChipPatch patch;
};

//==============================================================================
/**
    Manages voice allocation, deallocation, and stealing algorithms.
    Pure voice management with no MPE-specific logic.

    This class handles:
    - Voice collection management (add/remove/clear)
    - Voice allocation and stealing algorithms
    - The one voice of an instrument that plays a note at a time (ChipPatch::voiceMode)
    - Voice rendering coordination
    - Play rate management for voices

    @see MPEEffect, MPEInstrumentManager
*/
template <class Voice, class OwnerMidiFx>
class VoiceManager {
public:
    //==============================================================================
    VoiceManager(OwnerMidiFx& owner, int numVoices) : midiFx(owner) {
        ensureNumVoices(numVoices);
        setReuseSameVoiceForSameNote(true);
        heldKeys.reserve(128);  // no allocation in a block, for as many keys as anyone holds
    }

    ~VoiceManager() = default;

    void setReuseSameVoiceForSameNote(bool reuse) noexcept {
        reuseSameVoiceForSameNote = reuse;
    }

    bool shouldReuseSameVoiceForSameNote() const noexcept {
        return reuseSameVoiceForSameNote;
    }

    //==============================================================================
    // Voice Collection Management

    /** Adds a new voice to the manager. */
    void addVoice(Voice* newVoice) {
        {
            const ScopedLock sl(voicesLock);
            // newVoice->setCurrentPlayRate(currentPlayRate);
            voices.add(newVoice);
            activeVoicesInOrder.ensureStorageAllocated(voices.size() + 1);
        }

        {
            const ScopedLock sl(stealLock);
            usableVoicesToStealArray.ensureStorageAllocated(voices.size() + 1);
        }
    }

    void ensureNumVoices(int newNumVoices) {
        jassert(newNumVoices >= 0);

        reduceNumVoices(newNumVoices);

        {
            const ScopedLock sl(voicesLock);
            voices.ensureStorageAllocated(newNumVoices + 1);
        }

        while (voices.size() < newNumVoices) {
            addVoice(new Voice(midiFx));
        }
    }

    /** Reduces the number of voices to the specified count. */
    void reduceNumVoices(int newNumVoices) {
        jassert(newNumVoices >= 0);

        const ScopedLock sl(voicesLock);

        while (voices.size() > newNumVoices) {
            if (auto* voice = findFreeVoice({}, true))
                voices.removeObject(voice);
            else
                voices.remove(0);
        }
    }

    /** Returns a voice by index. */
    Voice* getVoice(int index) const {
        const ScopedLock sl(voicesLock);
        return voices[index];
    }

    //==============================================================================
    // Voice Allocation/Deallocation

    /** Finds a free voice for the given note. */
    Voice* findFreeVoice(MPENote noteToFindVoiceFor, bool stealIfNoneAvailable) const {
        const ScopedLock sl(voicesLock);

        if (shouldReuseSameVoiceForSameNote()) {
            for (auto* voice : voices) {
                if (voice->isCurrentlyPlayingNote(noteToFindVoiceFor))
                    return voice;
            }
        }

        for (auto* voice : voices) {
            if (!voice->isActive())
                return voice;
        }

        if (stealIfNoneAvailable)
            return findVoiceToSteal(noteToFindVoiceFor);

        return nullptr;
    }

    /** Finds a voice to steal based on the stealing algorithm. */
    Voice* findVoiceToSteal(MPENote noteToStealVoiceFor = MPENote()) const {
        jassert(voices.size() > 0);

        Voice* low = nullptr;
        Voice* top = nullptr;

        const ScopedLock sl(stealLock);

        usableVoicesToStealArray.clear();

        for (auto* voice : voices) {
            jassert(voice->isActive());

            usableVoicesToStealArray.add(voice);

            struct Sorter {
                bool operator()(const Voice* a, const Voice* b) const noexcept {
                    return a->noteOnOrder < b->noteOnOrder;
                }
            };

            std::sort(usableVoicesToStealArray.begin(), usableVoicesToStealArray.end(), Sorter());

            if (!voice->isPlayingButReleased()) {
                auto noteNumber = voice->getCurrentlyPlayingNote().initialNote;

                if (low == nullptr || noteNumber < low->getCurrentlyPlayingNote().initialNote)
                    low = voice;

                if (top == nullptr || noteNumber > top->getCurrentlyPlayingNote().initialNote)
                    top = voice;
            }
        }

        if (top == low)
            top = nullptr;

        if (noteToStealVoiceFor.isValid())
            for (auto* voice : usableVoicesToStealArray)
                if (voice->getCurrentlyPlayingNote().initialNote == noteToStealVoiceFor.initialNote)
                    return voice;

        for (auto* voice : usableVoicesToStealArray)
            if (voice != low && voice != top && voice->isPlayingButReleased())
                return voice;

        for (auto* voice : usableVoicesToStealArray)
            if (voice != low && voice != top && voice->getCurrentlyPlayingNote().keyState != MPENote::keyDown
                && voice->getCurrentlyPlayingNote().keyState != MPENote::keyDownAndSustained)
                return voice;

        for (auto* voice : usableVoicesToStealArray)
            if (voice != low && voice != top)
                return voice;

        jassert(low != nullptr);

        if (top != nullptr)
            return top;

        return low;
    }

    /** Says that time has moved on: a note that starts from now on was struck after every note before it.

        The notes that start between two calls were struck at one time. They count as struck in the order of
        their keys, the lowest first, and of one key in the order of their channels, whatever order they came
        in: that order is not the player's. A clip's chord comes in the order the engine's sort leaves its
        notes in, which a note added elsewhere in the clip changes. */
    void startNewMoment() noexcept {
        firstOrderOfMoment = lastNoteOnCounter;
        ++moment;
    }

    /** Starts a voice playing the given note: struck after the notes of earlier moments and, among those of
        this moment, in the place of its key (startNewMoment). */
    void startVoice(Voice* voice, MPENote noteToStart, const InstrumentSound& sound) {
        jassert(voice != nullptr);

        voice->currentlyPlayingNote = noteToStart;
        // The notes of this moment above it move one place on, and it takes the place of the lowest of them
        uint32 order = lastNoteOnCounter++;
        for (auto* other : voices) {
            if (other == voice || !other->isActive() || other->noteOnOrder < firstOrderOfMoment)
                continue;
            const auto& its = other->currentlyPlayingNote;
            const bool isAbove = its.initialNote != noteToStart.initialNote ? its.initialNote > noteToStart.initialNote
                                                                             : its.midiChannel > noteToStart.midiChannel;
            if (isAbove) {
                order = jmin(order, other->noteOnOrder);
                ++other->noteOnOrder;
            }
        }
        voice->noteOnOrder = order;
        voice->instrument = sound.instrument;
        voice->noteStarted(sound.patch);
    }

    void addNote(MPENote newNote) {
        const ScopedLock sl(voicesLock);
        const auto sound = midiFx.soundFor(newNote.midiChannel);
        const auto mode = sound.patch.voiceMode;
        Voice* sounding = nullptr;
        if (mode != VoiceModeEnum::Poly) {
            const bool othersAreHeld = getNewestKey(sound.instrument) != nullptr;
            heldKeys.push_back({newNote, sound.instrument, moment, mode == VoiceModeEnum::Legato, sound.patch.glide});
            if (getNewestKey(sound.instrument)->note.noteID != newNote.noteID)
                return;  // struck at one time with a higher one, which is the one that plays
            sounding = takeVoiceOf(sound.instrument, newNote);
            if (sounding != nullptr && othersAreHeld && mode == VoiceModeEnum::Legato) {
                sounding->goOnAs(newNote, sound.patch.glide);
                return;
            }
        }
        if (auto* voice = sounding != nullptr ? sounding : findFreeVoice(newNote, true)) {
            startVoice(voice, newNote, sound);
            if (sounding != nullptr && mode == VoiceModeEnum::Mono)
                voice->glideOver(sound.patch.glide);
        } else {
            DBG("No voice available to play note " << newNote.initialNote);
        }
    }

    /** A key is let go. With Legato the voice goes back to the newest of the keys that are still held. */
    void releaseNote(MPENote finishedNote) {
        const ScopedLock sl(voicesLock);

        std::erase_if(heldKeys, [&](const HeldKey& key) { return key.note.noteID == finishedNote.noteID; });
        for (auto i = voices.size(); --i >= 0;) {
            auto* voice = voices.getUnchecked(i);

            if (!voice->isCurrentlyPlayingNote(finishedNote))
                continue;
            if (const auto* key = getNewestKey(voice->instrument); key != nullptr && key->slurs)
                voice->goOnAs(key->note, key->glide);
            else
                stopVoice(voice, finishedNote, true);
        }
    }

    /** A held note is bent, pressed or moved another way: this is what it is now. */
    void changeNote(MPENote note) {
        const ScopedLock sl(voicesLock);
        for (auto* voice : voices)
            if (voice->isCurrentlyPlayingNote(note)) {
                voice->currentlyPlayingNote = note;
                voice->noteChanged();
            }
        for (auto& key : heldKeys)
            if (key.note.noteID == note.noteID)
                key.note = note;
    }

    /** Stops a voice playing the given note. */
    void stopVoice(Voice* voice, MPENote noteToStop, bool allowTailOff) {
        // DBG("stopVoice " << noteToStop.initialNote << (allowTailOff ? " tail" : " no tail")
        //     << " state = " << noteToStop.keyState
        // );
        jassert(voice != nullptr);

        voice->currentlyPlayingNote = noteToStop;
        voice->noteStopped(allowTailOff);
    }

    //==============================================================================
    // Voice Control

    /** Turns off all voices. */
    void turnOffAllVoices(bool allowTailOff) {
        // DBG("turnOffAllVoices " << (allowTailOff ? " tail off" : " no tail off") << " ===================");
        const ScopedLock sl(voicesLock);

        heldKeys.clear();
        for (auto* voice : voices) {
            voice->currentlyPlayingNote.noteOffVelocity = MPEValue::from7BitInt(64);
            voice->currentlyPlayingNote.keyState = MPENote::off;
            voice->noteStopped(allowTailOff);
        }
    }

    //==============================================================================
    // Play Rate Management

    /** Sets the current play rate for all voices. */
    void setCurrentPlayRate(double newRate) {
        if (!approximatelyEqual(currentPlayRate, newRate)) {
            const ScopedLock sl(voicesLock);

            turnOffAllVoices(false);
            currentPlayRate = newRate;

            for (auto* voice : voices)
                voice->setCurrentPlayRate(newRate);
        }
    }

    /** Returns the current play rate. */
    double getPlayRate() const noexcept { return currentPlayRate; }

    //==============================================================================
    // Voice Finding Utilities

    /** Calls a function for each active voice, in the order their notes were struck (startVoice): a voice is
        where a note found room, and a key struck again keeps the voice it had. */
    void forEachActiveVoice(std::function<void(Voice*)> callback) {
        const ScopedLock sl(voicesLock);

        activeVoicesInOrder.clearQuick();
        for (auto* voice : voices) {
            if (!voice->isActive())
                continue;
            int place = activeVoicesInOrder.size();
            while (place > 0 && activeVoicesInOrder.getUnchecked(place - 1)->noteOnOrder > voice->noteOnOrder)
                --place;
            activeVoicesInOrder.insert(place, voice);
        }

        for (auto* voice : activeVoicesInOrder)
            callback(voice);
    }

private:
    //==============================================================================
    /** A key that is held of an instrument that plays one note at a time, whether that note sounds or not. */
    struct HeldKey
    {
        MPENote note;
        int instrument = 0;
        uint32 moment = 0;   // it was struck in: startNewMoment
        bool slurs = false;  // it gets the voice again when those struck after it are let go
        float glide = 0.0f;
    };

    /** The key of an instrument that was struck last, of those struck at one time the highest. */
    const HeldKey* getNewestKey(int instrument) const {
        const auto rank = [](const HeldKey& key) {
            return std::tuple(key.moment, key.note.initialNote, key.note.midiChannel);
        };
        const HeldKey* newest = nullptr;
        for (const auto& key : heldKeys)
            if (key.instrument == instrument && (newest == nullptr || rank(key) > rank(*newest)))
                newest = &key;
        return newest;
    }

    /** The voice of an instrument that is to have one, for a note to take: its newest, if it has any. Others it has
        from when it had many end now, as does a voice of another instrument that fades as the same note. */
    Voice* takeVoiceOf(int instrument, MPENote note) {
        Voice* newest = nullptr;
        for (auto* voice : voices) {
            if (!voice->isActive())
                continue;
            if (voice->instrument != instrument) {
                if (voice->isCurrentlyPlayingNote(note))
                    voice->noteStopped(false);
            } else if (newest == nullptr || newest->noteOnOrder < voice->noteOnOrder) {
                if (newest != nullptr)
                    newest->noteStopped(false);
                newest = voice;
            } else {
                voice->noteStopped(false);
            }
        }
        return newest;
    }

    OwnedArray<Voice> voices;
    mutable CriticalSection voicesLock;
    OwnerMidiFx& midiFx;

    std::atomic<bool> reuseSameVoiceForSameNote {true};
    uint32 lastNoteOnCounter = 0;
    uint32 firstOrderOfMoment = 0;  // the noteOnOrder of the first note of this moment: startNewMoment
    uint32 moment = 0;
    std::vector<HeldKey> heldKeys;
    double currentPlayRate = 0.0;
    Array<Voice*> activeVoicesInOrder;  // forEachActiveVoice's, with room for every voice: no allocation in a block

    // Voice stealing optimization
    mutable CriticalSection stealLock;
    mutable Array<Voice*> usableVoicesToStealArray;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VoiceManager)
};


}  // namespace MoTool::uZX