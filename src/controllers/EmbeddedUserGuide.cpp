// The user guide the app carries: the zip CMake's UZX_USER_GUIDE names, embedded by uZXUserGuide in
// src/CMakeLists.txt. Built into each app by itself, as only the Player and the tests have it.
#include "../util/UserGuide.h"

#if UZX_HAS_USER_GUIDE
#    include <UserGuideBinaryData.h>
#endif

std::span<const char> MoTool::UserGuide::getArchive() {
#if UZX_HAS_USER_GUIDE
    int size = 0;
    const auto* data = UserGuideBinaryData::getNamedResource(UserGuideBinaryData::namedResourceList[0], size);
    return {data, static_cast<size_t>(size)};
#else
    return {};
#endif
}
