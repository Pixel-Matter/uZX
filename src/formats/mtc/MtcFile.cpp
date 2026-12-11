#include "MtcFile.h"

#include <cstring>
#include <string_view>
#include <vector>

namespace MoTool::uZX {

namespace {

/** A chunk's header: a 4-character tag, then the size of its data, big-endian. The data is padded to an even
    length. */
constexpr size_t headerSize = 8;

/** More tracks than a tune has chips: a crafted file of many tiny ones would make as many tracks. */
constexpr size_t maxTracks = 16;

/** Calls `onChunk(tag, data, size)` for each chunk in the range, which must be whole chunks. False if it isn't,
    or as soon as `onChunk` returns false. */
template <typename OnChunk>
bool forEachChunk(const uint8* data, size_t size, OnChunk&& onChunk) {
    while (size > 0) {
        if (size < headerSize)
            return false;
        const size_t length = juce::ByteOrder::bigEndianInt(data + 4);
        const auto padded = static_cast<uint64>(length) + (length & 1);
        if (padded > size - headerSize)
            return false;
        if (!onChunk(std::string_view(reinterpret_cast<const char*>(data), 4), data + headerSize, length))
            return false;
        const auto chunkSize = headerSize + static_cast<size_t>(padded);
        data += chunkSize;
        size -= chunkSize;
    }
    return true;
}

/** Keeps a NAME, AUTH or ANNO chunk's text as a project's metadata names it; ignores any other chunk. */
void readMetadata(std::string_view tag, const uint8* data, size_t size, juce::StringPairArray& metadata) {
    for (const auto& [chunk, key] : {std::pair{"NAME", "title"}, {"AUTH", "artist"}, {"ANNO", "comment"}})
        if (tag == chunk)
            if (const auto text = juce::String::fromUTF8(reinterpret_cast<const char*>(data), (int) size).trim();
                text.isNotEmpty())
                metadata.set(key, text);
}

struct Track
{
    juce::MemoryBlock data;
    juce::StringPairArray metadata;
};

/** A TRCK's first DATA chunk and its metadata; empty when it has no DATA. A PROP (zxtune's parameters, such as
    the name of the file the data came from) is left out: no file states one uZX would use. */
std::optional<Track> readTrackChunk(const uint8* data, size_t size) {
    Track track;
    bool hasData = false;
    const bool wellFormed = forEachChunk(data, size, [&](std::string_view tag, const uint8* chunk, size_t length) {
        if (tag == "DATA" && !hasData) {
            track.data = juce::MemoryBlock(chunk, length);
            hasData = true;
        } else {
            readMetadata(tag, chunk, length, track.metadata);
        }
        return true;
    });
    return wellFormed && hasData ? std::optional<Track>(std::move(track)) : std::nullopt;
}

struct Container
{
    std::vector<Track> tracks;
    juce::StringPairArray metadata;  // what it says of the tune
};

/** Keeps an MTC1 chunk's tracks and metadata; false when it has no track or more than maxTracks, or one of them
    has no data. */
bool readTuneChunk(const uint8* data, size_t size, Container& mtc) {
    const bool wellFormed = forEachChunk(data, size, [&mtc](std::string_view tag, const uint8* chunk, size_t length) {
        if (tag != "TRCK") {
            readMetadata(tag, chunk, length, mtc.metadata);
            return true;
        }
        auto track = readTrackChunk(chunk, length);
        if (!track || mtc.tracks.size() == maxTracks)
            return false;
        mtc.tracks.push_back(std::move(*track));
        return true;
    });
    return wellFormed && !mtc.tracks.empty();
}

/** Puts the values of keys `metadata` doesn't have yet. */
void fillEmpty(juce::StringPairArray& metadata, const juce::StringPairArray& more) {
    for (const auto& key : more.getAllKeys())
        if (!metadata.containsKey(key))
            metadata.set(key, more[key]);
}

}  // namespace

bool looksLikeMtc(const juce::MemoryBlock& bytes) {
    return bytes.getSize() >= 4 && std::memcmp(bytes.getData(), "MTC1", 4) == 0;
}

std::optional<TrackerModule> readMtcModule(const juce::MemoryBlock& bytes, const MtcTrackReader& readTrack) {
    if (!looksLikeMtc(bytes))
        return {};

    // The file is a single MTC1 chunk
    Container mtc;
    const bool wellFormed = forEachChunk(static_cast<const uint8*>(bytes.getData()),
                                         bytes.getSize(),
                                         [&mtc](std::string_view, const uint8* data, size_t size) {
                                             return mtc.tracks.empty() && readTuneChunk(data, size, mtc);
                                         });
    if (!wellFormed)
        return {};

    TrackerModule tune;
    tune.metadata = mtc.metadata;
    for (const auto& track : mtc.tracks) {
        // A track that is another MTC is refused: read as this one is, nesting goes as deep as the file is long
        auto read = looksLikeMtc(track.data) ? std::nullopt : readTrack(track.data);
        if (!read)
            return {};
        fillEmpty(tune.metadata, track.metadata);
        fillEmpty(tune.metadata, read->metadata);
        // The first track that states a table, rows or a loop states it for the tune, as files opened together do
        if (!tune.table && !tune.fit) {
            tune.table = read->table;
            tune.fit = read->fit;
        }
        if (tune.rowStarts.empty()) {
            tune.rowStarts = std::move(read->rowStarts);
            tune.patternStarts = std::move(read->patternStarts);
        }
        if (tune.loopFrame == 0)
            tune.loopFrame = read->loopFrame;
        for (auto& chip : read->chips)
            tune.chips.push_back(std::move(chip));
    }
    return tune;
}

const juce::StringArray& getMtcExtensions() {
    // zxart.ee serves one of its MTCs, "200%" by Abstract 64 et al., as .mct. The Player registers both with
    // Finder (PLAYER_DOCUMENT_TYPES in src/CMakeLists.txt).
    static const juce::StringArray extensions{"mtc", "mct"};
    return extensions;
}

}  // namespace MoTool::uZX
