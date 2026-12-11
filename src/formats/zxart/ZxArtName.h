#pragma once

#include <JuceHeader.h>

namespace MoTool::uZX {

/** What a file's name says of its tune, when it is named as zxart.ee names its downloads:
    `Author - Title (Year) (Party, Place)`, as in `nq - Frontiers (2016) (ZX Enhanced compo 2016, 2)`.

    Underscores are read as spaces, as older names have them (`Sauron_-_Jam_(main_theme)_(1999)`), and a
    collection's track number in front, 1 to 3 digits (`04_Igoval - ZX-SOS (1998)`), is left out. The name
    splits at its first ` - `. A last bracketed group whose final comma-separated part is a number is the
    party and the place; a group of four digits before it, from 1978 (the AY-3-8910's year) to this year,
    is the year. Other groups stay in the title, as `Jam (main theme)` does.

    The pairs are keyed as a project's metadata (ProjectMetadata): artist, title, date, party, place, and
    only those the name has. None for a name with no author, year or party: that is only a file's name. */
juce::StringPairArray readZxArtName(const juce::String& fileNameWithoutExtension);

}  // namespace MoTool::uZX
