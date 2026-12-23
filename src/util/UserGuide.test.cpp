#include "UserGuide.h"

namespace MoTool::Tests {

class UserGuideTest : public juce::UnitTest
{
public:
    UserGuideTest() : UnitTest("UserGuide", "MoTool") {}

    void runTest() override {
        const auto folder =
            File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("uzx-guide", "", false);

        beginTest("The guide is unpacked once, again when the app has another, and again when a page is gone");
        {
            const auto first = makeArchive("first"), second = makeArchive("second");
            const auto page = UserGuide::unpack(view(first), folder);
            expect(page.isAChildOf(folder));
            expectEquals(page.loadFileAsString(), String("first"));

            page.replaceWithText("left as it is");
            expect(UserGuide::unpack(view(first), folder) == page);
            expectEquals(page.loadFileAsString(), String("left as it is"));

            expect(UserGuide::unpack(view(second), folder) == page);
            expectEquals(page.loadFileAsString(), String("second"));

            page.deleteFile();
            expect(UserGuide::unpack(view(second), folder) == page);
            expectEquals(page.loadFileAsString(), String("second"));
        }

        beginTest("No page when the archive isn't one, or there is nowhere to write");
        {
            const MemoryBlock junk("not a zip", 9);
            expect(UserGuide::unpack(view(junk), folder) == File());
            const auto file = folder.getChildFile("file");
            file.replaceWithText("in the way");
            expect(UserGuide::unpack(view(makeArchive("page")), file) == File());
        }

        // Only a build given UZX_USER_GUIDE has one, as the releases are
        if (const auto archive = UserGuide::getArchive(); !archive.empty()) {
            beginTest("The guide this build carries opens");
            const auto own = folder.getChildFile("own");
            expect(UserGuide::unpack(archive, own).loadFileAsString().contains("Quick Start"));
            expect(own.getChildFile("site.css").existsAsFile());
        }

        folder.deleteRecursively();
    }

private:
    static MemoryBlock makeArchive(const String& text) {
        ZipFile::Builder builder;
        builder.addEntry(std::make_unique<MemoryInputStream>(text.toRawUTF8(), text.getNumBytesAsUTF8(), true),
                         9,
                         "guide/quick-start.html",
                         {});
        MemoryOutputStream out;
        builder.writeToStream(out, nullptr);
        return out.getMemoryBlock();
    }

    static std::span<const char> view(const MemoryBlock& block) {
        return {static_cast<const char*>(block.getData()), block.getSize()};
    }
};

static UserGuideTest userGuideTest;

}  // namespace MoTool::Tests
