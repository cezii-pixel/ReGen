#pragma once

#include "regen/core/component_pool.hpp"
#include "regen/core/entity_registry.hpp"

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <typeindex>
#include <type_traits>
#include <unordered_map>
#include <utility>

namespace regen {

// Owns entity lifetime and every component pool. Destroying an entity removes
// all of its components before its generation is advanced by EntityRegistry.
class World final {
private:
    struct StorageBase {
        virtual ~StorageBase() = default;
        virtual bool remove(Entity entity) = 0;
        [[nodiscard]] virtual std::size_t size() const noexcept = 0;
    };

    template <typename T>
    struct Storage final : StorageBase {
        ComponentPool<T> pool;

        bool remove(Entity entity) override {
            return pool.remove(entity);
        }

        [[nodiscard]] std::size_t size() const noexcept override {
            return pool.size();
        }
    };

public:
    [[nodiscard]] Entity create() {
        return entities_.create();
    }

    [[nodiscard]] bool alive(Entity entity) const noexcept {
        return entities_.is_alive(entity);
    }

    [[nodiscard]] std::size_t entity_count() const noexcept {
        return entities_.alive_count();
    }

    [[nodiscard]] bool destroy(Entity entity) {
        if (!entities_.is_alive(entity)) {
            return false;
        }

        for (auto& [type, storage] : component_storages_) {
            (void)type;
            storage->remove(entity);
        }

        return entities_.destroy(entity);
    }

    template <typename T, typename... Args>
    T& emplace(Entity entity, Args&&... args) {
        ensure_alive(entity);
        return storage<T>().pool.emplace(entity, std::forward<Args>(args)...);
    }

    template <typename T>
    [[nodiscard]] bool has(Entity entity) const noexcept {
        if (!entities_.is_alive(entity)) {
            return false;
        }

        const auto it = component_storages_.find(std::type_index(typeid(T)));
        if (it == component_storages_.end()) {
            return false;
        }

        const auto* typed = static_cast<const Storage<T>*>(it->second.get());
        return typed->pool.has(entity);
    }

    template <typename T>
    T& get(Entity entity) {
        ensure_alive(entity);
        return storage<T>().pool.get(entity);
    }

    template <typename T>
    const T& get(Entity entity) const {
        ensure_alive(entity);
        return storage<T>().pool.get(entity);
    }

    template <typename T>
    [[nodiscard]] bool remove(Entity entity) {
        if (!entities_.is_alive(entity)) {
            return false;
        }

        const auto it = component_storages_.find(std::type_index(typeid(T)));
        if (it == component_storages_.end()) {
            return false;
        }

        auto* typed = static_cast<Storage<T>*>(it->second.get());
        return typed->pool.remove(entity);
    }

    template <typename T>
    [[nodiscard]] std::size_t component_count() const noexcept {
        const auto it = component_storages_.find(std::type_index(typeid(T)));
        if (it == component_storages_.end()) {
            return 0;
        }

        const auto* typed = static_cast<const Storage<T>*>(it->second.get());
        return typed->pool.size();
    }

private:
    void ensure_alive(Entity entity) const {
        if (!entities_.is_alive(entity)) {
            throw std::invalid_argument("Entity is invalid or no longer alive");
        }
    }

    template <typename T>
    Storage<T>& storage() {
        const std::type_index key(typeid(T));
        const auto found = component_storages_.find(key);
        if (found != component_storages_.end()) {
            return *static_cast<Storage<T>*>(found->second.get());
        }

        auto created = std::make_unique<Storage<T>>();
        auto* result = created.get();
        component_storages_.emplace(key, std::move(created));
        return *result;
    }

    EntityRegistry entities_;
    std::unordered_map<std::type_index, std::unique_ptr<StorageBase>> component_storages_;
};

} // namespace regen
