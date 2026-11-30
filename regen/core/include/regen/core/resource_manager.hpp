#pragma once

#include <atomic>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <stdexcept>
#include <string>
#include <typeindex>
#include <unordered_map>
#include <utility>

namespace regen {

struct ResourceManagerStats {
    std::size_t cache_hits{0};
    std::size_t cache_misses{0};
    std::size_t cache_entries{0};
};

// Thread-safe, shared-ownership cache for engine resources.
// A resource remains alive while any caller retains its shared_ptr, even
// after the cache entry is unloaded.
class ResourceManager final {
private:
    struct ResourceBase {
        virtual ~ResourceBase() = default;
    };

    template <typename T>
    struct Resource final : ResourceBase {
        explicit Resource(std::shared_ptr<T> value) : value(std::move(value)) {}
        std::shared_ptr<T> value;
    };

    struct Entry {
        std::type_index type;
        std::shared_ptr<ResourceBase> resource;
    };

public:
    ResourceManager() = default;
    ResourceManager(const ResourceManager&) = delete;
    ResourceManager& operator=(const ResourceManager&) = delete;

    template <typename T, typename Factory>
    std::shared_ptr<T> load(std::string key, Factory&& factory) {
        validate_key(key);

        {
            std::shared_lock lock(mutex_);
            const auto found = resources_.find(key);
            if (found != resources_.end()) {
                cache_hits_.fetch_add(1, std::memory_order_relaxed);
                return cast<T>(found->second);
            }
        }
        cache_misses_.fetch_add(1, std::memory_order_relaxed);

        // Do not execute user code while holding the manager lock.
        std::shared_ptr<T> created = std::forward<Factory>(factory)();
        if (!created) {
            throw std::runtime_error("Resource factory returned an empty resource");
        }

        std::unique_lock lock(mutex_);
        const auto [it, inserted] = resources_.try_emplace(
            std::move(key),
            Entry{std::type_index(typeid(T)),
                  std::make_shared<Resource<T>>(created)});
        if (inserted) {
            return created;
        }

        // Concurrent callers may race to create the same key. The first
        // committed resource wins; every caller receives that canonical value.
        return cast<T>(it->second);
    }

    template <typename T>
    [[nodiscard]] std::shared_ptr<T> get(const std::string& key) const {
        std::shared_lock lock(mutex_);
        const auto found = resources_.find(key);
        if (found == resources_.end()) {
            cache_misses_.fetch_add(1, std::memory_order_relaxed);
            throw std::out_of_range("Resource key was not found");
        }
        cache_hits_.fetch_add(1, std::memory_order_relaxed);
        return cast<T>(found->second);
    }

    [[nodiscard]] bool contains(const std::string& key) const {
        std::shared_lock lock(mutex_);
        return resources_.contains(key);
    }

    [[nodiscard]] bool unload(const std::string& key) {
        std::unique_lock lock(mutex_);
        return resources_.erase(key) != 0;
    }

    void clear() {
        std::unique_lock lock(mutex_);
        resources_.clear();
    }

    [[nodiscard]] std::size_t size() const {
        std::shared_lock lock(mutex_);
        return resources_.size();
    }

    [[nodiscard]] ResourceManagerStats stats() const {
        std::shared_lock lock(mutex_);
        return {
            cache_hits_.load(std::memory_order_relaxed),
            cache_misses_.load(std::memory_order_relaxed),
            resources_.size()
        };
    }

    void reset_stats() noexcept {
        cache_hits_.store(0, std::memory_order_relaxed);
        cache_misses_.store(0, std::memory_order_relaxed);
    }

private:
    static void validate_key(const std::string& key) {
        if (key.empty()) {
            throw std::invalid_argument("Resource key cannot be empty");
        }
    }

    template <typename T>
    static std::shared_ptr<T> cast(const Entry& entry) {
        if (entry.type != std::type_index(typeid(T))) {
            throw std::bad_cast();
        }
        const auto typed = std::dynamic_pointer_cast<Resource<T>>(entry.resource);
        if (!typed) {
            throw std::bad_cast();
        }
        return typed->value;
    }

    mutable std::shared_mutex mutex_;
    std::unordered_map<std::string, Entry> resources_;
    mutable std::atomic<std::size_t> cache_hits_{0};
    mutable std::atomic<std::size_t> cache_misses_{0};
};

} // namespace regen
