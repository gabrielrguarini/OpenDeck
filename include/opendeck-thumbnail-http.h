#pragma once

#include <cstdint>

namespace opendeck {

inline constexpr wchar_t thumbnailUpdatePath[] =
    L"/api/v1/composition/clips/selected/thumbnail/update";

bool refreshSelectedClipThumbnail(std::uint16_t port = 8080) noexcept;

}
