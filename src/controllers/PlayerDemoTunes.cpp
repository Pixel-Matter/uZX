// The Player's demo tunes, embedded by uZXDemoTunes in src/CMakeLists.txt. Built into the Player and the
// tests only: the tunes' authors allowed the Player to ship them. The other apps have none, in NoDemoTunes.cpp.
#include "../util/DemoTunes.h"

#include <DemoTunesBinaryData.h>

namespace MoTool {

Array<DemoTunes::Tune> DemoTunes::getAll() {
    Array<Tune> tunes;
    for (int i = 0; i < DemoTunesBinaryData::namedResourceListSize; ++i) {
        int size = 0;
        const auto* data = DemoTunesBinaryData::getNamedResource(DemoTunesBinaryData::namedResourceList[i], size);
        tunes.add({String::fromUTF8(DemoTunesBinaryData::originalFilenames[i]), data, size});
    }
    return tunes;
}

}  // namespace MoTool
