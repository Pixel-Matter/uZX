#include "ZxArtName.h"

#include <optional>
#include <utility>

namespace MoTool::uZX {

namespace {

constexpr int firstYear = 1978;  // the AY-3-8910's

bool isNumber(const juce::String& s) {
    return s.isNotEmpty() && s.containsOnly("0123456789");
}

/** The text inside the bracketed group `s` ends with, and `s` before it; nothing if `s` ends otherwise. */
std::optional<std::pair<juce::String, juce::String>> lastGroup(const juce::String& s) {
    if (!s.endsWithChar(')'))
        return {};
    int depth = 0;
    for (int i = s.length() - 1; i >= 0; --i) {
        if (s[i] == ')')
            ++depth;
        else if (s[i] == '(' && --depth == 0)
            return std::pair{s.substring(i + 1, s.length() - 1).trim(), s.substring(0, i).trimEnd()};
    }
    return {};
}

}  // namespace

juce::StringPairArray readZxArtName(const juce::String& fileNameWithoutExtension) {
    auto rest = fileNameWithoutExtension.replaceCharacter('_', ' ').trim();

    const auto trackNumber = rest.initialSectionContainingOnly("0123456789");
    if (trackNumber.length() >= 1 && trackNumber.length() <= 3
        && (rest[trackNumber.length()] == ' ' || rest[trackNumber.length()] == '.'))
        rest = rest.substring(trackNumber.length()).trimCharactersAtStart(" .-");

    juce::String party, place, year;
    if (const auto group = lastGroup(rest)) {
        const auto& [text, before] = *group;
        const auto last = text.fromLastOccurrenceOf(",", false, false).trim();
        if (text.containsChar(',') && isNumber(last)) {
            party = text.upToLastOccurrenceOf(",", false, false).trim();
            place = juce::String(last.getIntValue());
            rest = before;
        }
    }
    if (const auto group = lastGroup(rest)) {
        const auto& [text, before] = *group;
        const int value = text.getIntValue();
        if (text.length() == 4 && isNumber(text) && value >= firstYear
            && value <= juce::Time::getCurrentTime().getYear()) {
            year = text;
            rest = before;
        }
    }

    const auto dash = rest.indexOf(" - ");
    const auto artist = dash >= 0 ? rest.substring(0, dash).trim() : juce::String();
    const auto title = (dash >= 0 ? rest.substring(dash + 3) : rest).trim();
    if (artist.isEmpty() && year.isEmpty() && party.isEmpty())
        return {};

    juce::StringPairArray pairs;
    for (const auto& [key, value] :
         {std::pair{"artist", artist}, {"title", title}, {"date", year}, {"party", party}, {"place", place}})
        if (value.isNotEmpty())
            pairs.set(key, value);
    return pairs;
}

}  // namespace MoTool::uZX
