#pragma once

#include <array>
#include <cstddef>
#include <variant>

#include "LinearAdsr.h"

namespace MoTool::uZX {

/** An LFO: a sine that starts at zero once the note is `delay` old. */
struct Lfo
{
    float rate = 0.0f;   ///< Hz
    float delay = 0.0f;  ///< seconds
};

/** The field of a voice a patch line drives, each with its unit and its rule for combining lines. */
enum class PatchTarget
{
    Pitch,  ///< semitones, added to the played pitch
    Level,  ///< each line leaves a share of the level: all of it at the modifier's top, `1 - amount` at its bottom
};

/** One line of a patch: a modifier, times an amount, on one field of a voice. */
struct PatchLine
{
    PatchTarget target = PatchTarget::Pitch;
    std::variant<Adsr, Lfo> modifier{};
    float amount = 1.0f;  ///< in the target's unit: semitones for Pitch, the share a line can take for Level
};

//==============================================================================
/**
    What an instrument or a chip effect does to a voice, as a list of lines: plain data of a fixed size,
    copied to swap it. PatchPlayer plays it. See docs/design/chip-patch.md.
*/
struct ChipPatch
{
    static constexpr std::size_t maxLines = 8;

    /** A full patch drops the line. */
    void add(const PatchLine& line) noexcept {
        if (numLines < maxLines)
            lines[numLines++] = line;
    }

    std::array<PatchLine, maxLines> lines{};
    std::size_t numLines = 0;
};

}  // namespace MoTool::uZX
