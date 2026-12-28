#pragma once

#include <JuceHeader.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

#include "../models/NoteEdits.h"
#include "../models/PsgRecorder.h"
#include "../plugins/uZX/aychip/AYPlugin.h"
#include "../plugins/uZX/instrument/ChipInstrumentPlugin.h"
#include "../plugins/uZX/midi_effects/NoteFrame.h"
#include "../plugins/uZX/notes_to_psg/NotesToPsgPlugin.h"
#include "../util/Helpers.h"
#include "../util/TestHelpers.h"
#include "../viewmodels/timeline/NoteAudition.h"
#include "../viewmodels/timeline/TrackNotes.h"
#include "EndEditedNotes.h"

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

    Of more than three notes at once the chip plays the newest, so every note is heard at its start. Only of
    more than three that reach the chip in one frame must some be silent, all but three of them. Which they
    are is the instrument's to say: of notes struck at one time the lowest, and where playback starts inside
    notes, of those it finds sounding. They are not counted as faults (Report::describeFaults()).

    What it cannot tell: a note is heard by its tone period alone, so one that is silent under another note of
    its own key counts as heard. And it starts playback as the tests do, on a block of the device; the audio
    device of a computer is not played.
*/

inline tracktion::BeatPosition at(double beat) {
    return tracktion::BeatPosition::fromBeats(beat);
}
inline tracktion::BeatDuration beats(double count) {
    return tracktion::BeatDuration::fromBeats(count);
}

/** The engine's audio device at another sample rate, or with audio blocks of another size, while this is
    there: the tests' device is at 44.1 kHz with blocks of 512 samples. To be made before the Song it plays,
    and asked whether it is set: the device takes its settings when the message queue is next run. */
struct Device
{
    Device(tracktion::Engine& e, double rate, int blockSize = 512) : engine(e) { set(rate, blockSize); }
    ~Device() { set(44100.0, 512); }

    bool isAt(double rate, int blockSize = 512) const {
        const auto& devices = engine.getDeviceManager();
        return std::abs(devices.getSampleRate() - rate) < 1.0e-9 && devices.getBlockSize() == blockSize;
    }

    tracktion::Engine& engine;

private:
    void set(double rate, int blockSize) {
        engine.getDeviceManager().getHostedAudioDeviceInterface().prepareToPlay(rate, blockSize);
        TestHelpers::flushMessageQueue();
        engine.getDeviceManager().dispatchPendingUpdates();
    }
};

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
    int firstFrame = 0;             // the frame of the instrument it reaches the chip in, counted from the edit's start
    bool asked = true;              // whether the playback checked can say that it sounds: see Song::check()
    bool sounds = false;
    bool atOnce = false;       // whether the first reading of the chip after that frame has its tone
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

    /** The notes asked that do not sound. */
    std::vector<Heard> getSilent() const {
        std::vector<Heard> silent;
        for (const auto& note : notes)
            if (note.asked && ! note.sounds)
                silent.push_back(note);
        return silent;
    }
    const Heard* find(const juce::ValueTree& state) const {
        for (const auto& note : notes)
            if (note.state == state)
                return &note;
        return nullptr;
    }
    /** Whether a silent note is one that had to wait: of the notes that reach the chip in one frame all but
        three are silent, the chip having three channels, whichever of them those are. */
    bool hadToWait(const Heard& silent) const {
        int together = 0, silentOfThem = 0;
        for (const auto& note : notes)
            if (note.firstFrame == silent.firstFrame) {
                ++together;
                silentOfThem += note.asked && ! note.sounds ? 1 : 0;
            }
        return silentOfThem <= together - 3;
    }
    /** The notes asked that the chip does not play at its first reading after the note's first frame, as text:
        empty when every note is heard from there. One that is not has come late, or had no chip channel in
        that frame. */
    String describeLate() const {
        StringArray late;
        for (const auto& note : notes)
            if (note.asked && ! note.atOnce)
                late.add(String(note.key) + " at " + String(note.start, 2) + " s");
        return late.joinIntoString(", ");
    }
    /** The silent notes and the strays, as text: empty when every note sounds and nothing else does. A note
        that starts is the newest, so a silent one is a fault unless it had to wait. */
    String describeFaults() const {
        StringArray lines;
        for (const auto& note : getSilent())
            if (! hadToWait(note))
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
    audio device, a block at a time of the size the device has (Device), with what the app has on an edit to
    end the notes written in playback. */
struct Song
{
    /** At a tempo, with a clip of that many bars: Add > MIDI Clip makes one of four, and one as long as the
        loop range where there is one. */
    explicit Song(tracktion::Engine& e, double bpm = 120.0, int bars = 4) : engine(e) {
        edit->tempoSequence.getTempo(0)->setBpm(bpm);
        track = Helpers::addAndSelectAudioTrack(*edit, selection);
        if (bars != 4)
            transport().setLoopRange({tracktion::TimePosition(), edit->tempoSequence.toTime(at(4.0 * bars))});
        clip = Helpers::addMidiClip(*edit, selection);
        TestHelpers::flushMessageQueue();
        findDevices();
        settle();
    }
    /** A project's file, opened: the track with the instrument, and its MIDI clip. */
    Song(tracktion::Engine& e, const String& fileXml)
        : engine(e),
          edit(tracktion::Edit::createEdit(
              {e, juce::ValueTree::fromXml(fileXml), tracktion::ProjectItemID::createNewID(tracktion::ProjectID(0))})) {
        for (auto* candidate : tracktion::getAudioTracks(*edit))
            if (candidate->pluginList.findFirstPluginOfType<uZX::ChipInstrumentPlugin>() != nullptr)
                track = candidate;
        if (track != nullptr)
            for (auto* candidate : track->getClips())
                if (auto* midi = dynamic_cast<tracktion::MidiClip*>(candidate))
                    clip = midi;
        TestHelpers::flushMessageQueue();
        findDevices();
        edit->playInStopEnabled = true;
        transport().ensureContextAllocated();
        settle();
    }
    ~Song() {
        audition.stop();
        notes.reset();
        stop();
    }

    bool isWhole() const { return clip != nullptr && instrument != nullptr && toPsg != nullptr && ay != nullptr; }

    /** Takes the instrument off the track: the clip then plays straight into MIDI to PSG. */
    void removeInstrument() {
        if (auto* removed = std::exchange(instrument, nullptr))
            removed->deleteFromParent();
        settle();
    }

    double getBlockSeconds() const { return blockSamples / engine.getDeviceManager().getSampleRate(); }
    double getClipEnd() const { return clip->getPosition().getEnd().inSeconds(); }
    juce::UndoManager& undo() { return edit->getUndoManager(); }
    tracktion::TransportControl& transport() { return edit->getTransport(); }
    int periodOf(int key) const {
        return toPsg->getTuningSystem().midiNoteToPeriod(key, TuningSystem::PeriodMode::Tone);
    }
    double position() const { return edit->getTransport().getCurrentPlaybackContext()->getPosition().inSeconds(); }

    //==============================================================================
    /** A note written straight into the clip, outside undo, bent by semitones as an MPE clip holds a bend. */
    juce::ValueTree put(int key, double startBeat, double lengthBeats, double bend = 0.0) {
        auto* note = clip->getSequence().addNote(key, at(startBeat), beats(lengthBeats), 100, 0, nullptr);
        if (! exactlyEqual(bend, 0.0))
            note->state.setProperty(tracktion::IDs::bend, bend, nullptr);
        return note->state;
    }
    /** What a keyboard on the track's input sends. */
    void send(const juce::MidiMessage& message) { track->injectLiveMidiMessage(message, {}); }

    //==============================================================================
    /** The note editor's edits, by the TrackNotes calls of its gestures: each a step to undo. */

    /** A double-click on an empty place. */
    juce::ValueTree add(int key, double startBeat, double lengthBeats) {
        return notes->addNote(*clip, key, at(startBeat), beats(lengthBeats), NoteEdits::defaultVelocity);
    }
    /** A time on the note editor's grid, at a tempo of whole frames a beat: that many frames of 1/50 s from
        the edit's start, as the grid has its lines, a beat's start and frames counted from it (SnapLadder). */
    tracktion::TimePosition gridTime(int frame) const {
        const int perBeat = roundToInt(uZX::noteFrameRate * 60.0 / edit->tempoSequence.getTempo(0)->getBpm());
        const auto beat = edit->tempoSequence.toTime(at(frame / perBeat));
        return beat + tracktion::TimeDuration::fromSeconds((frame % perBeat) / uZX::noteFrameRate);
    }
    /** A double-click on the grid: a note from one of its lines, that many frames long, with the beats the
        editor makes of the two times (NoteEditorComponent::addNoteAt). */
    juce::ValueTree addOnGrid(int key, int frame, int frames) {
        const auto& tempos = edit->tempoSequence;
        const auto start = gridTime(frame), end = gridTime(frame + frames);
        return add(key, clip->getContentBeatAtTime(start).inBeats(),
                   (tempos.toBeats(end) - tempos.toBeats(start)).inBeats());
    }
    /** A drag of notes, or an arrow key, once they are selected. Gives what they moved by. */
    NoteEdits::NoteMove move(const std::vector<juce::ValueTree>& which, double byBeats, int byKeys) {
        const NoteEdits::NoteMove wanted {beats(byBeats), byKeys};
        const auto limited = NoteEdits::limitMove(notes->getClips(), which, wanted);
        select(which);
        notes->moveSelectedNotes(wanted);
        return limited;
    }
    /** A drag of a note's right edge. Gives the beats the notes got longer by. */
    double resize(const std::vector<juce::ValueTree>& which, double byBeats, double gridStepBeats) {
        const auto limited = NoteEdits::limitResize(notes->getClips(), which, beats(byBeats), beats(gridStepBeats));
        select(which);
        notes->resizeSelectedNotes(beats(byBeats), beats(gridStepBeats));
        return limited.inBeats();
    }
    void select(const std::vector<juce::ValueTree>& which) {
        notes->deselectAll();
        for (const auto& note : which)
            notes->toggle(note);
    }
    /** Delete, or a double-click on a note: through the selection, as the key goes. */
    void remove(const juce::ValueTree& note) {
        notes->selectOnly(note);
        selection.deleteSelected();
    }

    /** What the app's message loop does after a write: the queued calls, and the graph built again. */
    void settle() {
        TestHelpers::flushMessageQueue();
        buildGraph();
    }
    void buildGraph() {
        engine.getDeviceManager().dispatchPendingUpdates();
        edit->dispatchPendingUpdatesSynchronously();
    }

    //==============================================================================
    /** Playback */

    static ChipState stateOf(const uZX::PsgRegsFrame& registers, double time) {
        ChipState state;
        state.time = time;
        for (size_t channel = 0; channel < 3; ++channel) {
            state.period[channel] = static_cast<int>(registers.getTonePeriod(channel));
            state.volume[channel] = static_cast<int>(registers.getVolume(channel));
            state.tone[channel] = registers.getToneOn(channel);
        }
        return state;
    }
    ChipState readChip() const {
        // The playhead is where the block just played began
        return stateOf(ay->getChipRegisters(), position() + getBlockSeconds());
    }

    /** Runs that many audio blocks through the engine's device. */
    void processBlocks(int numBlocks) {
        juce::AudioBuffer<float> buffer(2, blockSamples);
        juce::MidiBuffer midi;
        for (int i = 0; i < numBlocks; ++i) {
            buffer.clear();
            engine.getDeviceManager().getHostedAudioDeviceInterface().processBlock(buffer, midi);
        }
    }
    void stop() {
        transport().stop(false, false);
        processBlocks(4);
    }
    /** Starts playback from the edit's start, or from another time, with the notes as they are and no loop. */
    void play(double fromSeconds = 0.0) {
        TestHelpers::flushMessageQueue();
        playBeforeQueueIsRead(fromSeconds);
    }
    /** The same with the messages of what was written just now still in the queue. */
    void playBeforeQueueIsRead(double fromSeconds = 0.0) {
        transport().looping = false;
        buildGraph();
        transport().setPosition(tracktion::TimePosition::fromSeconds(fromSeconds));
        transport().play(false);
    }
    /** Plays one block on, and adds what the chip has after it. */
    void playBlock(std::vector<ChipState>& states) {
        processBlocks(1);
        states.push_back(readChip());
    }
    /** Plays on to a time; no further than that many blocks and a second more, should playback not get there. */
    void playTo(double seconds, std::vector<ChipState>& states) {
        const int most = roundToInt((std::max(0.0, seconds - position()) + 1.0) / getBlockSeconds());
        for (int block = 0; block < most && position() < seconds; ++block)
            playBlock(states);
    }
    /** The tone periods the chip plays now, lowest channel first: "252", "252+212", "-" for silence. */
    String sounding() const {
        StringArray tones;
        for (const int period : readChip().getPeriods())
            tones.add(String(period));
        return tones.isEmpty() ? String("-") : tones.joinIntoString("+");
    }
    /** The tone of a pitch in keys, which need not be a whole one, as sounding() has it. */
    String toneOf(double pitch) const {
        return String(toPsg->getTuningSystem().midiNoteToPeriod(pitch, TuningSystem::PeriodMode::Tone));
    }
    /** Plays on to a time, and says what sounds there. */
    String playTo(double seconds) {
        std::vector<ChipState> states;
        playTo(seconds, states);
        return position() < seconds ? "playback stalled at " + String(position(), 3) + " s" : sounding();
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
    /** Playback in a loop, as a musician has it while he edits: the passes it has played, each the chip's
        states in order. */
    struct Looped
    {
        tracktion::TimeRange range;
        std::vector<std::vector<ChipState>> passes;
        double lastTime = -1.0;
    };
    /** Starts playback in a loop over a range, from its start or from a time inside it: over the clip, when
        none is given. The first pass is then the rest of the loop from that time. */
    Looped playLooped(tracktion::TimeRange range, double fromSeconds = -1.0) {
        settle();
        transport().setLoopRange(range);
        transport().looping = true;
        settle();
        transport().setPosition(fromSeconds < 0.0 ? range.getStart() : tracktion::TimePosition::fromSeconds(fromSeconds));
        transport().play(false);
        return {range, {}, -1.0};
    }
    Looped playLooped() { return playLooped(clip->getPosition().time); }
    /** One block on. A block that the loop's end cuts counts to the pass it ends in. */
    void playBlock(Looped& looped) {
        processBlocks(1);
        auto state = readChip();
        if (state.time > looped.range.getEnd().inSeconds() + 1.0e-9)
            state.time -= looped.range.getLength().inSeconds();
        if (looped.passes.empty() || state.time < looped.lastTime)
            looped.passes.emplace_back();
        looped.lastTime = state.time;
        looped.passes.back().push_back(state);
    }
    /** Plays on until that many passes have begun: all but the last of them are whole then. No further than
        those passes take, should playback not get there. */
    void playToPass(Looped& looped, size_t passes) {
        const double perPass = looped.range.getLength().inSeconds() / getBlockSeconds();
        const double left = static_cast<double>(passes) + 1.0 - static_cast<double>(looped.passes.size());
        const int most = roundToInt(std::max(1.0, left) * perPass) + 64;
        for (int block = 0; block < most && looped.passes.size() < passes; ++block)
            playBlock(looped);
    }
    /** Plays on to a time of the pass it is in. */
    void playToTime(Looped& looped, double seconds) {
        const int most = roundToInt(looped.range.getLength().inSeconds() / getBlockSeconds()) + 64;
        for (int block = 0; block < most && looped.lastTime < seconds; ++block)
            playBlock(looped);
    }

    //==============================================================================
    /** The check */

    /** The clip's notes against what the chip had, block by block, in one pass of playback over the clip.

        With `since`, the time of a write to the clip in that pass, only what comes a frame and two blocks
        past it is asked: the write ends the clip's notes that sound (EndEditedNotes), so a note that starts
        before is not asked, and a tone before, of the notes as they were, is no stray.

        With `playedFrom`, the time playback began at inside the clip: a note that had ended by then is left
        out, and one that sounds there is asked from the first frame of the instrument at or after that
        time, where the engine strikes it with the others that sound there.

        A note's tone is its own for the instrument's release after its end as well: no stray while it fades. */
    Report check(const std::vector<ChipState>& states, double since = -1.0, double playedFrom = -1.0) const {
        Report report;
        const double clipStart = clip->getPosition().getStart().inSeconds(), clipEnd = getClipEnd();
        const double frame = 1.0 / uZX::noteFrameRate, block = getBlockSeconds();
        const double askedFrom = since < 0.0 ? since : since + frame + 2.0 * block;
        const double release = instrument != nullptr ? instrument->instrument.oscParams.ampRelease.getStoredValue() : 0.0f;

        for (const auto* note : clip->getSequence().getNotes()) {
            Heard heard;
            heard.state = note->state;
            heard.key = note->getNoteNumber();
            heard.start = std::max(clipStart, clip->getTimeOfContentBeat(note->getStartBeat()).inSeconds());
            heard.end = std::min(clipEnd, clip->getTimeOfContentBeat(note->getEndBeat()).inSeconds());
            if (heard.end <= playedFrom + 1.0e-9)
                continue;  // it takes no chip channel from those that sound there
            heard.period = periodOf(heard.key);
            heard.asked = heard.start >= askedFrom;
            report.notes.push_back(heard);
        }
        for (auto& heard : report.notes) {
            for (const auto& other : report.notes)
                if (other.start <= heard.start + 1.0e-9 && heard.start < other.end - 1.0e-4)
                    ++heard.soundingAtStart;

            // The first frame of the instrument at or after the start: there the note reaches the chip
            heard.firstFrame = static_cast<int>(std::ceil(std::max(heard.start, playedFrom) / frame - 1.0e-9));
            const double tick = heard.firstFrame * frame;
            const double soonEnd = tick + 2.0 * frame + block + 1.0e-9;
            bool first = true;
            for (const auto& state : states) {
                if (state.time <= tick + 1.0e-9)
                    continue;
                if (std::exchange(first, false))
                    heard.atOnce = state.plays(heard.period);
                if (! state.plays(heard.period))
                    continue;
                if (state.time <= soonEnd)
                    heard.sounds = true;
                if (state.time <= heard.end && heard.firstHeard < 0.0)
                    heard.firstHeard = state.time;
            }
        }

        // A tone no note explains: none that sounds from its start to a frame and two blocks past its end,
        // or past the end of its release
        for (const auto& state : states)
            for (const int period : state.getPeriods()) {
                if (state.time <= askedFrom)
                    continue;
                const bool explained = std::ranges::any_of(report.notes, [&](const Heard& heard) {
                    return heard.period == period && state.time > heard.start
                           && state.time <= heard.end + release + frame + 2.0 * block;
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

    /** Plays from the top with a recorder on MIDI to PSG, as Render to PSG has one, and gives the recording:
        the registers written in each frame of 1/50 s. */
    uZX::PsgData recordFromTop() {
        stop();
        PsgRecorder recorder(uZX::noteFrameRate);
        toPsg->setRecorder(&recorder);
        std::vector<ChipState> states;
        play();
        playTo(getClipEnd() + 0.1, states);
        toPsg->setRecorder(nullptr);
        stop();
        return recorder.finish(getClipEnd());
    }
    /** What a chip that is played a recording holds in each of its frames, as readings for check(): one a
        frame, at the frame's middle. It tells of every frame, where a reading after each audio block misses
        what is shorter than a block, and a note recorded in the frame before its own is a tone that is no
        note's. */
    static std::vector<ChipState> readFrames(const uZX::PsgData& recording) {
        std::vector<ChipState> states;
        uZX::PsgRegsFrame chip;
        for (const auto& frame : recording.frames) {
            chip.update(frame);
            states.push_back(stateOf(chip, (static_cast<double>(states.size()) + 0.5) / recording.options.frameRate));
        }
        return states;
    }

    /** The frames of a recording (readFrames) that a note's tone is in and should not be, or is not in and
        should be, as text: empty when every note sounds from the frame it starts in to the last before its
        end, or to that many frames before its end, and no longer. For a clip without a release, and with no
        two notes of one key near each other. */
    String describeWrongFrames(const std::vector<ChipState>& frames, int endsEarlier = 0) const {
        StringArray wrong;
        for (const auto& note : check(frames).notes)
            for (const auto& state : frames) {
                // Another note of its key may sound further off
                const double end = note.end - endsEarlier / uZX::noteFrameRate;
                const bool inside = note.start < state.time && state.time < end;
                if (state.time > note.start - 0.05 && state.time < note.end + 0.05 && state.plays(note.period) != inside)
                    wrong.add(String(note.key) + " of " + String(note.start, 2) + "-" + String(note.end, 2) + " s "
                              + (inside ? "silent" : "sounding") + " at " + String(state.time, 2) + " s");
            }
        return wrong.joinIntoString(", ");
    }

    /** The keys the chip plays at a time of a playback, one for each of its channels that sounds, lowest
        first: "60 64 67". A tone that is no key's is "?". */
    String keysAt(const std::vector<ChipState>& states, double seconds) const {
        auto keys = StringArray::fromTokens(channelsAt(states, seconds), false);
        keys.removeString("-");
        keys.sortNatural();
        return keys.joinIntoString(" ");
    }

    /** The key on each of the chip's channels A, B and C at a time of a playback: "64 - 60", where "-" is a
        channel that is silent and "?" a tone that is no key's. */
    String channelsAt(const std::vector<ChipState>& states, double seconds) const {
        StringArray keys;
        for (const auto& state : states) {
            if (state.time < seconds)
                continue;
            for (size_t channel = 0; channel < 3; ++channel) {
                String name(state.sounds(channel) ? "?" : "-");
                for (int key = 0; key < 128 && name == "?"; ++key)
                    if (periodOf(key) == state.period[channel])
                        name = String(key);
                keys.add(name);
            }
            break;
        }
        return keys.joinIntoString(" ");
    }

    /** The same project from its file: saved as text, opened as another edit and played from the top there. */
    std::vector<ChipState> playReopenedFromTop() const {
        edit->flushState();
        Song reopened(engine, edit->state.toXmlString());
        return reopened.isWhole() ? reopened.playFromTop() : std::vector<ChipState>();
    }

    tracktion::Engine& engine;
    const int blockSamples = engine.getDeviceManager().getBlockSize();  // of an audio block, as the device has it
    std::unique_ptr<tracktion::Edit> edit = tracktion::Edit::createSingleTrackEdit(engine);
    tracktion::SelectionManager selection {engine};
    tracktion::AudioTrack* track = nullptr;
    tracktion::MidiClip::Ptr clip;
    uZX::ChipInstrumentPlugin* instrument = nullptr;
    uZX::NotesToPsgPlugin* toPsg = nullptr;
    uZX::AYChipPlugin* ay = nullptr;
    std::unique_ptr<TrackNotes> notes;  // the note editor's model of the track's notes, which selects them
    NoteAudition audition;              // a note tried by hand, as a click on a note is
    EndEditedNotes endEditedNotes {*edit};

private:
    void findDevices() {
        if (track == nullptr)
            return;
        instrument = track->pluginList.findFirstPluginOfType<uZX::ChipInstrumentPlugin>();
        toPsg = track->pluginList.findFirstPluginOfType<uZX::NotesToPsgPlugin>();
        ay = track->pluginList.findFirstPluginOfType<uZX::AYChipPlugin>();
        notes = std::make_unique<TrackNotes>(*track, selection);
    }
};

}  // namespace MoTool::Tests::SoundingNotes
