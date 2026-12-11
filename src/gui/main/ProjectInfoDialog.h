#pragma once

#include <JuceHeader.h>

namespace MoTool {

/** File > Project Info: the project's title, author and the like (ProjectMetadata), a field each, and
    any other key=value pairs as lines of text. OK saves them as one undoable step. */
void showProjectInfoDialog(tracktion::Edit&);

}  // namespace MoTool
