#include "regen/core/entity_registry.hpp"

#include <limits>
#include <stdexcept>

namespace regen {

Entity EntityRegistry::create() {
    std::uint32_t index = Entity::invalid_index;

    if (!free_indices_.empty()) {
        index = free_indices_.back();
        free_indices_.pop_back();
    } else {
        if (slots_.size() >= Entity::invalid_index) {
            throw std::length_error("EntityRegistry exhausted entity indices");
        }

        index = static_cast<std::uint32_t>(slots_.size());
        slots_.push_back(Slot{});
    }

    Slot& slot = slots_[index];
    slot.alive = true;
    ++alive_count_;

    return Entity{index, slot.generation};
}

bool EntityRegistry::destroy(Entity entity) {
    if (!is_alive(entity)) {
        return false;
    }

    // Allocate the free-list entry before mutating the slot. If allocation fails,
    // the entity remains alive and the registry stays consistent.
    free_indices_.push_back(entity.index);

    Slot& slot = slots_[entity.index];
    slot.alive = false;

    // Generation zero is reserved for invalid/default handles.
    ++slot.generation;
    if (slot.generation == 0) {
        slot.generation = 1;
    }
    --alive_count_;
    return true;
}

bool EntityRegistry::is_alive(Entity entity) const noexcept {
    if (!entity.valid() || entity.index >= slots_.size()) {
        return false;
    }

    const Slot& slot = slots_[entity.index];
    return slot.alive && slot.generation == entity.generation;
}

std::size_t EntityRegistry::alive_count() const noexcept {
    return alive_count_;
}

} // namespace regen
