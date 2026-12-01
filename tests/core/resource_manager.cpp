#include "regen/core/resource_manager.hpp"

#include <atomic>
#include <memory>
#include <stdexcept>
#include <thread>
#include <vector>

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (false)

struct Texture {
    explicit Texture(int value) : id(value) {}
    int id;
};

struct AudioClip {
    int frames{128};
};

int main() {
    regen::ResourceManager resources;
    std::atomic<int> factory_calls{0};

    auto texture = resources.load<Texture>("textures/terrain", [&] {
        ++factory_calls;
        return std::make_shared<Texture>(42);
    });
    CHECK(texture && texture->id == 42);
    CHECK(resources.contains("textures/terrain"));
    CHECK(resources.size() == 1);

    auto cached = resources.load<Texture>("textures/terrain", [&] {
        ++factory_calls;
        return std::make_shared<Texture>(99);
    });
    CHECK(cached == texture);
    CHECK(factory_calls.load() == 1);
    const auto snapshot = resources.stats();
    CHECK(snapshot.cache_hits == 1);
    CHECK(snapshot.cache_misses == 1);
    CHECK(snapshot.cache_entries == 1);

    bool type_mismatch = false;
    try {
        (void)resources.get<AudioClip>("textures/terrain");
    } catch (const std::bad_cast&) {
        type_mismatch = true;
    }
    CHECK(type_mismatch);

    auto clip = resources.load<AudioClip>("audio/ambience", [] {
        return std::make_shared<AudioClip>();
    });
    CHECK(clip->frames == 128);
    CHECK(resources.size() == 2);

    // Outstanding handles keep resources alive after cache eviction.
    CHECK(resources.unload("textures/terrain"));
    CHECK(!resources.contains("textures/terrain"));
    CHECK(texture->id == 42);
    CHECK(!resources.unload("textures/terrain"));

    bool missing = false;
    try {
        (void)resources.get<Texture>("missing");
    } catch (const std::out_of_range&) {
        missing = true;
    }
    CHECK(missing);

    bool empty_key = false;
    try {
        (void)resources.load<Texture>("", [] {
            return std::make_shared<Texture>(1);
        });
    } catch (const std::invalid_argument&) {
        empty_key = true;
    }
    CHECK(empty_key);

    bool null_factory = false;
    try {
        (void)resources.load<Texture>("null", [] {
            return std::shared_ptr<Texture>{};
        });
    } catch (const std::runtime_error&) {
        null_factory = true;
    }
    CHECK(null_factory);

    // Concurrent access to one key must converge on one cached instance.
    // Estimated CPU/GPU cache budgets are enforced atomically at insertion.
    regen::ResourceManager budgeted(1024, 512);
    auto budget_texture = budgeted.load<Texture>("budgeted/terrain", [] {
        return std::make_shared<Texture>(12);
    }, {700, 400});
    CHECK(budget_texture && budget_texture->id == 12);
    auto budget_stats = budgeted.stats();
    CHECK(budget_stats.cached_cpu_bytes == 700);
    CHECK(budget_stats.cached_gpu_bytes == 400);
    CHECK(budget_stats.peak_cached_cpu_bytes == 700);
    CHECK(budget_stats.peak_cached_gpu_bytes == 400);
    auto references = budgeted.external_references();
    CHECK(references.size() == 1);
    CHECK(references.front().key == "budgeted/terrain");
    CHECK(references.front().external_owners == 1);
    CHECK(references.front().estimated_cpu_bytes == 700);
    CHECK(references.front().estimated_gpu_bytes == 400);

    bool budget_rejected = false;
    try {
        (void)budgeted.load<AudioClip>("budgeted/overflow", [] {
            return std::make_shared<AudioClip>();
        }, {400, 0});
    } catch (const std::length_error&) {
        budget_rejected = true;
    }
    CHECK(budget_rejected);
    CHECK(budgeted.size() == 1);
    CHECK(budgeted.stats().budget_rejections == 1);

    CHECK(budgeted.unload("budgeted/terrain"));
    CHECK(budgeted.stats().cached_cpu_bytes == 0);
    CHECK(budgeted.stats().cached_gpu_bytes == 0);
    CHECK(budget_texture->id == 12); // External handle survives cache eviction.
    auto budget_clip = budgeted.load<AudioClip>("budgeted/audio", [] {
        return std::make_shared<AudioClip>();
    }, {1024, 512});
    CHECK(budget_clip->frames == 128);
    CHECK(budgeted.stats().cached_cpu_bytes == 1024);
    CHECK(budgeted.stats().cached_gpu_bytes == 512);
    budgeted.clear();
    CHECK(budgeted.stats().cached_cpu_bytes == 0);
    CHECK(budgeted.stats().cached_gpu_bytes == 0);
    CHECK(budget_clip->frames == 128);

    regen::ResourceManager concurrent;
    std::vector<std::shared_ptr<Texture>> results(16);
    std::vector<std::thread> threads;
    for (std::size_t i = 0; i < results.size(); ++i) {
        threads.emplace_back([&, i] {
            results[i] = concurrent.load<Texture>("shared", [] {
                return std::make_shared<Texture>(7);
            });
        });
    }
    for (auto& thread : threads) {
        thread.join();
    }
    for (const auto& result : results) {
        CHECK(result == results.front());
    }
    CHECK(concurrent.size() == 1);

    resources.clear();
    CHECK(resources.size() == 0);
    CHECK(resources.stats().cache_entries == 0);
    resources.reset_stats();
    CHECK(resources.stats().cache_hits == 0);
    CHECK(resources.stats().cache_misses == 0);
    CHECK(clip->frames == 128);
    return 0;
}
