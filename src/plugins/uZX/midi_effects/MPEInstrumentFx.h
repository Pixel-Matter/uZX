#pragma once

#include <JuceHeader.h>

#include <array>
#include <atomic>
#include <optional>

#include "MidiEffect.h"
#include "MPEEffectVoice.h"
#include "NoteFrame.h"
#include "PerformanceInput.h"
#include "VoiceManager.h"


namespace MoTool::uZX {

namespace te = tracktion;

template <class Voice, class OwnerMidiFx>
class MPEInstrumentFx : public MPEInstrument::Listener {
public:
    // As many voices as the wire carries: which of them the chip plays is the mixer's to choose
    MPEInstrumentFx(OwnerMidiFx& owner)
        : voices(owner, NoteEncoder::maxVoices)
    {
        setUpPerformanceInput(mpeInstrument);
        mpeInstrument.addListener(this);
    }

    ~MPEInstrumentFx() override {
        mpeInstrument.removeListener(this);
    }

    // Handle all notes off
    void turnOffAllVoices(bool allowTailOff = false) {
        voices.turnOffAllVoices(allowTailOff);
        mpeInstrument.releaseAllNotes();
    }

    /** Reads the channels of the MIDI it is played as MPE, which it does until told otherwise, or each as an
        ordinary channel: see PerformanceBends. Safe to call from any thread while blocks are processed: the
        next block ends the notes that sound, and reads its MIDI the new way, with the wheels' depths as that
        way starts with them. */
    void setMpe(bool mpe) noexcept { mpe_.store(mpe); }
    bool isMpe() const noexcept { return mpe_.load(); }

    /** The palette's slot that was selected for the notes that start now on a channel, if one was. Of the audio
        thread. */
    std::optional<int> getSelectedSlot(int channel) const noexcept { return selectors.get(channel, bends.isMpe()); }

    //==========================================================================
    // Render

    // Renders the frames that start in the range, each active voice in the order the notes were struck, those
    // of one time in the order of their keys (VoiceManager::startNewMoment). What a voice adds to the frame has
    // the priority of a note of the channel it was played on (performancePriority), and the controllers of that
    // channel give it its timbre and pan, and another priority if they have one, before it plays its instrument
    // on that. The encoder sends what changed. A voice says whether its key was let go; where
    // that puts it among the others is the reader's to say (NoteDecoder).
    // Frames sit on a grid counted from the start of time, whatever the block size.
    void renderNextSubBlock(MidiBufferContext& c) {
        const auto step = roundToInt(c.sampleRate / noteFrameRate);
        const auto timeSamples = roundToInt(c.playPosition.inSeconds() * c.sampleRate);
        const int remainder = timeSamples % step;
        const auto first = remainder == 0 ? 0 : step - remainder;

        for (auto s = first; s < c.end(); s += step) {
            if (s < c.start)
                continue;
            NoteFrame frame;
            voices.forEachActiveVoice([&](auto* voice) {
                const float modWheel = modWheels.get(voice->getCurrentlyPlayingNote().midiChannel, bends.isMpe());
                voice->renderFrame(frame, (timeSamples + s) / step, modWheel, [this](NoteVoice& played) {
                    played.priority = performancePriority(bends.isMpe(), played.channel);
                    controllers.applyTo(played);
                });
            });
            controllers.takeRestarts(frame);
            encoder.encode(frame, c.buffer, s / c.sampleRate);
        }
    }

    void handleMidiEvent(const MidiMessage& m) {
        // DBG("MPEInstrumentFx::handleMidiEvent: " << m.getDescription()
        //     << " at " << m.getTimeStamp()
        // );
        if (takeBend(m) || selectors.decode(m) || modWheels.decode(m))
            return;
        // Of the stream's controllers JUCE is given the reset alone, which ends a channel's notes: it would read
        // 70, the envelope shape, as a pressure, and 102 as the fine part of that pressure
        if (controllers.decode(m) && ! m.isResetAllControllers())
            return;
        mpeInstrument.processNextMidiEvent(m);

        if (m.isProgramChange())
            handleProgramChange(m.getChannel(), m.getProgramChangeNumber());
    }

    void operator()(MidiBufferContext& c) {
        int currentSample = c.start;

        // A note is bent the way its channel was read when it started, so none sounds on into the other way
        if (const bool mpe = mpe_.load(); mpe != bends.isMpe()) {
            turnOffAllVoices(false);
            bends.setMpe(mpe);
        }

        if (c.isAllNotesOff()) {
            turnOffAllVoices(false);
            selectors.reset();
            // but do not return, there may be messages after all notes off
        }

        // if (c.buffer.isNotEmpty()) {
        //     DBG("\n> --- " << c.processStartTime() << " - " << c.processEndTime() << " --- (" << c.duration() << " duration) ---");
        // }

        te::MidiMessageArray midiOut;
        MidiBufferContext outBlock {
            midiOut,
            c.start,
            c.length,
            c.playPosition,
            c.sampleRate
        };

        // What is outside the range, or behind a later message, is left out. A plugin's block has neither:
        // MidiFxPluginBase hands it over fitted (fitToBlock), so of an engine block every message is played.
        // The notes on one sample were struck at one time, and the voices are told when the time moves on
        voices.startNewMoment();
        for (auto& m : c.buffer) {
            auto eventSample = c.getSampleForTimeRel(m.getTimeStamp());
            if (eventSample < currentSample) {
                continue;
            }
            if (eventSample >= c.end()) {
                break;
            }
            // if (m.getTimeStamp() > time.inSeconds()) {
            if (eventSample > currentSample) {
                // render block from last time to current event
                auto subBlock = outBlock.sliced(currentSample, eventSample - currentSample);
                renderNextSubBlock(subBlock);
                currentSample = eventSample;
                voices.startNewMoment();
            }
            handleMidiEvent(m);
            // DBG("> " << m.getDescription()
            //     << " at " << m.getTimeStamp() + c.playPosition.inSeconds()
            //     << " local " << m.getTimeStamp());
        }
        // render block from last time to end of buffer
        auto subBlock = outBlock.sliced(currentSample, c.end() - currentSample);
        renderNextSubBlock(subBlock);

        midiOut.sortByTimestamp();
        midiOut.isAllNotesOff = c.isAllNotesOff();  // for what comes after as well

        c.buffer.swapWith(midiOut);

        // if (c.buffer.isNotEmpty()) {
        //     DBG("\n--- " << c.processStartTime() << " - " << c.processEndTime() << " --- (" << c.duration() << " duration) --- >");
        //     c.debugMidiBuffer();
        // }
    }

protected:
    //==============================================================================
    // MPEInstrument::Listener callbacks (connect MPE events to voice management)

    /** Called when a new MPE note is added. */
    void noteAdded(MPENote newNote) override {
        voices.addNote(bent(newNote));
    }

    /** Called when an MPE note is released. */
    void noteReleased(MPENote finishedNote) override {
        voices.releaseNote(bent(finishedNote));
    }

    // /** Called when an MPE note's pressure changes. */
    void notePressureChanged(MPENote changedNote) override {
        // DBG("Note pressure changed: " << changedNote.initialNote << " to " << changedNote.pressure.as7BitInt());
        voices.pressureNote(bent(changedNote));
    }

    // No notePitchbendChanged: JUCE is given no pitch wheel, see takeBend

    // /** Called when an MPE note's timbre changes. */
    void noteTimbreChanged(MPENote changedNote) override {
        voices.timbreNote(bent(changedNote));
        // DBG("Note timbre changed: " << changedNote.initialNote << " to " << changedNote.timbre.asUnsignedFloat());
    }

    // /** Called when an MPE note's key state changes. */
    void noteKeyStateChanged(MPENote changedNote) override {
        ignoreUnused(changedNote);
        // TODO implement key state change handling if needed
        // DBG("Note key state changed: " << changedNote.initialNote);
    }

    void handleProgramChange(int midiChannel, int programNumber) {
        ignoreUnused(midiChannel, programNumber);
        DBG("Program change: " << programNumber);
        // Implement program change handling logic here
    }

    VoiceManager<Voice, OwnerMidiFx> voices;  // Pure voice management

private:
    /** A note as its voice is to have it: bent as the wheels say, which JUCE was not told of. A voice reads
        totalPitchbendInSemitones, and nothing reads the note's own wheel, which stays in the middle. */
    MPENote bent(MPENote note) const noexcept {
        note.totalPitchbendInSemitones = bends.getBend(note.midiChannel);
        return note;
    }

    /** Takes a message the wheels are read from, a wheel's or one that sets a wheel's depth, and tells the
        voices of the held notes it bent. Returns false for any other message. */
    bool takeBend(const MidiMessage& m) {
        std::array<double, 16> before;
        for (size_t i = 0; i < before.size(); ++i)
            before[i] = bends.getBend(static_cast<int>(i) + 1);
        if (! bends.decode(m))
            return false;
        for (int i = 0; i < mpeInstrument.getNumPlayingNotes(); ++i)
            if (const auto note = mpeInstrument.getNote(i);
                ! exactlyEqual(before[static_cast<size_t>(note.midiChannel - 1)], bends.getBend(note.midiChannel)))
                voices.pitchbendNote(bent(note));
        return true;
    }

    MPEInstrument mpeInstrument;  // the held notes, with their pressure and timbre
    PerformanceBends bends;       // their pitch wheels and the depths of those, read on the audio thread alone
    std::atomic<bool> mpe_ {true};  // how the wheels are to be read, from the next block
    InstrumentSelectors selectors;  // of the channels, for the notes to come
    ModWheels modWheels;            // of the channels, for the notes that sound
    NoteControllers controllers;  // of the channels the notes are played on
    NoteEncoder encoder;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MPEInstrumentFx)
};

}  // namespace MoTool::uZX
