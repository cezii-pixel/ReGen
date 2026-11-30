#pragma once

#include <string_view>

namespace regen {

struct Version final {
    unsigned major;
    unsigned minor;
    unsigned patch;
};

[[nodiscard]] constexpr Version version() noexcept {
    return {0, 1, 0};
}

[[nodiscard]] std::string_view version_string() noexcept;

} // namespace regen
