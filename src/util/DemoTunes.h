#pragma once

#include <JuceHeader.h>

namespace MoTool::DemoTunes {

/** A tune the app comes with, embedded from `resources/demos`, where `CREDITS.md` names its authors. */
struct Tune
{
    String fileName;  // as zxart.ee names its downloads: `Author - Title (Year) (Party, Place).psg`
    const char* data = nullptr;
    int size = 0;
};

/** The tunes this app comes with, in the order src/CMakeLists.txt lists them: the Player's, as their authors
    allowed; none in the other apps. Defined per target, as src/CMakeLists.txt picks: in PlayerDemoTunes.cpp
    for the Player and the tests, as empty in NoDemoTunes.cpp for the others. */
Array<Tune> getAll();

/** The folder next to the app's settings where the tunes are written to be opened. */
File getFolder(tracktion::PropertyStorage& storage);

/** The tune as a file in `folder`, written only when it is missing or differs: a file that stays keeps
    its time, and with it the Player's working copy of the tune and the changes made there (see
    EditFileOps::isTuneEditCurrent). An empty File when it can't be written. */
File writeFile(const Tune& tune, const File& folder);

}  // namespace MoTool::DemoTunes
