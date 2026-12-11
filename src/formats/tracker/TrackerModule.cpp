#include "TrackerModule.h"

#include "../../models/ProjectMetadata.h"
#include "uzx/ay_module.h"

#include <map>
#include <string_view>

namespace MoTool::uZX {

namespace {

/** zxtune's names of the tables uZX has as presets, the same 96 periods each. zxtune's others
    (ASC's "ASM", ProSoundMaker, SQTracker, FastTracker, Fuxoft, PT 3.3's "Real") have none. */
std::optional<BuiltinTuningType> presetFor(std::string_view zxtuneTable) {
    using E = BuiltinTuningEnum;
    static const std::map<std::string_view, E::Enum> presets {
        {"SoundTracker", E::CustomST},
        {"SoundTrackerPro", E::CustomST},
        {"ProTracker2", E::CustomPT_1_ST},
        {"ProTracker3_ST", E::CustomPT_1_ST},
        {"ProTracker3.3", E::CustomPT_0_PT33},
        {"ProTracker3.4", E::CustomPT_0_PT},
        {"ProTracker3.3_ASM", E::CustomPT_2_ASM33},
        {"ProTracker3.4_ASM", E::CustomPT_2_ASM},
        {"ProTracker3.4_Real", E::CustomPT_3_REAL},
        {"NaturalScaled", E::CustomVT_4_NATURAL},
    };
    const auto found = presets.find(zxtuneTable);
    if (found == presets.end())
        return {};
    return BuiltinTuningType(found->second);
}

}  // namespace

void addFacts(TrackerModule& tune, const TrackerModule& more) {
    ProjectMetadata::fillEmpty(tune.metadata, more.metadata);
    if (! tune.table && ! tune.fit) {
        tune.table = more.table;
        tune.fit = more.fit;
    }
    if (tune.rowStarts.empty()) {
        tune.rowStarts = more.rowStarts;
        tune.patternStarts = more.patternStarts;
    }
    if (! tune.loopFrame)
        tune.loopFrame = more.loopFrame;
}

std::optional<TrackerModule> readTrackerModule(const juce::MemoryBlock& bytes) {
    const auto tune = UzxAY::Play(bytes.getData(), bytes.getSize());
    if (! tune)
        return {};

    TrackerModule module;
    for (const auto& played : tune->Chips) {
        auto& chip = module.chips.emplace_back().psg;
        chip.options.frameRate = tune->FrameRate;
        chip.frames.reserve(played.size());
        for (const auto& source : played) {
            PsgRegsFrame frame {};
            for (size_t reg = 0; reg < source.Registers.size(); ++reg) {
                if ((source.Written >> reg) & 1) {
                    frame.registers[reg] = source.Registers[reg];
                    frame.mask[reg] = true;
                }
            }
            chip.frames.push_back(frame);
        }
    }
    for (const auto& [key, text] : {std::pair {"title", &tune->Title}, {"artist", &tune->Author},
                                    {"tracker", &tune->Program}, {"date", &tune->Date},
                                    {"comment", &tune->Comment}, {"platform", &tune->Platform}})
        if (const auto value = juce::String::fromUTF8(text->data(), (int) text->size()).trim(); value.isNotEmpty())
            module.metadata.set(key, value);
    module.table = presetFor(tune->NoteTable);
    module.rowStarts = tune->RowStarts;
    module.patternStarts = tune->PatternStarts;
    module.loopFrame = tune->LoopFrame;
    if (tune->ChipClock > 0)
        for (auto& chip : module.chips)
            chip.clock = tune->ChipClock;
    return module;
}

const juce::StringArray& getTrackerModuleExtensions() {
    // zxtune finds the format from the content; these are the names the files usually have.
    // Vortex Tracker II saves its text modules as .vt2, its early versions as .txt. The Player
    // registers all but .txt with Finder (PLAYER_MODULE_EXTENSIONS in src/CMakeLists.txt).
    static const juce::StringArray extensions {"pt3", "pt2", "pt1", "stc", "st1", "st3", "stp", "asc", "as0",
                                               "sqt", "psc", "psm", "gtr", "ftc", "vt2", "txt"};
    return extensions;
}

}  // namespace MoTool::uZX
