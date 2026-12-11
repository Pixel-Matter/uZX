#include "MtcFile.h"

#include <JuceHeader.h>

#include <cstring>
#include <initializer_list>

#include "../../models/ProjectMetadata.h"
#include "../../models/PsgClip.h"
#include "../../plugins/uZX/aychip/AYPlugin.h"
#include "../../util/Helpers.h"
#include "../psg/PsgFile.h"

namespace MoTool::Tests {

using namespace MoTool::uZX;
namespace te = tracktion;

namespace {

/** A chunk: its tag, the size of its data big-endian, then the parts as its data, padded to an even length. */
juce::MemoryBlock chunk(const char* tag, std::initializer_list<juce::MemoryBlock> parts) {
    juce::MemoryBlock data;
    for (const auto& part : parts)
        data.append(part.getData(), part.getSize());
    juce::MemoryOutputStream out;
    out.write(tag, 4);
    out.writeIntBigEndian(static_cast<int>(data.getSize()));
    out << data;
    if (data.getSize() % 2 != 0)
        out.writeByte(0);
    return out.getMemoryBlock();
}

juce::MemoryBlock text(const char* s) {
    return {s, std::strlen(s)};
}

/** A PSG with a frame for each volume, each setting channel A's (register 8) to it. */
juce::MemoryBlock psg(std::initializer_list<uint8> volumes) {
    juce::MemoryOutputStream out;
    out.write("PSG\x1A", 4);
    for (int i = 0; i < 12; ++i)
        out.writeByte(0);
    for (const auto volume : volumes) {
        out.writeByte(static_cast<char>(0xFF));
        out.writeByte(8);
        out.writeByte(static_cast<char>(volume));
    }
    return out.getMemoryBlock();
}

/** A track's data read as a PSG. */
std::optional<TrackerModule> readPsg(const juce::MemoryBlock& bytes) {
    PsgFile file{juce::File()};
    if (!file.readFrom(bytes.getData(), bytes.getSize()))
        return {};
    TrackerModule tune;
    tune.chips.emplace_back().psg = std::move(file.getData());
    return tune;
}

}  // namespace

class MtcTests : public juce::UnitTest
{
public:
    MtcTests() : UnitTest("Mtc", "MoTool") {}

    void runTest() override {
        // Two chips of a Turbo Sound tune, of 2 and 3 frames: the second PSG is of odd length, so padded
        const auto tune =
            chunk("MTC1",
                  {chunk("NAME", {text("Tune")}),
                   chunk("AUTH", {text(" Someone ")}),
                   chunk("ANNO", {text("For two chips")}),
                   chunk("PROP", {text("Program=mtctool r3270")}),
                   chunk("TRCK", {chunk("DATA", {psg({1, 2})}), chunk("PROP", {text("Filename=tune_1.psg")})}),
                   chunk("TRCK", {chunk("DATA", {psg({3, 4, 5})})})});

        beginTest("An MTC's tracks are the tune's chips, in track order, each as long as its own");
        {
            expect(looksLikeMtc(tune));
            const auto read = readMtcModule(tune, readPsg);
            expect(read.has_value());
            if (read) {
                expectEquals(read->chips.size(), size_t{2});
                if (read->chips.size() == 2) {
                    const auto& first = read->chips[0].psg.frames;
                    const auto& second = read->chips[1].psg.frames;
                    expectEquals(first.size(), size_t{2});
                    expectEquals(second.size(), size_t{3});
                    if (first.size() == 2 && second.size() == 3) {
                        expectEquals((int) first[1].registers[8], 2);
                        expectEquals((int) second[2].registers[8], 5);
                    }
                }
            }
        }

        beginTest("NAME, AUTH and ANNO are the tune's title, author and description; a PROP is not");
        {
            const auto read = readMtcModule(tune, readPsg);
            if (read) {
                expectEquals(read->metadata["title"], juce::String("Tune"));
                expectEquals(read->metadata["artist"], juce::String("Someone"));
                expectEquals(read->metadata["comment"], juce::String("For two chips"));
                expectEquals(read->metadata.size(), 3);
            }
        }

        beginTest("A track's own NAME fills a title the tune leaves out; the tune's comes first");
        {
            const auto track = [](const char* name, juce::MemoryBlock data) {
                return chunk("TRCK", {chunk("NAME", {text(name)}), chunk("DATA", {data})});
            };
            const auto untitled =
                chunk("MTC1", {chunk("AUTH", {text("Someone")}), track("First", psg({1})), track("Second", psg({2}))});
            const auto read = readMtcModule(untitled, readPsg);
            expect(read.has_value());
            if (read) {
                expectEquals(read->metadata["title"], juce::String("First"), "the first track's");
                expectEquals(read->metadata["artist"], juce::String("Someone"));
            }

            const auto titled = chunk("MTC1", {chunk("NAME", {text("Tune")}), track("First", psg({1}))});
            if (const auto titledRead = readMtcModule(titled, readPsg))
                expectEquals(titledRead->metadata["title"], juce::String("Tune"));
        }

        beginTest("The first track that states a note table, rows or a loop states them for the tune");
        {
            const auto readWithRows = [](const juce::MemoryBlock& bytes) {
                auto read = readPsg(bytes);
                if (read && read->chips.front().psg.frames.size() == 3) {
                    read->table = BuiltinTuningType(BuiltinTuningEnum::CustomPT_2_ASM);
                    read->rowStarts = {0, 2};
                    read->loopFrame = 1;
                }
                return read;
            };
            const auto read = readMtcModule(tune, readWithRows);
            expect(read.has_value());
            if (read) {
                expect(read->table.has_value() && *read->table == BuiltinTuningEnum::CustomPT_2_ASM);
                expect(read->rowStarts == std::vector<size_t>{0, 2});
                expectEquals(read->loopFrame, size_t{1});
            }
        }

        beginTest("Anything but a well-formed MTC1 with readable tracks is no tune");
        {
            const auto refused = [this](const juce::MemoryBlock& bytes, const juce::String& what) {
                expect(!readMtcModule(bytes, readPsg).has_value(), what);
            };
            const auto withSize = [&](size_t offset, int size) {
                auto bytes = tune;
                const auto bigEndian = juce::ByteOrder::swapIfLittleEndian(static_cast<uint32>(size));
                bytes.copyFrom(&bigEndian, static_cast<int>(offset), sizeof(bigEndian));
                return bytes;
            };
            const auto trackOf = [](std::initializer_list<juce::MemoryBlock> chunks) {
                return chunk("MTC1", {chunk("TRCK", chunks)});
            };

            refused(juce::MemoryBlock(tune.getData(), tune.getSize() - 2), "truncated");
            refused(juce::MemoryBlock(tune.getData(), 6), "cut in its header");
            refused(withSize(4, (int) tune.getSize()), "a size past the end of the file");
            refused(withSize(4, -1), "a size of 4 GB");
            refused(withSize(4, (int) tune.getSize() - 10), "a size short of the end of the file");
            juce::MemoryBlock trailing(tune);
            trailing.append(chunk("MTC1", {}).getData(), 8);
            refused(trailing, "a second chunk after the MTC1");

            juce::MemoryBlock form(tune);
            form.copyFrom("FORM", 0, 4);
            expect(!looksLikeMtc(form));
            refused(form, "not an MTC1");

            refused(chunk("MTC1", {chunk("NAME", {text("Tune")})}), "no track");
            refused(trackOf({chunk("NAME", {text("Track")})}), "a track without data");
            refused(trackOf({chunk("DATA", {text("not a tune")})}), "a track that can't be read");
            refused(chunk("MTC1", {chunk("TRCK", {chunk("DATA", {psg({1})})}), chunk("TRCK", {chunk("DATA", {})})}),
                    "a track that can't be read, after one that can");

            juce::MemoryBlock tracks;
            for (int i = 0; i < 17; ++i) {
                const auto track = chunk("TRCK", {chunk("DATA", {psg({1})})});
                tracks.append(track.getData(), track.getSize());
            }
            refused(chunk("MTC1", {tracks}), "more tracks than a tune has chips");

            // A DATA that claims more than its track holds
            juce::MemoryOutputStream overrun;
            overrun.write("DATA", 4);
            overrun.writeIntBigEndian(1000);
            overrun << psg({1});
            refused(trackOf({overrun.getMemoryBlock()}), "a chunk past the end of its track");
        }

        beginTest("A track that is another MTC is no tune, however its tracks would read");
        {
            MtcTrackReader readNested;
            readNested = [&readNested](const juce::MemoryBlock& bytes) {
                return looksLikeMtc(bytes) ? readMtcModule(bytes, readNested) : readPsg(bytes);
            };
            expect(readMtcModule(tune, readNested).has_value());
            expect(!readMtcModule(chunk("MTC1", {chunk("TRCK", {chunk("DATA", {tune})})}), readNested).has_value());
        }

        beginTest("An MTC file is a tune file, and opens on a track and an AY chip for each of its chips, as one tune");
        {
            auto& engine = *te::Engine::getEngines()[0];
            auto root =
                juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("uzx-mtc", "", false);
            root.createDirectory();

            juce::MemoryBlock module;
            juce::File(UZX_ZXTUNE_REGRESSION_DIR).getChildFile("hypergy.pt3").loadFileAsData(module);
            const auto file = root.getChildFile("pair.mtc");
            const auto pair = chunk("MTC1",
                                    {chunk("AUTH", {text("Someone")}),
                                     chunk("TRCK", {chunk("DATA", {module})}),
                                     chunk("TRCK", {chunk("DATA", {psg({1, 2})})})});
            file.replaceWithData(pair.getData(), pair.getSize());

            expect(Helpers::isTuneFile(file));
            expect(Helpers::isTuneFile(root.getChildFile("tune.mct")), "as zxart.ee names one");
            expect(Helpers::getTuneFileWildcard().contains("*.mtc;"));

            auto edit = te::Edit::createSingleTrackEdit(engine);
            const auto clips = Helpers::importPsgFiles(*edit, {file}, {}, te::getAudioTracks(*edit).getFirst());
            expectEquals(clips.size(), 2);
            if (clips.size() == 2) {
                expectEquals(clips[0]->getTrack()->getName(), juce::String("hypergy #2 1"), "the module's title");
                expectEquals(clips[1]->getTrack()->getName(), juce::String("hypergy #2 2"));
                for (auto* clip : clips)
                    expect(dynamic_cast<te::AudioTrack*>(clip->getTrack())
                               ->pluginList.findFirstPluginOfType<AYChipPlugin>()
                           != nullptr);
                expectEquals(clips[0]->getTuneClips().size(), 2, "one tune");
                expect(clips[1]->getTuning().tableChosen, "the module's table applies to both chips");
                expectEquals(clips[1]->getPsg().getFrames().size(), 2, "the PSG track's frames");
            }
            const auto metadata = ProjectMetadata::get(*edit);
            expectEquals(metadata["artist"], juce::String("Someone"), "the MTC's author before the module's");
            expectEquals(metadata["title"], juce::String("hypergy #2"), "the module's title, which the MTC leaves out");

            root.deleteRecursively();
        }
    }
};

static MtcTests mtcTests;

}  // namespace MoTool::Tests
