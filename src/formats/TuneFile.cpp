#include "TuneFile.h"

#include "mtc/MtcFile.h"
#include "psg/PsgFile.h"
#include "taym/TaymFile.h"

namespace MoTool::uZX {

std::optional<TrackerModule> readPsgModule(const juce::MemoryBlock& bytes) {
    PsgFile psg{juce::File()};
    if (!psg.readFrom(bytes.getData(), bytes.getSize()))
        return {};
    TrackerModule tune;
    tune.chips.emplace_back().psg = std::move(psg.getData());
    return tune;
}

std::optional<TrackerModule> readTune(const juce::MemoryBlock& bytes) {
    if (auto psg = readPsgModule(bytes))
        return psg;
    if (looksLikeTaym(bytes))
        return readTaymModule(bytes);
    if (looksLikeMtc(bytes))
        return readMtcModule(bytes, readTune);

    // The largest Vortex Tracker text modules are a few hundred KB
    constexpr size_t maxModuleSize = 4 * 1024 * 1024;
    if (bytes.getSize() <= maxModuleSize)
        return readTrackerModule(bytes);
    return {};
}

const juce::StringArray& getTuneExtensions() {
    static const auto extensions = [] {
        juce::StringArray all{"psg"};  // not .ay: AYEmul files are Z80 code, which needs an emulator to play
        all.addArray(getTaymExtensions());
        all.addArray(getMtcExtensions());
        all.addArray(getTrackerModuleExtensions());
        return all;
    }();
    return extensions;
}

}  // namespace MoTool::uZX
