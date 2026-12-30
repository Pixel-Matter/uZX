#include "Helpers.h"
#include "../formats/TuneFile.h"
#include "../formats/psg/PsgFile.h"
#include "../formats/psg/TurboSound.h"
#include "../formats/tracker/TrackerModule.h"
#include "../formats/zxart/ZxArtName.h"
#include "../models/EditUtilities.h"
#include "../models/PsgClip.h"
#include "../models/PsgTempoDetector.h"
#include "../models/TrackColour.h"
#include "../models/ProjectMetadata.h"

#include <algorithm>
#include <atomic>
#include <list>
#include <optional>
#include "../controllers/PlayWholeEdit.h"
#include "../plugins/uZX/aychip/AYPlugin.h"
#include "../plugins/uZX/instrument/ChipInstrumentPlugin.h"
#include "../plugins/uZX/notes_to_psg/NotesToPsgPlugin.h"
#include "../gui/common/Utilities.h"
#include "../util/FileOps.h"

#include <common/Utilities.h>  // from Tracktion

namespace te = tracktion;

namespace MoTool::Helpers {

// TODO see Edit::something for implementation
te::TimeRange getEffectiveClipsTimeRange(te::Edit& edit) {
    te::TimeRange result;

    // Visit all tracks and collect clip ranges
    edit.visitAllTracksRecursive([&](te::Track& track) {
        if (auto clipTrack = dynamic_cast<te::ClipTrack*>(&track)) {
            auto trackRange = clipTrack->getTotalRange();

            if (!trackRange.isEmpty()) {
                if (result.isEmpty()) {
                    result = trackRange;
                } else {
                    result = result.getUnionWith(trackRange);
                }
            }
        }
        return true; // Continue visiting tracks
    });

    return result;
}

te::AudioTrack* addAudioTrackAfter(te::Edit& edit, te::Track* track) {
    auto insertPoint = (track != nullptr) ? track : getAllTracks(edit).getLast();
    edit.getTransport().stopIfRecording();
    // Tracktion makes the scene list on first use, undoably, and a new audio track is that use: inside the
    // track's own insertion, so the two undo in the wrong order. Made here, it is no part of the undo.
    edit.state.getOrCreateChildWithName(te::IDs::SCENES, nullptr);
    return edit.insertNewAudioTrack(te::TrackInsertPoint(nullptr, insertPoint), nullptr).get();
}

te::AudioTrack* getSelectedOrInsertAudioTrack(te::Edit& edit, te::SelectionManager& selectionManager, String name) {
    auto sel = selectionManager.getSelectedObject(0);
    auto track = dynamic_cast<te::AudioTrack*>(sel);
    if (track == nullptr) {
        track = addAudioTrackAfter(edit, nullptr);
        if (name.isNotEmpty()) {
            track->setName(name);
        }
    }
    return track;
}

te::AudioTrack* addAndSelectAudioTrack(te::Edit& edit, te::SelectionManager& selectionManager) {
    auto sel = selectionManager.getSelectedObject(0);
    auto added = addAudioTrackAfter(edit, dynamic_cast<te::AudioTrack*>(sel));
    selectionManager.select({added});
    return added;
}

namespace {

/** Reads a tune file (see uZX::readTune); shows an error and returns nothing when it is none uZX opens or holds no
    music, and a warning when a TAYM opens without some of its timers. */
std::optional<uZX::TrackerModule> readTuneOrShowError(const File& file, te::UIBehaviour& ui) {
    // A TAYM, the largest, has a command for every timer in every frame: a megabyte or two for a long tune
    constexpr int64 maxTuneFileSize = 64 * 1024 * 1024;
    MemoryBlock bytes;
    auto tune = file.getSize() <= maxTuneFileSize && file.loadFileAsData(bytes) ? uZX::readTune(bytes) : std::nullopt;
    if (! tune) {
        ui.showWarningAlert("Can't Open File",
            "'" + file.getFileName() + "' is not a PSG file, a TAYM file, a tracker module or an MTC of those, "
            "or contains no music.");
        return {};
    }

    if (std::ranges::any_of(tune->chips, [](const auto& chip) { return chip.timers.unplayable; }))
        ui.showWarningAlert("Timer Effects Left Out",
            "'" + file.getFileName() + "' has more timers on a chip, or more timer lanes or actions, "
            "than can be played here. It opens without those timer effects.");
    return tune;
}

/** Keeps the edit's undo transaction open until the messages queued by now have run. Tracktion sorts a track's
    children after a clip is added, later and as an undoable change, and starts a new transaction 350 ms after
    the last change: on a slow machine the sort would be an undo step of its own, and the first undo after the
    clip is added would undo only that. */
void keepUndoTransactionForQueuedMessages(te::Edit& edit) {
    juce::MessageManager::callAsync([inhibitor = te::Edit::UndoTransactionInhibitor(edit)] {});
}

}  // namespace

bool isTuneFile(const File& file) {
    return file.hasFileExtension(uZX::getTuneExtensions().joinIntoString(";"));
}

String getTuneFileWildcard() {
    return "*." + uZX::getTuneExtensions().joinIntoString(";*.");
}

uZX::AYChipPlugin& ensureAYPluginOnTrack(te::AudioTrack& track, int index) {
    if (auto* chip = track.pluginList.findFirstPluginOfType<uZX::AYChipPlugin>())
        return *chip;
    auto plugin = track.edit.getPluginCache().createNewPlugin(uZX::AYChipPlugin::xmlTypeName, {});
    track.pluginList.insertPlugin(plugin, index, nullptr);
    return *dynamic_cast<uZX::AYChipPlugin*>(plugin.get());
}

tracktion::Track* getTrackOfSelection(tracktion::SelectionManager& selectionManager) {
    if (auto* track = selectionManager.getFirstItemOfType<tracktion::Track>())
        return track;
    if (auto* clip = selectionManager.getFirstItemOfType<tracktion::Clip>())
        return clip->getTrack();
    // Selected notes: by the clips their selection holds, and not by a note, which may be gone
    if (auto* events = selectionManager.getFirstItemOfType<tracktion::SelectedMidiEvents>())
        if (auto* clip = events->getClips().getFirst())
            return clip->getTrack();
    return nullptr;
}

//==============================================================================
/** Which clips and devices share a track.

    A PSG clip plays as MIDI controllers, straight to the AY chip. A MIDI clip plays as notes, through μZX
    Instrument and MIDI to PSG to the chip, or through an instrument of another kind. Measured in offline
    playback, and held by the tests of Add > MIDI Clip:
    - Neither μZX Instrument nor MIDI to PSG passes a PSG clip's controllers on, so a PSG clip behind either is
      not heard. The instrument reads them as controllers for its own notes besides, and a MIDI clip played
      after the PSG clip is not heard either.
    - An AY chip hears no audio, and what it plays replaces what the track's audio clips play. So does
      another instrument that stands after the chip.

    So Add > MIDI Clip takes no track that holds a PSG clip, Import PSG none with the devices of MIDI clips,
    and neither puts a chip on a track with audio clips: no command here puts a device in front of a clip it
    would silence. These functions are the one place that says so. */
namespace {

template <typename Type>
bool hasDevice(tracktion::AudioTrack& track) {
    return track.pluginList.findFirstPluginOfType<Type>() != nullptr;
}

/** Whether the track plays a MIDI clip as it is: through MIDI to PSG, or through an instrument that is no AY
    chip. Its devices are the user's own chain, and no command changes them. */
bool playsMidiClips(tracktion::AudioTrack& track) {
    if (hasDevice<uZX::NotesToPsgPlugin>(track))
        return true;
    for (auto* plugin : track.pluginList)
        if (plugin->isSynth() && dynamic_cast<uZX::AYChipPlugin*>(plugin) == nullptr)
            return true;
    return false;
}

bool hasAudioClips(tracktion::AudioTrack& track) {
    return ! tracktion::getClipsOfType<tracktion::AudioClipBase>(track).isEmpty();
}

/** Whether a PSG clip can go on the track: it would be heard there, not behind the devices of MIDI clips, and
    the chip it plays on would silence no audio clip. */
bool takesPsgClips(tracktion::AudioTrack& track) {
    if (playsMidiClips(track) || hasDevice<uZX::ChipInstrumentPlugin>(track))
        return false;
    return hasDevice<uZX::AYChipPlugin>(track) || ! hasAudioClips(track);
}

/** How many devices a track that does not play MIDI clips lacks of μZX Instrument, MIDI to PSG and AY chip. */
int countMissingMidiDevices(tracktion::AudioTrack& track) {
    return 1 + (hasDevice<uZX::ChipInstrumentPlugin>(track) ? 0 : 1) + (hasDevice<uZX::AYChipPlugin>(track) ? 0 : 1);
}

/** Why the track takes no MIDI clip, as the user is told it; empty for a track that takes one. */
String getMidiClipRefusal(tracktion::AudioTrack& track) {
    if (! tracktion::getClipsOfType<PsgClip>(track).isEmpty())
        return "A PSG clip and a MIDI clip can't share a track: the devices that play one silence the other. "
               "Add the MIDI clip to another track.";
    if (playsMidiClips(track))
        return {};

    // The track is to get the devices
    if (! hasDevice<uZX::AYChipPlugin>(track) && hasAudioClips(track))
        return "A MIDI clip plays on an AY chip, which would silence this track's audio clips. "
               "Add the MIDI clip to another track.";
    const int limit = track.edit.engine.getEngineBehaviour().getEditLimits().maxPluginsOnTrack;
    if (track.pluginList.size() + countMissingMidiDevices(track) > limit)
        return "This track has no room for the devices a MIDI clip plays through.";
    return {};
}

}  // namespace

bool ensureMidiDevicesOnTrack(tracktion::AudioTrack& track) {
    if (getMidiClipRefusal(track).isNotEmpty())
        return false;
    if (playsMidiClips(track))
        return true;

    // μZX Instrument → MIDI to PSG → AY chip: a new chip goes after the track's instrument, and each other
    // device in front of the next
    auto& plugins = track.pluginList;
    auto* instrument = plugins.findFirstPluginOfType<uZX::ChipInstrumentPlugin>();
    const auto insertBefore = [&](const char* type, const tracktion::Plugin& next) {
        auto plugin = track.edit.getPluginCache().createNewPlugin(type, {});
        plugins.insertPlugin(plugin, plugins.indexOf(&next), nullptr);
        return plugin;
    };
    auto& chip = ensureAYPluginOnTrack(track, instrument != nullptr ? plugins.indexOf(instrument) + 1 : 0);
    const auto converter = insertBefore(uZX::NotesToPsgPlugin::xmlTypeName, chip);
    if (instrument == nullptr)
        insertBefore(uZX::ChipInstrumentPlugin::xmlTypeName, *converter);
    return true;
}

namespace {

// Within a microsecond, as PlayWholeEdit takes times: a saved edit reads them back from text
constexpr auto timeTolerance = tracktion::TimeDuration::fromSeconds(PlayWholeEdit::tolerance);

/** Four bars, from the start of the bar `time` is in. */
tracktion::TimeRange fourBarsAt(const tracktion::TempoSequence& tempo, tracktion::TimePosition time) {
    // The time of a bar's start may read back as a hair before the bar
    const int bar = tempo.toBarsAndBeats(time + timeTolerance).bars;
    return {tempo.toTime(tracktion::tempo::BarsAndBeats {bar, {}, 0}),
            tempo.toTime(tracktion::tempo::BarsAndBeats {bar + 4, {}, 0})};
}

/** Where addMidiClip puts its clip, or why it adds none. */
struct MidiClipPlace
{
    tracktion::AudioTrack* track = nullptr;
    tracktion::TimeRange range;
    String refusal;  // what to tell the user, when there is no place
};

MidiClipPlace findMidiClipPlace(tracktion::Edit& edit, tracktion::SelectionManager& selectionManager) {
    auto* track = dynamic_cast<tracktion::AudioTrack*>(getTrackOfSelection(selectionManager));
    if (track == nullptr || ! tracktion::containsTrack(edit, *track))
        return {nullptr, {}, "Select a track, or a clip on it, to add a MIDI clip."};

    if (const auto refusal = getMidiClipRefusal(*track); refusal.isNotEmpty())
        return {nullptr, {}, refusal};

    // A loop range that is the whole edit is the one an edit has until another is set. PlayWholeEdit moves it
    // to a new end of the edit in a message of its own: until that has run, the range of before reads as a set one
    auto& transport = edit.getTransport();
    const auto loop = transport.getLoopRange();
    const bool loopSet = loop.getLength() > timeTolerance
                         && ! PlayWholeEdit::isWholeEdit(loop, PlayWholeEdit::getEnd(edit));
    auto range = loopSet ? loop : fourBarsAt(edit.tempoSequence, transport.getPosition());

    // A clip that ends where this one starts is not in its way, also when its end reads a hair later
    const auto start = range.getStart() + timeTolerance;
    for (const auto* other : track->getClips()) {
        const auto taken = other->getEditTimeRange();
        if (taken.contains(start))
            return {nullptr, {}, "There is a clip where the MIDI clip would start."};
        if (taken.getStart() > start)
            range = range.withEnd(std::min(range.getEnd(), taken.getStart()));
    }
    return {track, range, {}};
}

}  // namespace

bool canAddMidiClip(tracktion::Edit& edit, tracktion::SelectionManager& selectionManager) {
    return findMidiClipPlace(edit, selectionManager).track != nullptr;
}

tracktion::MidiClip::Ptr addMidiClip(tracktion::Edit& edit, tracktion::SelectionManager& selectionManager) {
    const auto place = findMidiClipPlace(edit, selectionManager);
    if (place.track == nullptr) {
        edit.engine.getUIBehaviour().showWarningMessage(place.refusal);
        return {};
    }

    auto& undo = edit.getUndoManager();
    undo.beginNewTransaction("Add MIDI Clip");
    tracktion::MidiClip::Ptr clip;
    if (ensureMidiDevicesOnTrack(*place.track))  // as it does wherever a place was found
        clip = place.track->insertMIDIClip("MIDI", place.range, &selectionManager);  // says so itself if it can't
    if (clip == nullptr) {
        // Nothing of the step stays: not the devices, nor its name for the next change
        if (! undo.undoCurrentTransactionOnly())
            undo.beginNewTransaction();
        return {};
    }

    // Each note on a channel of its own, so the notes of a chord can differ in bend, pressure and timbre
    clip->setMPEMode(true);
    // Its track's colour, as a PSG clip has. The engine gave the new clip a hue by the track's index, of a
    // palette of its own, so the clip has no colour somebody chose
    clip->setColour(getTrackColour(place.track->getIndexInEditTrackList()));
    keepUndoTransactionForQueuedMessages(edit);
    return clip;
}

Array<PsgClip*> importPsgFiles(te::Edit& edit, const Array<File>& files, te::TimePosition start,
                               te::AudioTrack* firstTrack,
                               const std::function<void(uZX::AYChipPlugin&)>& prepareChip) {
    Array<PsgClip*> clips;
    if (firstTrack != nullptr && ! takesPsgClips(*firstTrack))
        firstTrack = nullptr;
    const bool emptyProject =
        std::ranges::all_of(te::getAudioTracks(edit), [](const auto* track) { return track->getClips().isEmpty(); });
    std::list<uZX::TrackerModule> tunes;  // their data, for the tempo detection below
    uZX::TrackerModule facts;  // what the files say of the one tune they are, the first to state it first
    std::vector<const uZX::PsgData*> chips;
    std::vector<uZX::AYChipPlugin*> newChips;  // on tracks that were empty: their settings are the tune's
    std::optional<double> tuneClock;  // the first clip's, when its file states the clock
    for (const auto& f : files) {
        auto read = readTuneOrShowError(f, edit.engine.getUIBehaviour());
        if (! read)
            continue;

        auto& tune = tunes.emplace_back(std::move(*read));
        const auto name = tune.metadata.getValue("title", f.getFileNameWithoutExtension());
        // What the file's zxart name adds to what the tune says of itself, such as its year and party;
        // after the track's name above, which stays the tune's own title or the file's name
        ProjectMetadata::fillEmpty(tune.metadata, uZX::readZxArtName(f.getFileNameWithoutExtension()));
        uZX::addFacts(facts, tune);
        for (size_t i = 0; i < tune.chips.size(); ++i) {
            const auto& tuneChip = tune.chips[i];
            auto& data = tune.chips[i].psg;
            const auto chipName = tune.chips.size() > 1 ? name + " " + String((int) i + 1) : name;
            auto* track = clips.isEmpty() && firstTrack != nullptr ? firstTrack : addAudioTrackAfter(edit, nullptr);
            const bool emptyTrack = track->getClips().isEmpty();
            if (emptyTrack)
                track->setName(chipName);

            te::ClipPosition pos = {{start, te::TimeDuration::fromSeconds(data.getLengthSeconds())}, {}};
            // TODO make it ThreadBackgroundJob
            if (auto clip = PsgClip::insertTo(*track, data, pos, chipName)) {
                track->changed();
                setProjectFps(edit, data.getFrameRate());
                auto& chip = ensureAYPluginOnTrack(*track);
                // What the tune says of its chip, such as the clock it was written for, on a track no other clip
                // plays at its own settings
                if (emptyTrack) {
                    if (prepareChip)
                        prepareChip(chip);
                    if (tuneChip.clock)
                        chip.staticParams.chipClock.setStoredValue(*tuneChip.clock / uZX::MHz);
                    if (tuneChip.type)
                        chip.staticParams.chipType.setStoredValue(*tuneChip.type);
                    if (tuneChip.mono)
                        chip.dynamicParams.stereoWidth.setStoredValue(0.0f);
                    newChips.push_back(&chip);
                }
                // Timer effects, part of the same undo step as the clip
                if (const auto& timers = tuneChip.timers; ! timers.events.empty())
                    clip->getTimers().set(timers.bank, timers.chipIndex, timers.events, &edit.getUndoManager());
                if (clips.isEmpty())
                    tuneClock = tuneChip.clock;
                clips.add(clip.get());
                chips.push_back(&data);
            }
        }
    }
    if (clips.isEmpty())
        return clips;
    if (clips.size() > 1) {
        PsgClip::linkAsOneTune(clips);
        // The chips of a Turbo Sound tune add up: each plays lower, so together they don't clip the output
        for (auto* chip : newChips)
            chip->dynamicParams.volume.setStoredValue(uZX::AYChipPlugin::defaultVolumeFor(clips.size()));
    }

    // Files imported together are one tune: the first that states a tuning, rows or a loop states it for the tune
    if (facts.table)
        clips.getFirst()->chooseTuningTable(*facts.table);
    else if (facts.fit)
        clips.getFirst()->chooseFit(*facts.fit);
    // A fitted tuning only guesses the clock; a tune that states it was written for that one
    else if (const auto& fit = clips.getFirst()->getTuning().fit; fit && tuneClock)
        clips.getFirst()->chooseFit(atClock(*fit, *tuneClock));
    PsgTempo::applyToEdit(clips, chips,
                          {.rows = facts.rowStarts, .patterns = facts.patternStarts, .loopFrame = facts.loopFrame});

    // A tune that loops plays looping in a project it is all of, from its loop to its end; the frames keep their times
    // through the tempo above. Into a project with other clips only a loop back past its start sets the loop range,
    // and looping stays as it was.
    if (facts.loopFrame && (emptyProject || *facts.loopFrame > 0)) {
        auto& first = *clips.getFirst();
        auto& transport = edit.getTransport();
        // Wherever the clip put the frame, and not before the clip: a silent lead-in may be trimmed off
        const auto loopStart = std::max(PsgList::getEditTime(first, (int) *facts.loopFrame), first.getPosition().getStart());
        transport.setLoopRange({loopStart, first.getPosition().getEnd()});
        if (emptyProject)
            transport.looping = true;
    }

    // A project the tune is all of says what the tune says of itself
    if (emptyProject)
        ProjectMetadata::fillEmpty(edit, facts.metadata);
    return clips;
}

void withTurboSoundSet(const Array<File>& files, std::function<void (const Array<File>&)> callback) {
    const auto set = files.size() == 1 ? uZX::findTurboSoundSet(files[0]) : Array<File>();
    if (set.isEmpty()) {
        callback(files);
        return;
    }

    StringArray names;
    for (const auto& f : set)
        names.add(f.getFileName());

    auto options = MessageBoxOptions()
        .withIconType(MessageBoxIconType::QuestionIcon)
        .withTitle("Turbo Sound")
        .withMessage("\"" + files[0].getFileName() + "\" looks like one chip of a Turbo Sound tune: "
                     + names.joinIntoString(", ") + ". Open all of them, each on its own track?")
        .withButton("All " + String(set.size()) + " Files")
        .withButton("This File Only")
        .withButton("Cancel");

    NativeMessageBox::showAsync(options, [files, set, callback = std::move(callback)](int result) {
        if (result == 0)
            callback(set);
        else if (result == 1)
            callback(files);
    });
}

void importPsgAsClip(te::Edit& targetEdit, te::SelectionManager& selectionManager, bool insertAtCursor) {
    // The macOS file panel is not modal: the edit may be closed before a file is picked.
    browseForPSGFiles(targetEdit.engine, [safeEdit = te::SafeSelectable<te::Edit>(targetEdit), &selectionManager,
                                         insertAtCursor](const Array<File>& picked) {
        withTurboSoundSet(picked, [safeEdit, &selectionManager, insertAtCursor](const Array<File>& files) {
            if (safeEdit == nullptr)
                return;
            auto& edit = *safeEdit.get();
            auto* selected = files.size() == 1 ? dynamic_cast<te::AudioTrack*>(selectionManager.getSelectedObject(0))
                                               : nullptr;
            importPsgFiles(edit, files, insertAtCursor ? edit.getTransport().getPosition() : te::TimePosition(),
                           selected);
        });
    });
}

void importAudioAsClip(te::Edit& targetEdit, te::SelectionManager& selectionManager, bool insertAtCursor) {
    browseForAudioFile(targetEdit.engine, [safeEdit = te::SafeSelectable<te::Edit>(targetEdit), &selectionManager,
                                          insertAtCursor](const File& f) {
        if (safeEdit == nullptr || !f.existsAsFile()) {
            return;
        }
        auto& edit = *safeEdit.get();

        // Validate audio file
        te::AudioFile audioFile(edit.engine, f);
        if (!audioFile.isValid()) {
            edit.engine.getUIBehaviour().showWarningMessage("Invalid audio file: " + f.getFileName());
            return;
        }

        // Get or create track
        auto track = getSelectedOrInsertAudioTrack(edit, selectionManager, f.getFileNameWithoutExtension());
        jassert(track != nullptr);

        // Rename track if empty
        if (track->getClips().size() == 0) {
            track->setName(f.getFileNameWithoutExtension());
        }

        // Determine insert position
        te::TimePosition insertTime;
        if (insertAtCursor) {
            insertTime = edit.getTransport().getPosition();
        }

        // Create clip position with audio file duration
        te::ClipPosition pos = {{insertTime, te::TimeDuration::fromSeconds(audioFile.getLength())}, {}};

        // Insert audio clip
        if (auto clip = track->insertWaveClip(
            f.getFileNameWithoutExtension(),
            f,
            pos,
            false  // deleteExistingClips
        )) {
            // Disable time-stretching features
            clip->setAutoTempo(false);
            clip->setAutoPitch(false);

            // Notify track of changes
            track->changed();
        } else {
            edit.engine.getUIBehaviour().showWarningMessage("Failed to insert audio clip");
        }
    });
}

void removeUnusedRenderFiles(te::Edit& edit) {
    auto rendersDir = EditFileOps::getRendersDirectory(edit);
    TRACKTION_LOG("Cleaning renders directory " + rendersDir.getFullPathName());

    Array<File> usedFiles;
    for (auto audioTrack : getAudioTracks(edit))
        for (auto clip : audioTrack->getClips())
            if (auto waveClip = dynamic_cast<te::AudioClipBase*>(clip)) {
                usedFiles.add(waveClip->getOriginalFile());
            }

    for (auto& file : rendersDir.findChildFiles(File::findFiles, false, "0_*.wav")) {
        if (!usedFiles.contains(file)) {
            file.deleteFile();
        }
    }
}

File getFreezeFileForTrack(const te::AudioTrack& track) {
    auto location = EditFileOps::getRendersDirectory(track.edit);
    location.createDirectory();
    auto file = location.getChildFile("0_" + track.itemID.toString() + ".wav");

    // TODO on exit, remove all unused files in Renders directory
    file = te::getNonExistentSiblingWithIncrementedNumberSuffix(file, true);
    return file;
}

namespace {

class TrackRenderTask : public te::Renderer::RenderTask
{
public:
    enum class Outcome { Incomplete, Succeeded, Failed };

    TrackRenderTask(const String& description, const te::Renderer::Parameters& parameters)
        : RenderTask(description, parameters, nullptr, nullptr) {}

    bool canCancel() const override { return true; }
    Outcome getOutcome() const { return outcome_.load(); }

    float getCurrentTaskProgress() override {
        // Tracktion's progress can reach 100% while the render tail is still running.
        return getOutcome() == Outcome::Incomplete ? std::min(0.99f, RenderTask::getCurrentTaskProgress()) : 1.0f;
    }

    JobStatus runJob() override {
        const auto status = RenderTask::runJob();
        // The progress dialog also signals exit when closing after a successful run.
        if (status == jobHasFinished && !shouldExit())
            outcome_.store(errorMessage.isEmpty() ? Outcome::Succeeded : Outcome::Failed);
        return status;
    }

private:
    std::atomic<Outcome> outcome_{Outcome::Incomplete};
};

struct ScopedTrackUnmute
{
    explicit ScopedTrackUnmute(te::AudioTrack& source) : track(source), wasMuted(source.isMuted(false)) {
        track.setMute(false);
    }
    ~ScopedTrackUnmute() { track.setMute(wasMuted); }

    te::AudioTrack& track;
    const bool wasMuted;
};

/** Has MIDI to PSG give what it writes to a recorder. The chips it writes to are left out of what is rendered:
    emulating them would take most of the time, for a sound nobody hears. */
struct ScopedPsgRecording
{
    ScopedPsgRecording(te::AudioTrack& t, uZX::NotesToPsgPlugin& m, PsgRecorder& recorder) : track(t), mixer(m) {
        leaveOutChips(true);
        mixer.setRecorder(&recorder);
    }
    ~ScopedPsgRecording() {
        mixer.setRecorder(nullptr);
        leaveOutChips(false);
    }
    void leaveOutChips(bool leftOut) const {
        for (auto* plugin : track.pluginList)
            if (auto* chip = dynamic_cast<uZX::AYChipPlugin*>(plugin))
                chip->setLeftOutOfGraph(leftOut);
    }

    te::AudioTrack& track;
    uZX::NotesToPsgPlugin& mixer;
};

te::Renderer::Parameters makeTrackRenderParameters(te::AudioTrack& track, const File& destination) {
    auto& edit = track.edit;
    auto& dm = edit.engine.getDeviceManager();
    juce::Array<te::EditItemID> trackIDs { track.itemID };

    te::Renderer::Parameters r(edit);
    r.tracksToDo.setBit(track.getIndexInEditTrackList());
    r.destFile = destination;
    r.audioFormat = edit.engine.getAudioFileFormatManager().getDefaultFormat();
    r.blockSizeForAudio = dm.getBlockSize();
    r.sampleRateForAudio = dm.getSampleRate();
    r.time = { {}, track.getLengthIncludingInputTracks() };
    r.endAllowance = te::RenderOptions::findEndAllowance(edit, &trackIDs, nullptr);
    r.checkNodesForAudio = false;
    r.canRenderInMono = true;
    r.mustRenderInMono = false;
    r.usePlugins = true;
    r.useMasterPlugins = false;
    return r;
}

/** Renders a track behind a progress bar. Gives the engine's error, empty when there is none, or nothing if the
    render was cancelled or the track has no length, which the user is told. */
std::optional<String> runTrackRender(te::AudioTrack& track, const te::Renderer::Parameters& parameters, const String& what) {
    auto& edit = track.edit;
    auto& ui = edit.engine.getUIBehaviour();
    if (te::toSamples(parameters.time.getLength(), parameters.sampleRateForAudio) <= 0) {
        ui.showWarningMessage("This track has no " + what + " to render.");
        return std::nullopt;
    }

    const te::Edit::ScopedRenderStatus renderStatus(edit, true);
    const ScopedTrackUnmute unmute(track);
    te::TransportControl::stopAllTransports(edit.engine, false, true);
    TrackRenderTask task(String("Rendering track \"") + track.getName() + "\" to " + what, parameters);
    ui.runTaskWithProgressBar(task);
    if (task.getOutcome() == TrackRenderTask::Outcome::Incomplete)
        return std::nullopt;
    return task.errorMessage;
}

bool renderTrackToFile(te::AudioTrack& track, const te::Renderer::Parameters& parameters) {
    auto& ui = track.edit.engine.getUIBehaviour();
    const auto error = runTrackRender(track, parameters, "audio");
    if (!error.has_value())
        return false;
    if (error->isNotEmpty()) {
        ui.showWarningMessage(*error);
        return false;
    }

    std::unique_ptr<juce::AudioFormatReader> reader(
        te::AudioFileUtils::createReaderFor(track.edit.engine, parameters.destFile));
    if (reader == nullptr
        || reader->lengthInSamples < te::toSamples(parameters.time.getLength(), parameters.sampleRateForAudio)) {
        ui.showWarningMessage("The render did not produce a complete audio file.");
        return false;
    }

    return true;
}

}  // namespace

te::AudioTrack* renderSelectedTracksToAudioTrack(te::Edit& edit, te::SelectionManager& selectionManager) {
    auto& ui = edit.engine.getUIBehaviour();
    const te::AudioTrack::Ptr track(dynamic_cast<te::AudioTrack*>(selectionManager.getSelectedObject(0)));
    if (track == nullptr || !te::containsTrack(edit, *track)) {
        ui.showWarningMessage("Select an audio track to render.");
        return nullptr;
    }

    const auto freezeFile = getFreezeFileForTrack(*track);
    if (!freezeFile.getParentDirectory().isDirectory()) {
        ui.showWarningMessage("Could not create the folder for rendered audio.");
        return nullptr;
    }

    const juce::TemporaryFile staging(freezeFile, juce::TemporaryFile::useHiddenFile);
    const auto parameters = makeTrackRenderParameters(*track, staging.getFile());
    if (!renderTrackToFile(*track, parameters))
        return nullptr;

    if (!te::containsTrack(edit, *track)) {
        ui.showWarningMessage("The source track was removed during rendering.");
        return nullptr;
    }

    if (freezeFile.exists() || !staging.getFile().moveFileTo(freezeFile)) {
        ui.showWarningMessage("Could not save the rendered audio file.");
        return nullptr;
    }

    auto& undo = edit.getUndoManager();
    undo.beginNewTransaction("Render to Audio");
    auto* added = addAudioTrackAfter(edit, track.get());
    auto clip = added != nullptr
        ? added->insertWaveClip(String("Frozen ") + track->getName(), freezeFile, {parameters.time, {}}, false)
        : te::WaveAudioClip::Ptr{};
    if (clip == nullptr) {
        undo.undoCurrentTransactionOnly();
        if (freezeFile.deleteFile())
            ui.showWarningMessage("Could not add the rendered audio to a new track.");
        else
            ui.showWarningMessage("Could not add the rendered audio to a new track. "
                                  "The audio file is still in the Renders folder.");
        return nullptr;
    }

    clip->setAutoTempo(false);
    clip->setAutoPitch(false);
    track->state.setProperty(te::IDs::mute, true, &undo);
    selectionManager.select({added});
    keepUndoTransactionForQueuedMessages(edit);
    return added;
}

static uZX::NotesToPsgPlugin* findMixerOnSelectedTrack(te::SelectionManager& selectionManager) {
    auto* track = dynamic_cast<te::AudioTrack*>(selectionManager.getSelectedObject(0));
    return track != nullptr ? track->pluginList.findFirstPluginOfType<uZX::NotesToPsgPlugin>() : nullptr;
}

bool canRenderSelectedTrackToPsg(te::SelectionManager& selectionManager) {
    return findMixerOnSelectedTrack(selectionManager) != nullptr;
}

te::AudioTrack* renderSelectedTrackToPsgTrack(te::Edit& edit, te::SelectionManager& selectionManager) {
    auto& ui = edit.engine.getUIBehaviour();
    const te::AudioTrack::Ptr track(dynamic_cast<te::AudioTrack*>(selectionManager.getSelectedObject(0)));
    const uZX::NotesToPsgPlugin::Ptr mixer(findMixerOnSelectedTrack(selectionManager));
    if (mixer == nullptr || !te::containsTrack(edit, *track)) {
        ui.showWarningMessage("Select a track with MIDI to PSG to render.");
        return nullptr;
    }

    auto rendersDir = EditFileOps::getRendersDirectory(edit);
    rendersDir.createDirectory();
    if (!rendersDir.isDirectory()) {
        ui.showWarningMessage("Could not create the folder for rendered files.");
        return nullptr;
    }

    // The engine renders the track's MIDI, faster than a sound by its half second of warm-up. Its file is
    // thrown away: what MIDI to PSG writes on the way is kept
    const juce::TemporaryFile midi(rendersDir.getChildFile("psg.mid"), juce::TemporaryFile::useHiddenFile);
    auto parameters = makeTrackRenderParameters(*track, midi.getFile());
    parameters.createMidiFile = true;
    PsgRecorder recorder(uZX::noteFrameRate);
    {
        // Held around the recording, so that nothing is played live into it, and the chips are back when
        // playback gets its graph again
        const te::Edit::ScopedRenderStatus renderStatus(edit, true);
        const ScopedPsgRecording recording(*track, *mixer, recorder);
        // An error is of the MIDI file, that nothing is in it or it can't be written, and it is not wanted
        if (!runTrackRender(*track, parameters, "PSG").has_value())
            return nullptr;
    }

    if (!te::containsTrack(edit, *track)) {
        ui.showWarningMessage("The source track was removed during rendering.");
        return nullptr;
    }

    auto data = recorder.finish(parameters.time.getLength().inSeconds());
    if (std::all_of(data.frames.begin(), data.frames.end(), [](const auto& frame) { return frame.isEmpty(); })) {
        ui.showWarningMessage("The track sent nothing to the chip, so there is no PSG to render.");
        return nullptr;
    }

    const auto psgFile = te::getNonExistentSiblingWithIncrementedNumberSuffix(
        rendersDir.getChildFile(File::createLegalFileName(track->getName()) + ".psg"), false);
    {
        uZX::PsgFile file(psgFile);
        file.getData() = data;
        FileOutputStream stream(psgFile);
        const bool written = stream.openedOk() && file.writeTo(stream);
        stream.flush();
        if (!written || stream.getStatus().failed()) {
            psgFile.deleteFile();
            ui.showWarningMessage("Could not save the PSG file.");
            return nullptr;
        }
    }

    auto& undo = edit.getUndoManager();
    undo.beginNewTransaction("Render to PSG");
    auto* added = addAudioTrackAfter(edit, track.get());
    const te::ClipPosition position {{te::TimePosition(), te::TimeDuration::fromSeconds(data.getLengthSeconds())}, {}};
    auto clip = added != nullptr ? PsgClip::insertTo(*added, data, position, track->getName()) : PsgClip::Ptr {};
    if (clip == nullptr) {
        undo.undoCurrentTransactionOnly();
        ui.showWarningMessage("Could not add the rendered PSG to a new track. The file is in the Renders folder: "
                              + psgFile.getFileName());
        return nullptr;
    }

    added->setName(track->getName() + " PSG");
    // The periods were made for the clock MIDI to PSG played at
    ensureAYPluginOnTrack(*added).staticParams.chipClock.setStoredValue(mixer->getChipClock() / uZX::MHz);
    track->state.setProperty(te::IDs::mute, true, &undo);
    selectionManager.select({added});
    keepUndoTransactionForQueuedMessages(edit);
    return added;
}

File getLastCsvExportDirectory() {
    PropertiesFile::Options options;
    options.applicationName = JUCEApplication::getInstance()->getApplicationName();
    options.filenameSuffix = ".settings";
    options.osxLibrarySubFolder = "Application Support";

    PropertiesFile settings(options);
    String lastExportPath = settings.getValue("lastCsvExportDirectory",
                                             File::getSpecialLocation(File::userDesktopDirectory).getFullPathName());
    File lastExportDir(lastExportPath);

    // If the saved directory doesn't exist anymore, fallback to desktop
    if (!lastExportDir.exists() || !lastExportDir.isDirectory()) {
        return File::getSpecialLocation(File::userDesktopDirectory);
    }

    return lastExportDir;
}

void setLastCsvExportDirectory(const File& directory) {
    PropertiesFile::Options options;
    options.applicationName = JUCEApplication::getInstance()->getApplicationName();
    options.filenameSuffix = ".settings";
    options.osxLibrarySubFolder = "Application Support";

    PropertiesFile settings(options);
    settings.setValue("lastCsvExportDirectory", directory.getFullPathName());
    settings.saveIfNeeded();
}

}  // namespace MoTool::Helpers
