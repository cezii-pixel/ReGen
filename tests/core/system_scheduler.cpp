#include "regen/core/system_scheduler.hpp"

#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (false)

struct Counter final {
    int value{0};
};

int main() {
    regen::World world;
    const auto entity = world.create();
    world.emplace<Counter>(entity, Counter{0});

    regen::SystemScheduler scheduler;
    std::vector<std::string> order;
    bool context_valid = false;

    scheduler.add("move", regen::SystemPhase::Update, [&](regen::SystemContext& context) {
        context_valid = context.phase == regen::SystemPhase::Update &&
                        context.delta_seconds == 0.016;
        context.world.get<Counter>(entity).value += 2;
        order.push_back("move");
    }, 0, {"input"});

    scheduler.add("input", regen::SystemPhase::Update, [&](regen::SystemContext& context) {
        context.world.get<Counter>(entity).value += 1;
        order.push_back("input");
    }, 10);

    scheduler.add("pre", regen::SystemPhase::PreUpdate, [&](regen::SystemContext&) {
        order.push_back("pre");
    });

    scheduler.add("fixed", regen::SystemPhase::FixedUpdate, [&](regen::SystemContext&) {
        order.push_back("fixed");
    });

    scheduler.add("post", regen::SystemPhase::PostUpdate, [&](regen::SystemContext&) {
        order.push_back("post");
    });

    scheduler.add("render", regen::SystemPhase::RenderPrepare, [&](regen::SystemContext&) {
        order.push_back("render");
    });

    CHECK(scheduler.system_count() == 6);
    CHECK(scheduler.system_count(regen::SystemPhase::Update) == 2);
    scheduler.run_all(world, 0.016);
    CHECK((order == std::vector<std::string>{"pre", "fixed", "input", "move", "post", "render"}));
    CHECK(context_valid);
    CHECK(world.get<Counter>(entity).value == 3);

    bool duplicate_rejected = false;
    try {
        scheduler.add("move", regen::SystemPhase::Update, [](regen::SystemContext&) {});
    } catch (const std::logic_error&) {
        duplicate_rejected = true;
    }
    CHECK(duplicate_rejected);

    bool dependency_removal_rejected = false;
    try {
        (void)scheduler.remove("input");
    } catch (const std::logic_error&) {
        dependency_removal_rejected = true;
    }
    CHECK(dependency_removal_rejected);

    bool invalid_delta_rejected = false;
    try {
        scheduler.run_phase(world, regen::SystemPhase::Update, -0.1);
    } catch (const std::invalid_argument&) {
        invalid_delta_rejected = true;
    }
    CHECK(invalid_delta_rejected);

    regen::SystemScheduler invalid;
    invalid.add("first", regen::SystemPhase::Update, [](regen::SystemContext&) {}, 0, {"missing"});
    bool missing_dependency_rejected = false;
    try {
        invalid.run_phase(world, regen::SystemPhase::Update, 0.016);
    } catch (const std::invalid_argument&) {
        missing_dependency_rejected = true;
    }
    CHECK(missing_dependency_rejected);

    regen::SystemScheduler cycle;
    cycle.add("a", regen::SystemPhase::Update, [](regen::SystemContext&) {}, 0, {"b"});
    cycle.add("b", regen::SystemPhase::Update, [](regen::SystemContext&) {}, 0, {"a"});
    bool cycle_rejected = false;
    try {
        cycle.run_phase(world, regen::SystemPhase::Update, 0.016);
    } catch (const std::logic_error&) {
        cycle_rejected = true;
    }
    CHECK(cycle_rejected);

    bool reentrant_mutation_rejected = false;
    regen::SystemScheduler guarded;
    guarded.add("mutator", regen::SystemPhase::Update, [&](regen::SystemContext&) {
        try {
            guarded.add("late", regen::SystemPhase::Update, [](regen::SystemContext&) {});
        } catch (const std::logic_error&) {
            reentrant_mutation_rejected = true;
        }
    });
    guarded.run_phase(world, regen::SystemPhase::Update, 0.016);
    CHECK(reentrant_mutation_rejected);

    CHECK(scheduler.remove("move"));
    CHECK(!scheduler.remove("move"));
    scheduler.clear();
    CHECK(scheduler.system_count() == 0);
    return 0;
}
