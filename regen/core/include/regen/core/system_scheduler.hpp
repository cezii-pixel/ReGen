#pragma once

#include "regen/core/world.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace regen {

enum class SystemPhase : std::uint8_t {
    PreUpdate,
    FixedUpdate,
    Update,
    PostUpdate,
    RenderPrepare
};

struct SystemContext {
    World& world;
    double delta_seconds{0.0};
    SystemPhase phase{SystemPhase::Update};
};

// Deterministic main-thread ECS system scheduler. Dependencies are resolved
// within a phase; lower numeric priority runs first among ready systems.
class SystemScheduler final {
public:
    using Callback = std::function<void(SystemContext&)>;

    void add(
        std::string name,
        SystemPhase phase,
        Callback callback,
        int priority = 0,
        std::vector<std::string> dependencies = {}) {
        ensure_not_running();
        if (name.empty()) {
            throw std::invalid_argument("System name cannot be empty");
        }
        if (!callback) {
            throw std::invalid_argument("System callback cannot be empty");
        }
        if (find_system(name) != systems_.end()) {
            throw std::logic_error("System name is already registered: " + name);
        }

        std::unordered_map<std::string, bool> seen_dependencies;
        for (const auto& dependency : dependencies) {
            if (dependency.empty() || dependency == name) {
                throw std::invalid_argument("System dependency is empty or self-referential");
            }
            if (!seen_dependencies.emplace(dependency, true).second) {
                throw std::invalid_argument("System dependency is listed more than once");
            }
        }

        systems_.push_back({
            std::move(name),
            phase,
            priority,
            next_registration_order_++,
            std::move(dependencies),
            std::move(callback)
        });
    }

    [[nodiscard]] bool remove(const std::string& name) {
        ensure_not_running();
        const auto found = find_system(name);
        if (found == systems_.end()) {
            return false;
        }
        for (const auto& system : systems_) {
            if (std::find(system.dependencies.begin(), system.dependencies.end(), name) != system.dependencies.end()) {
                throw std::logic_error("Cannot remove a system while another system depends on it");
            }
        }
        systems_.erase(found);
        return true;
    }

    void clear() {
        ensure_not_running();
        systems_.clear();
    }

    [[nodiscard]] std::size_t system_count() const noexcept {
        return systems_.size();
    }

    [[nodiscard]] std::size_t system_count(SystemPhase phase) const noexcept {
        return static_cast<std::size_t>(std::count_if(
            systems_.begin(),
            systems_.end(),
            [phase](const System& system) { return system.phase == phase; }));
    }

    void run_phase(World& world, SystemPhase phase, double delta_seconds) {
        validate_delta(delta_seconds);
        ensure_not_running();
        const auto order = resolve_order(phase);
        SystemContext context{world, delta_seconds, phase};
        RunningGuard guard(running_);
        for (const auto index : order) {
            systems_[index].callback(context);
        }
    }

    void run_all(World& world, double delta_seconds) {
        validate_delta(delta_seconds);
        ensure_not_running();
        constexpr std::array phases{
            SystemPhase::PreUpdate,
            SystemPhase::FixedUpdate,
            SystemPhase::Update,
            SystemPhase::PostUpdate,
            SystemPhase::RenderPrepare
        };
        for (const auto phase : phases) {
            run_phase(world, phase, delta_seconds);
        }
    }

private:
    struct System {
        std::string name;
        SystemPhase phase;
        int priority;
        std::size_t registration_order;
        std::vector<std::string> dependencies;
        Callback callback;
    };

    struct RunningGuard {
        explicit RunningGuard(bool& state) : state(state) {
            state = true;
        }
        ~RunningGuard() {
            state = false;
        }
        bool& state;
    };

    using SystemIterator = std::vector<System>::iterator;

    void ensure_not_running() const {
        if (running_) {
            throw std::logic_error("System scheduler cannot be modified or re-entered while running");
        }
    }

    static void validate_delta(double delta_seconds) {
        if (!std::isfinite(delta_seconds) || delta_seconds < 0.0) {
            throw std::invalid_argument("System delta time must be finite and non-negative");
        }
    }

    SystemIterator find_system(const std::string& name) {
        return std::find_if(systems_.begin(), systems_.end(), [&name](const System& system) {
            return system.name == name;
        });
    }

    std::vector<std::size_t> resolve_order(SystemPhase phase) const {
        std::vector<std::size_t> phase_systems;
        std::unordered_map<std::string, std::size_t> local_indices;
        for (std::size_t index = 0; index < systems_.size(); ++index) {
            if (systems_[index].phase == phase) {
                local_indices.emplace(systems_[index].name, phase_systems.size());
                phase_systems.push_back(index);
            }
        }

        std::vector<std::size_t> indegree(phase_systems.size(), 0);
        std::vector<std::vector<std::size_t>> dependents(phase_systems.size());
        for (std::size_t local = 0; local < phase_systems.size(); ++local) {
            const auto& system = systems_[phase_systems[local]];
            for (const auto& dependency : system.dependencies) {
                const auto found = local_indices.find(dependency);
                if (found == local_indices.end()) {
                    const auto registered = std::find_if(
                        systems_.begin(), systems_.end(), [&dependency](const System& candidate) {
                            return candidate.name == dependency;
                        });
                    if (registered == systems_.end()) {
                        throw std::invalid_argument("System dependency is not registered: " + dependency);
                    }
                    throw std::invalid_argument("System dependencies must be in the same phase");
                }
                ++indegree[local];
                dependents[found->second].push_back(local);
            }
        }

        std::vector<std::size_t> ready;
        ready.reserve(phase_systems.size());
        for (std::size_t local = 0; local < indegree.size(); ++local) {
            if (indegree[local] == 0) {
                ready.push_back(local);
            }
        }

        std::vector<std::size_t> order;
        order.reserve(phase_systems.size());
        while (!ready.empty()) {
            const auto next = std::min_element(
                ready.begin(), ready.end(), [this, &phase_systems](std::size_t left, std::size_t right) {
                    const auto& lhs = systems_[phase_systems[left]];
                    const auto& rhs = systems_[phase_systems[right]];
                    if (lhs.priority != rhs.priority) {
                        return lhs.priority < rhs.priority;
                    }
                    return lhs.registration_order < rhs.registration_order;
                });
            const auto selected = *next;
            ready.erase(next);
            order.push_back(phase_systems[selected]);

            for (const auto dependent : dependents[selected]) {
                --indegree[dependent];
                if (indegree[dependent] == 0) {
                    ready.push_back(dependent);
                }
            }
        }

        if (order.size() != phase_systems.size()) {
            throw std::logic_error("System dependency cycle detected");
        }
        return order;
    }

    std::vector<System> systems_;
    std::size_t next_registration_order_{0};
    bool running_{false};
};

} // namespace regen
