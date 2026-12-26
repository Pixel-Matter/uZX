#pragma once

#include <JuceHeader.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "../models/NoteEdits.h"
#include "../plugins/uZX/aychip/AYPlugin.h"
#include "../plugins/uZX/midi_effects/NoteFrame.h"
#include "../plugins/uZX/notes_to_psg/NotesToPsgPlugin.h"
#include "../util/Helpers.h"
#include "../util/TestHelpers.h"
#include "../viewmodels/timeline/TrackNotes.h"

namespace MoTool::Tests::SoundingNotes {

//==============================================================================
/**
    Which notes of a MIDI clip the chip plays: what a musician asks who hears a note missing, or one that
    sounds on.

    The tap is the chip's registers, read after every audio block of live playback: for each of the three
    channels its tone period, its volume and whether its tone is on. That is the last place before the
    samples, after the instrument, MIDI to PSG and the chip's own decoder.

    A note sounds if, soon after its start, some chip channel has its tone on at a volume above 0 with the
    note's tone period: the one the track's MIDI to PSG has for the note's key, as a clip's note has no bend.
    "Soon" starts at the instrument's first frame at or after the note's start, where a note first reaches the
    chip, and lasts two frames and a block. A reading on that frame's own time is not counted: it may still
    hold a note of the same key that ended there.

    A stray is the other fault: a tone the chip plays that no note of the clip explains at that time, as a
    note that hangs.
*/

inline tracktion::BeatPosition at(double beat) {
    return tracktion::BeatPosition::fromBeats(beat);
}
inline tracktion::BeatDuration beats(double count) {
    return tracktion::BeatDuration::fromBeats(count);
}

/** The chip's three channels after one audio block. */
struct ChipState
{
    double time = 0.0;  // the edit's time at the end of the block
    std::array<int, 3> period {};
    std::array<int, 3> volume {};
    std::array<bool, 3> tone {};

    bool sounds(size_t channel) const { return tone[channel] && volume[channel] > 0; }
    bool plays(int tonePeriod) const {
        for (size_t channel = 0; channel < 3; ++channel)
            if (sounds(channel) && period[channel] == tonePeriod)
                return true;
        return false;
    }
    /** The tone periods it plays, lowest channel first. */
    std::vector<int> getPeriods() const {
        std::vector<int> periods;
        for (size_t channel = 0; channel < 3; ++channel)
            if (sounds(channel))
                periods.push_back(period[channel]);
        return periods;
    }
};

/** One note of the clip, and what the chip played of it. */
struct Heard
{
    juce::ValueTree state;
    int key = 0;
    double start = 0.0, end = 0.0;  // seconds of the edit, the part inside the clip
    int period = 0;                 // the tone period its key has
    int soundingAtStart = 0;        // the clip's notes that sound at its start, itself among them
    bool sounds = false;
    double firstHeard = -1.0;  // when the chip first played its period inside the note, -1 if never

    String toString() const {
        return "key " + String(key) + " " + String(start, 4) + "-" + String(end, 4) + " s period " + String(period)
               + " with " + String(soundingAtStart) + " at once: "
               + (sounds ? String("sounds")
                  : firstHeard >= 0.0 ? "SILENT at its start, heard from " + String(firstHeard, 4) + " s"
                                      : String("SILENT for all of its length"));
    }
};

/** A tone the chip played that is no note's. */
struct Stray
{
    double from = 0.0, to = 0.0;
    int period = 0;

    String toString() const {
        return "STRAY period " + String(period) + " " + String(from, 4) + "-" + String(to, 4) + " s";
    }
};

/** The notes of a clip against one pass of playback over them. */
struct Report
{
    std::vector<Heard> notes;
    std::vector<Stray> strays;

    std::vector<Heard> getSilent() const {
        std::vector<Heard> silent;
        for (const auto& note : notes)
            if (! note.sounds)
                silent.push_back(note);
        return silent;
    }
    const Heard* find(const juce::ValueTree& state) const {
        for (const auto& note : notes)
            if (note.state == state)
                return &note;
        return nullptr;
    }
    /** The silent notes and the strays, as text: empty when every note sounds and nothing else does. */
    String describeFaults() const {
        StringArray lines;
        for (const auto& note : getSilent())
            lines.add(note.toString());
        for (const auto& stray : strays)
            lines.add(stray.toString());
        return lines.joinIntoString("; ");
    }
};

//==============================================================================
/** An edit with the track, the MIDI clip and the devices that Studio makes for notes (Helpers::addMidiClip,
    the code of Add > MIDI Clip): a clip in MPE mode at the edit's start, the instrument, MIDI to PSG and the
    AY chip. Its notes are written as the note editor writes them, and it is played through the engine's
    audio device, a block at a time. */
struct Song
{
    static constexpr int blockSize = 512;  // of TestHelpers::processBlocks

    /** At a tempo, with a clip of that many bars: Add > MIDI Clip makes one of four, and one as long as the
        loop range where there is one. */
    explicit Song(tracktion::Engine& e, double bpm = 120.0, int bars = 4) : engine(e) {
        edit->tempoSequence.getTempo(0)->setBpm(bpm);
        track = Helpers::addAndSelectAudioTrack(*edit, selection);
        if (bars != 4)
            transport().setLoopRange({tracktion::TimePosition(), edit->tempoSequence.toTime(at(4.0 * bars))});
        clip = Helpers::addMidiClip(*edit, selection);
        TestHelpers::flushMessageQueue();
        if (track != nullptr) {
            toPsg = track->pluginList.findFirstPluginOfType<uZX::NotesToPsgPlugin>();
            ay = track->pluginList.findFirstPluginOfType<uZX::AYChipPlugin>();
            notes = std::make_unique<TrackNotes>(*track, selection);
        }
        settle();
    }
    ~Song() {
        notes.reset();
        stop();
    }

    bool isWhole() const { return clip != nullptr && toPsg != nullptr && ay != nullptr; }

    double getBlockSeconds() const { return blockSize / engine.getDeviceManager().getSampleRate(); }
    double getClipEnd() const { return clip->getPosition().getEnd().inSeconds(); }
    juce::UndoManager& undo() { return edit->getUndoManager(); }
    tracktion::TransportControl& transport() { return edit->getTransport(); }
    int periodOf(int key) const {
        return toPsg->getTuningSystem().midiNoteToPeriod(key, TuningSystem::PeriodMode::Tone);
    }
    double position() const { return edit->getTransport().getCurrentPlaybackContext()->getPosition().inSeconds(); }

    //==============================================================================
    /** The note editor's edits, as its gestures write them (NoteEditorComponent.cpp): each a step to undo. */

    /** A double-click on an empty place. */
    juce::ValueTree add(int key, double startBeat, double lengthBeats) {
        if (! NoteEdits::canAddNote(*clip, at(startBeat), beats(lengthBeats)))
            return {};
        undo().beginNewTransaction("Add Note");
        const auto note =
            NoteEdits::addNote(*clip, key, at(startBeat), beats(lengthBeats), NoteEdits::defaultVelocity, undo());
        notes->selectOnly(note);
        return note;
    }
    /** Delete, or a double-click on a note: through the selection, as the key goes. */
    void remove(const juce::ValueTree& note) {
        notes->selectOnly(note);
        selection.deleteSelected();
    }

    /** What the app's message loop does after a write: the queued calls, and the graph built again. */
    void settle() {
        TestHelpers::flushMessageQueue();
        engine.getDeviceManager().dispatchPendingUpdates();
        edit->dispatchPendingUpdatesSynchronously();
    }

    //==============================================================================
    /** Playback */

    ChipState readChip() const {
        const auto registers = ay->getChipRegisters();
        ChipState state;
        state.time = position() + getBlockSeconds();  // the playhead is where the block just played began
        for (size_t channel = 0; channel < 3; ++channel) {
            state.period[channel] = static_cast<int>(registers.getTonePeriod(channel));
            state.volume[channel] = static_cast<int>(registers.getVolume(channel));
            state.tone[channel] = registers.getToneOn(channel);
        }
        return state;
    }

    void stop() {
        transport().stop(false, false);
        TestHelpers::processBlocks(engine, 4);
    }
    /** Starts playback from the edit's start, with the notes as they are. */
    void play() {
        settle();
        transport().setPosition(tracktion::TimePosition());
        transport().play(false);
    }
    /** Plays one block on, and adds what the chip has after it. */
    void playBlock(std::vector<ChipState>& states) {
        TestHelpers::processBlocks(engine, 1);
        states.push_back(readChip());
    }
    /** Plays on to a time; no further than that many blocks and a second more, should playback not get there. */
    void playTo(double seconds, std::vector<ChipState>& states) {
        const int most = roundToInt((std::max(0.0, seconds - position()) + 1.0) / getBlockSeconds());
        for (int block = 0; block < most && position() < seconds; ++block)
            playBlock(states);
    }
    /** Stops, plays the clip from the edit's start to past its end, and stops: what the chip had after each
        block. */
    std::vector<ChipState> playFromTop() {
        stop();
        std::vector<ChipState> states;
        play();
        playTo(getClipEnd() + 0.1, states);
        stop();
        return states;
    }

    //==============================================================================
    /** The check */

    /** The clip's notes against what the chip had, block by block, in one pass of playback over the clip. */
    Report check(const std::vector<ChipState>& states) const {
        Report report;
        const double clipStart = clip->getPosition().getStart().inSeconds(), clipEnd = getClipEnd();
        const double frame = 1.0 / uZX::noteFrameRate, block = getBlockSeconds();

        for (const auto* note : clip->getSequence().getNotes()) {
            Heard heard;
            heard.state = note->state;
            heard.key = note->getNoteNumber();
            heard.start = std::max(clipStart, clip->getTimeOfContentBeat(note->getStartBeat()).inSeconds());
            heard.end = std::min(clipEnd, clip->getTimeOfContentBeat(note->getEndBeat()).inSeconds());
            heard.period = periodOf(heard.key);
            report.notes.push_back(heard);
        }
        for (auto& heard : report.notes) {
            for (const auto& other : report.notes)
                if (other.start <= heard.start + 1.0e-9 && heard.start < other.end - 1.0e-4)
                    ++heard.soundingAtStart;

            // The first frame of the instrument at or after the start: there the note reaches the chip
            const double tick = std::ceil(heard.start / frame - 1.0e-9) * frame;
            const double soonEnd = tick + 2.0 * frame + block + 1.0e-9;
            for (const auto& state : states) {
                if (state.time <= tick + 1.0e-9 || ! state.plays(heard.period))
                    continue;
                if (state.time <= soonEnd)
                    heard.sounds = true;
                if (state.time <= heard.end && heard.firstHeard < 0.0)
                    heard.firstHeard = state.time;
            }
        }

        // A tone no note explains: none that sounds from its start to a frame and two blocks past its end
        for (const auto& state : states)
            for (const int period : state.getPeriods()) {
                const bool explained = std::ranges::any_of(report.notes, [&](const Heard& heard) {
                    return heard.period == period && state.time > heard.start
                           && state.time <= heard.end + frame + 2.0 * block;
                });
                if (explained)
                    continue;
                // One stray for as long as the tone lasts, whatever else sounds beside it
                const auto last = std::ranges::find_if(report.strays, [&](const Stray& stray) {
                    return stray.period == period && state.time - stray.to <= 2.0 * block + 1.0e-9;
                });
                if (last != report.strays.end())
                    last->to = state.time;
                else
                    report.strays.push_back({state.time, state.time, period});
            }
        return report;
    }

    /** Stopped, played from the top and checked: the notes as they are. */
    Report hear() { return check(playFromTop()); }

    tracktion::Engine& engine;
    std::unique_ptr<tracktion::Edit> edit = tracktion::Edit::createSingleTrackEdit(engine);
    tracktion::SelectionManager selection {engine};
    tracktion::AudioTrack* track = nullptr;
    tracktion::MidiClip::Ptr clip;
    uZX::NotesToPsgPlugin* toPsg = nullptr;
    uZX::AYChipPlugin* ay = nullptr;
    std::unique_ptr<TrackNotes> notes;  // the note editor's model of the track's notes, which selects them
};

}  // namespace MoTool::Tests::SoundingNotes
