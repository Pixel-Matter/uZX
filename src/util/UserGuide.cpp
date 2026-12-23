#include "UserGuide.h"

#include "../controllers/PropertyStorage.h"

namespace MoTool::UserGuide {

namespace {
constexpr char startPage[] = "guide/quick-start.html";
constexpr char site[] = "https://pixelmatter.org/uZX/";
}  // namespace

File unpack(std::span<const char> archive, const File& folder) {
    const auto page = folder.getChildFile(startPage);
    // Written after the pages, so that an unpacking cut short is done again
    const auto unpacked = folder.getChildFile("guide.zip");
    MemoryBlock existing;
    if (page.existsAsFile() && unpacked.loadFileAsData(existing) && existing.matches(archive.data(), archive.size()))
        return page;

    MemoryInputStream stream(archive.data(), archive.size(), false);
    ZipFile zip(stream);
    if (zip.getIndexOfFileName(startPage) < 0 || zip.uncompressTo(folder).failed())
        return {};
    unpacked.replaceWithData(archive.data(), archive.size());
    return page;
}

void open(tracktion::PropertyStorage& storage) {
    if (const auto archive = getArchive(); !archive.empty()) {
        const auto folder =
            MoTool::PropertyStorage::getAppDataFolder(storage.getApplicationName()).getChildFile("Guide");
        if (const auto page = unpack(archive, folder); page.existsAsFile() && page.startAsProcess())
            return;
    }
    URL(String(site) + startPage).launchInDefaultBrowser();
}

}  // namespace MoTool::UserGuide
