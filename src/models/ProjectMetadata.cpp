#include "ProjectMetadata.h"

namespace MoTool::ProjectMetadata {

namespace {

juce::ValueTree tree(const tracktion::Edit& edit) {
    return edit.state.getChildWithName(tracktion::IDs::ID3VORBISMETADATA);
}

juce::ValueTree createdTree(tracktion::Edit& edit) {
    return edit.state.getOrCreateChildWithName(tracktion::IDs::ID3VORBISMETADATA, &edit.getUndoManager());
}

}  // namespace

juce::String labelFor(const juce::String& key) {
    for (const auto& field : fields)
        if (key == field.key)
            return field.label;
    return key;
}

juce::StringPairArray get(const tracktion::Edit& edit) {
    juce::StringPairArray pairs;
    const auto meta = tree(edit);
    for (int i = 0; i < meta.getNumProperties(); ++i) {
        const auto name = meta.getPropertyName(i);
        if (const auto value = meta[name].toString(); value.isNotEmpty())
            pairs.set(name.toString(), value);
    }
    return pairs;
}

void set(tracktion::Edit& edit, const juce::StringPairArray& pairs) {
    juce::StringPairArray kept;
    for (int i = 0; i < pairs.size(); ++i)
        if (pairs.getAllValues()[i].isNotEmpty())
            kept.set(pairs.getAllKeys()[i], pairs.getAllValues()[i]);
    if (kept == get(edit))
        return;

    auto& um = edit.getUndoManager();
    um.beginNewTransaction("Project Info");
    auto meta = createdTree(edit);
    meta.removeAllProperties(&um);
    for (int i = 0; i < kept.size(); ++i)
        meta.setProperty(kept.getAllKeys()[i], kept.getAllValues()[i], &um);
}

void fillEmpty(tracktion::Edit& edit, const juce::StringPairArray& pairs) {
    for (int i = 0; i < pairs.size(); ++i) {
        const auto& key = pairs.getAllKeys()[i];
        const auto& value = pairs.getAllValues()[i];
        if (value.isNotEmpty() && tree(edit)[key].toString().isEmpty())
            createdTree(edit).setProperty(key, value, &edit.getUndoManager());
    }
}

void fillEmpty(juce::StringPairArray& into, const juce::StringPairArray& pairs) {
    for (int i = 0; i < pairs.size(); ++i) {
        const auto& key = pairs.getAllKeys()[i];
        const auto& value = pairs.getAllValues()[i];
        if (value.isNotEmpty() && into[key].isEmpty())
            into.set(key, value);
    }
}

juce::String toKey(const juce::String& text) {
    juce::String key;
    for (auto c : text.toLowerCase()) {
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
            key << juce::String::charToString(c);
        else if (!key.endsWithChar('_'))
            key << "_";
    }
    key = key.trimCharactersAtStart("_").trimCharactersAtEnd("_");
    return key.isNotEmpty() && juce::CharacterFunctions::isDigit(key[0]) ? "_" + key : key;
}

juce::Result parseLines(const juce::String& text, juce::StringPairArray& into) {
    const auto lines = juce::StringArray::fromLines(text);
    for (int i = 0; i < lines.size(); ++i) {
        const auto line = lines[i].trim();
        if (line.isEmpty())
            continue;
        const auto key = toKey(line.upToFirstOccurrenceOf("=", false, false));
        if (!line.containsChar('=') || key.isEmpty())
            return juce::Result::fail("Line " + juce::String(i + 1) + " is not key=value: " + line);
        into.set(key, line.fromFirstOccurrenceOf("=", false, false).trim());
    }
    return juce::Result::ok();
}

juce::String toLines(const juce::StringPairArray& pairs) {
    juce::StringArray lines;
    for (int i = 0; i < pairs.size(); ++i)
        lines.add(pairs.getAllKeys()[i] + "=" + pairs.getAllValues()[i].replaceCharacters("\r\n", "  "));
    return lines.joinIntoString("\n");
}

}  // namespace MoTool::ProjectMetadata
