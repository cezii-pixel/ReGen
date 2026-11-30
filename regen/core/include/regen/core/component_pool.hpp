#pragma once

#include "regen/core/entity.hpp"

#include <cstddef>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <type_traits>
#include <vector>

namespace regen {

// Dense component storage keyed by entity index and validated by generation.
// Components are stored contiguously; removal uses swap-and-pop.
template <typename T>
class ComponentPool final {
    static_assert(std::is_nothrow_move_assignable_v<T>,
                  "Component types must be nothrow move-assignable for swap-and-pop removal");

public:
    template <typename... Args>
    T& emplace(Entity entity, Args&&... args) {
        if (!entity.valid()) {
            throw std::invalid_argument("Cannot attach a component to an invalid entity");
        }
        if (has(entity)) {
            throw std::logic_error("Entity already owns this component type");
        }
        if (sparse_.contains(entity.index)) {
            throw std::logic_error("Stale component must be removed before entity index reuse");
        }

        const std::size_t dense_index = components_.size();
        entities_.push_back(entity);
        try {
            components_.emplace_back(std::forward<Args>(args)...);
        } catch (...) {
            entities_.pop_back();
            throw;
        }

        try {
            const auto [it, inserted] = sparse_.emplace(entity.index, dense_index);
            (void)it;
            if (!inserted) {
                throw std::logic_error("Component sparse index collision");
            }
        } catch (...) {
            components_.pop_back();
            entities_.pop_back();
            throw;
        }

        return components_.back();
    }

    [[nodiscard]] bool has(Entity entity) const noexcept {
        const auto it = sparse_.find(entity.index);
        return entity.valid() && it != sparse_.end() &&
               entities_[it->second] == entity;
    }

    T& get(Entity entity) {
        const auto it = sparse_.find(entity.index);
        if (!entity.valid() || it == sparse_.end() ||
            entities_[it->second] != entity) {
            throw std::out_of_range("Entity does not own this component");
        }
        return components_[it->second];
    }

    const T& get(Entity entity) const {
        const auto it = sparse_.find(entity.index);
        if (!entity.valid() || it == sparse_.end() ||
            entities_[it->second] != entity) {
            throw std::out_of_range("Entity does not own this component");
        }
        return components_[it->second];
    }

    [[nodiscard]] bool remove(Entity entity) {
        const auto it = sparse_.find(entity.index);
        if (!entity.valid() || it == sparse_.end() ||
            entities_[it->second] != entity) {
            return false;
        }

        const std::size_t removed_index = it->second;
        const std::size_t last_index = components_.size() - 1;

        if (removed_index != last_index) {
            components_[removed_index] = std::move(components_[last_index]);
            entities_[removed_index] = entities_[last_index];
            const auto moved = sparse_.find(entities_[removed_index].index);
            moved->second = removed_index;
        }

        components_.pop_back();
        entities_.pop_back();
        sparse_.erase(it);
        return true;
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return components_.size();
    }

private:
    std::unordered_map<std::uint32_t, std::size_t> sparse_;
    std::vector<Entity> entities_;
    std::vector<T> components_;
};

} // namespace regen
