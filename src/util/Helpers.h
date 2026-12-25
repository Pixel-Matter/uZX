#pragma once

#include <JuceHeader.h>

namespace te = tracktion;

namespace MoTool { class PsgClip; }
namespace MoTool::uZX { class AYChipPlugin; }

namespace MoTool::Helpers {

void visitAllMidiClips(te::Edit& edit, std::function<bool (te::MidiClip&)> func);
void rescaleAllMidiClipsToFit(te::Edit& edit);

te::TimeRange getEffectiveClipsTimeRange(te::Edit& edit);

te::AudioTrack* addAudioTrackAfter(te::Edit& edit, te::Track* track);
te::AudioTrack* getSelectedOrInsertAudioTrack(te::Edit& edit, te::SelectionManager& selectionManager, String name = {});
te::AudioTrack* addAndSelectAudioTrack(te::Edit& edit, te::SelectionManager& selectionManager);

// te::AutomationTrack* addAutomationTrackAfter(te::Edit& edit, te::Track* track);
// te::AutomationTrack* addAndSelectAutomationTrack(te::Edit& edit, te::SelectionManager& selectionManager);

/** Whether the file's extension is one of a tune uZX imports: a PSG register dump, a TAYM, an MTC or a
    tracker module (see uZX::getTuneExtensions). */
bool isTuneFile(const File& file);
/** The same extensions as a file chooser wildcard: "*.psg;*.taym;*.pt3;...". */
String getTuneFileWildcard();

/** The track's AY chip, added if the track has none: as its first device, or as the one at `index`. */
uZX::AYChipPlugin& ensureAYPluginOnTrack(te::AudioTrack& track, int index = 0);

/** The track the selection means: the selected track, else the selected clip's track, else the track of the
    selected notes. Null without any of them. */
tracktion::Track* getTrackOfSelection(tracktion::SelectionManager& selectionManager);

/** Gives the track the devices a MIDI clip sounds through: μZX Instrument and MIDI to PSG in front of its first
    AY chip, which is added after them when the track has none (see ensureAYPluginOnTrack). An instrument the
    track has stays where it is and no other is added: a new chip then goes right after it. Each device is added
    undoably. A track that plays MIDI clips as it is keeps its devices: one with MIDI to PSG, or with an
    instrument that is no AY chip. False, with nothing added, for a track a MIDI clip does not go on:
    - one that holds a PSG clip, whatever its devices: a PSG clip plays as MIDI controllers to the chip, which
      neither device passes on;
    - one that holds an audio clip and is to get an AY chip, which would play in place of the clip;
    - one with no room for the devices. */
bool ensureMidiDevicesOnTrack(tracktion::AudioTrack& track);

/** True if addMidiClip has a place for a clip: a track or a clip is selected (see getTrackOfSelection), the
    track is one ensureMidiDevicesOnTrack takes, and the clip would not start inside another. */
bool canAddMidiClip(tracktion::Edit& edit, tracktion::SelectionManager& selectionManager);

/** Adds an empty MIDI clip, in MPE mode, to the selected track or the selected clip's track, selects it and
    returns it. The clip covers the loop range when the edit has one other than the whole of it, else four bars
    from the start of the playhead's bar, and ends where the track's next clip starts if that is sooner. The
    track gets the devices of ensureMidiDevicesOnTrack, and the clip its track's colour (getTrackColour), in
    the same undo step. Where canAddMidiClip is false,
    or the track takes no more clips, nothing is changed, the user is told why, and null is returned. */
tracktion::MidiClip::Ptr addMidiClip(tracktion::Edit& edit, tracktion::SelectionManager& selectionManager);

/** Adds each PSG file or tracker module at `start` on a new track named after it, the first one
    on `firstTrack` instead when given. Not on one with the devices of MIDI clips, behind which a PSG clip is
    not heard: μZX Instrument, MIDI to PSG or an instrument that is no AY chip. Nor on one that holds an audio
    clip and has no AY chip, which would silence the clip. Skips unreadable files with an error. A module adds
    a track
    per AY chip (two for Turbo Sound) named after its title, else its file. The files play
    together as one tune (the chips of a Turbo Sound tune): their tempo is detected together (see
    PsgTempo::applyToEdit), and so are their tuning and key (see PsgClip::linkAsOneTune). A
    module's note table, when uZX has it, is chosen for the tune, its rows set the tempo
    grid, and a loop that goes back past its start sets the loop range, from there to the end of
    the clip. Into a project with no clips, the tunes bring their title, author and the like (see
    ProjectMetadata::fillEmpty), and the files' zxart names what the tunes leave out (see
    uZX::readZxArtName). `prepareChip`, when given, gets each AY chip added, before what the tune says of
    its chip is set on it, so the tune's own settings win. Returns the clips added. */
Array<PsgClip*> importPsgFiles(te::Edit& edit, const Array<File>& files, te::TimePosition start = {},
                               te::AudioTrack* firstTrack = nullptr,
                               const std::function<void(uZX::AYChipPlugin&)>& prepareChip = {});

/** Calls back with the files to open: when `files` is a single PSG of a Turbo Sound set (see
    uZX::findTurboSoundSet), asks first whether to take the whole set. Not called on Cancel. */
void withTurboSoundSet(const Array<File>& files, std::function<void (const Array<File>&)> callback);

/** Browses for PSG files; one goes on the selected track, as importPsgFiles puts it there, several on new
    tracks. */
void importPsgAsClip(te::Edit &edit, te::SelectionManager& selectionManager, bool insertAtCursor = false);
void importAudioAsClip(te::Edit& edit, te::SelectionManager& selectionManager, bool insertAtCursor = false);

void removeUnusedRenderFiles(te::Edit& edit);
File getFreezeFileForTrack(const te::AudioTrack& track);
te::AudioTrack* renderSelectedTracksToAudioTrack(te::Edit& edit, te::SelectionManager& selectionManager);

/** True if the selected track has MIDI to PSG, whose output a render to PSG keeps. */
bool canRenderSelectedTrackToPsg(te::SelectionManager& selectionManager);

/** Plays the selected track as a render to audio does and keeps what its MIDI to PSG tells the chip: as a
    .psg file in the project's Renders folder, and as a PSG clip on a new track with an AY chip at the clock
    the notes were tuned for. Mutes the source and selects the new track, which it returns; nothing is
    changed and null returned if the render fails or is cancelled. */
te::AudioTrack* renderSelectedTrackToPsgTrack(te::Edit& edit, te::SelectionManager& selectionManager);

// CSV export directory persistence
File getLastCsvExportDirectory();
void setLastCsvExportDirectory(const File& directory);

}  // namespace MoTool::Helpers