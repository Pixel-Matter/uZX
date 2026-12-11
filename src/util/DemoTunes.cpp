#include "DemoTunes.h"

#include "../controllers/PropertyStorage.h"

namespace MoTool::DemoTunes {

File getFolder(tracktion::PropertyStorage& storage) {
    return MoTool::PropertyStorage::getAppDataFolder(storage.getApplicationName()).getChildFile("Demos");
}

File writeFile(const Tune& tune, const File& folder) {
    const auto file = folder.getChildFile(tune.fileName);
    MemoryBlock existing;
    if (file.loadFileAsData(existing) && existing.matches(tune.data, static_cast<size_t>(tune.size)))
        return file;
    if (!folder.createDirectory().wasOk() || !file.replaceWithData(tune.data, static_cast<size_t>(tune.size)))
        return {};
    return file;
}

}  // namespace MoTool::DemoTunes
