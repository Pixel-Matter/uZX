#pragma once

#include <JuceHeader.h>

#include <span>

namespace MoTool::UserGuide {

/** The offline copy of the Player's user guide, the zip that `make_user_guide_site.py --offline` makes; empty in
    an app built without one (CMake's UZX_USER_GUIDE). Defined per target, in controllers/EmbeddedUserGuide.cpp. */
std::span<const char> getArchive();

/** Unpacks the zip into `folder`, unless that is what was unpacked there last, and returns the page to open; an
    empty File when it can't be read or written. */
File unpack(std::span<const char> archive, const File& folder);

/** Opens the guide in the browser: the app's own copy, which describes this version and needs no connection, or
    the one on the web when there is none. */
void open(tracktion::PropertyStorage& storage);

}  // namespace MoTool::UserGuide
