#pragma once

#include <JuceHeader.h>

namespace MoTool::ProjectMetadata {

/** What a project says of itself, as key=value pairs: its title, author, year and the like, and any
    others the user adds. Keys are lowercase ASCII identifiers, as a TAYM's INFO keys are.

    They live in Tracktion's ID3VORBISMETADATA tree on the edit's root, one attribute each. Tracktion's
    own keys there (title, artist, date, comment, album, genre) are the ones its audio renders tag files
    with, so the project uses them too: the author is `artist`, the year `date`, the description `comment`. */

/** A key the Project Info dialog has a field for, and the field's label. */
struct Field
{
    const char* key;
    const char* label;
};

/** In the dialog's order. The party, compo and place are a demoscene release's, as zxart.ee lists them. */
inline constexpr Field fields[]{
    {"title", "Title"},
    {"artist", "Author"},
    {"date", "Year"},
    {"party", "Party"},
    {"compo", "Compo"},
    {"place", "Place"},
    {"album", "Album"},
    {"genre", "Genre"},
    {"tracker", "Tracker"},
    {"platform", "Platform"},
    {"comment", "Description"},
};

/** The label of a key's field, or the key itself if it has none. */
juce::String labelFor(const juce::String& key);

/** The pairs stored with a value, in their order. Unlike Edit::getEditMetadata, makes up no year. */
juce::StringPairArray get(const tracktion::Edit&);

/** Replaces them all as one undoable step, leaving out empty values. Nothing happens if they are the same. */
void set(tracktion::Edit&, const juce::StringPairArray&);

/** Sets each of `pairs` the project has no value for, as part of the current undo step: an opened
    tune's title, author and the like, which the user's own never give way to. */
void fillEmpty(tracktion::Edit&, const juce::StringPairArray&);
/** Sets each of `pairs` that `into` has no value for, as the Edit's fillEmpty does: what the first to state a
    key says stands. Empty values are left out. */
void fillEmpty(juce::StringPairArray& into, const juce::StringPairArray& pairs);

/** `text` lowercased, with each run of characters other than a-z, 0-9 and _ made one _, and none at
    either end; with a _ in front if it starts with a digit. Empty if nothing is left. */
juce::String toKey(const juce::String& text);

/** Adds the pairs of `key=value` lines, the key made one with toKey; blank lines are skipped. Fails on
    the first line that has no `=` or no key, naming it. */
juce::Result parseLines(const juce::String& text, juce::StringPairArray& into);

/** The pairs as `key=value` lines, what parseLines reads back. */
juce::String toLines(const juce::StringPairArray&);

}  // namespace MoTool::ProjectMetadata
