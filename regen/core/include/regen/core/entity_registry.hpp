#pragma once

#include "regen/core/entity.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace regen {

class EntityRegistry final {
public:
    [[nodiscard]] Entity create();

    // Returns false when the handle is invalid, stale, or already destroyed.
    [[nodiscard]] bool destroy(Entity entity) noexcept;

    [[nodiscard]] bool is_alive(Entity entity) const noexcept;
    [[nodiscard]] std::size_t alive_count() const noexcept;

private:
    struct Slot final {
        std::uint32_t generation{1};
        bool alive{false};
    };

    std::vector<Slot> slots_;
    std::vector<std::uint32_t> free_indices_;
    std::size_t alive_count_{0};
};

} // namespace regen
