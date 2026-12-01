#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <limits>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <stdexcept>
#include <string>
#include <typeindex>
#include <unordered_map>
#include <utility>
#include <vector>

namespace regen {

struct ResourceMemoryEstimate {
    std::size_t cpu_bytes{0};
    std::size_t gpu_bytes{0};
};

struct ResourceManagerStats {
    std::size_t cache_hits{0};
    std::size_t cache_misses{0};
    std::size_t cache_entries{0};
    std::size_t cached_cpu_bytes{0};
    std::size_t cached_gpu_bytes{0};
    std::size_t peak_cached_cpu_bytes{0};
    std::size_t peak_cached_gpu_bytes{0};
    std::size_t budget_rejections{0};
};

struct ResourceReferenceDiagnostic {
    std::string key;
    std::size_t external_owners{0};
    std::size_t estimated_cpu_bytes{0};
    std::size_t estimated_gpu_bytes{0};
};

// Thread-safe typed cache with shared ownership and optional estimated-memory
// budgets. CPU/GPU sizes are caller-supplied estimates, not hardware telemetry.
// A returned shared_ptr remains valid after its cache entry is unloaded.
class ResourceManager final {
private:
    struct ResourceBase {
        virtual ~ResourceBase() = default;
        [[nodiscard]] virtual std::size_t external_owner_count() const noexcept = 0;
    };

    template <typename T>
    struct Resource final : ResourceBase {
        explicit Resource(std::shared_ptr<T> value) : value(std::move(value)) {}

        [[nodiscard]] std::size_t external_owner_count() const noexcept override {
            const auto owners = value.use_count();
            return owners > 0 ? static_cast<std::size_t>(owners - 1) : 0;
        }

        std::shared_ptr<T> value;
    };

    struct Entry {
        std::type_index type;
        std::shared_ptr<ResourceBase> resource;
        ResourceMemoryEstimate memory;
    };

public:
    // A zero budget means unlimited. Budgets apply to cached estimates only.
    explicit ResourceManager(
        std::size_t cpu_budget_bytes_bytes = 0,
        std::size_t gpu_budget_bytes_bytes = 0) noexcept
        : cpu_budget_bytes_bytes_(cpu_budget_bytes_bytes), gpu_budget_bytes_bytes_(gpu_budget_bytes_bytes) {}

    ResourceManager(const ResourceManager&) = delete;
    ResourceManager& operator=(const ResourceManager&) = delete;

    template <typename T, typename Factory>
    std::shared_ptr<T> load(
        std::string key,
        Factory&& factory,
        ResourceMemoryEstimate memory = {}) {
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
        const auto found = resources_.find(key);
        if (found != resources_.end()) {
            // Concurrent callers may race to create the same key. The first
            // committed resource wins; every caller receives that canonical value.
            cache_hits_.fetch_add(1, std::memory_order_relaxed);
            return cast<T>(found->second);
        }

        if (exceeds_budget(cached_cpu_bytes_, memory.cpu_bytes, cpu_budget_bytes_) ||
            exceeds_budget(cached_gpu_bytes_, memory.gpu_bytes, gpu_budget_bytes_)) {
            budget_rejections_.fetch_add(1, std::memory_order_relaxed);
            throw std::length_error("Resource memory budget exceeded for key: " + key);
        }

        Entry entry{
            std::type_index(typeid(T)),
            std::make_shared<Resource<T>>(created),
            memory
        };
        resources_.emplace(std::move(key), std::move(entry));
        cached_cpu_bytes_ += memory.cpu_bytes;
        cached_gpu_bytes_ += memory.gpu_bytes;
        peak_cached_cpu_bytes_ = std::max(peak_cached_cpu_bytes_, cached_cpu_bytes_);
        peak_cached_gpu_bytes_ = std::max(peak_cached_gpu_bytes_, cached_gpu_bytes_);
        return created;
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
        const auto found = resources_.find(key);
        if (found == resources_.end()) {
            return false;
        }
        cached_cpu_bytes_ -= found->second.memory.cpu_bytes;
        cached_gpu_bytes_ -= found->second.memory.gpu_bytes;
        resources_.erase(found);
        return true;
    }

    void clear() {
        std::unique_lock lock(mutex_);
        resources_.clear();
        cached_cpu_bytes_ = 0;
        cached_gpu_bytes_ = 0;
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
            resources_.size(),
            cached_cpu_bytes_,
            cached_gpu_bytes_,
            peak_cached_cpu_bytes_,
            peak_cached_gpu_bytes_,
            budget_rejections_.load(std::memory_order_relaxed)
        };
    }

    // Reports cached resources that still have external shared_ptr owners.
    // These are diagnostics, not proof of leaks: callers may own them legitimately.
    [[nodiscard]] std::vector<ResourceReferenceDiagnostic> external_references() const {
        std::shared_lock lock(mutex_);
        std::vector<ResourceReferenceDiagnostic> diagnostics;
        diagnostics.reserve(resources_.size());
        for (const auto& [key, entry] : resources_) {
            const auto owners = entry.resource->external_owner_count();
            if (owners > 0) {
                diagnostics.push_back({
                    key,
                    owners,
                    entry.memory.cpu_bytes,
                    entry.memory.gpu_bytes
                });
            }
        }
        return diagnostics;
    }

    void reset_stats() noexcept {
        cache_hits_.store(0, std::memory_order_relaxed);
        cache_misses_.store(0, std::memory_order_relaxed);
        budget_rejections_.store(0, std::memory_order_relaxed);
    }

private:
    static bool exceeds_budget(
        std::size_t current,
        std::size_t additional,
        std::size_t budget) noexcept {
        if (additional > std::numeric_limits<std::size_t>::max() - current) {
            return true;
        }
        return budget != 0 && (additional > budget || current > budget - additional);
    }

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
    const std::size_t cpu_budget_bytes_bytes_{0};
    const std::size_t gpu_budget_bytes_bytes_{0};
    std::size_t cached_cpu_bytes_{0};
    std::size_t cached_gpu_bytes_{0};
    std::size_t peak_cached_cpu_bytes_{0};
    std::size_t peak_cached_gpu_bytes_{0};
    mutable std::atomic<std::size_t> cache_hits_{0};
    mutable std::atomic<std::size_t> cache_misses_{0};
    mutable std::atomic<std::size_t> budget_rejections_{0};
};

} // namespace regen
