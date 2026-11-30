#include "regen/core/world.hpp"

#include <stdexcept>

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (false)

struct Position final {
    float x;
    float y;
};

struct Velocity final {
    float x;
    float y;
};

int main() {
    regen::World world;
    const auto entity = world.create();

    CHECK(world.alive(entity));
    CHECK(world.entity_count() == 1);
    CHECK(world.component_count<Position>() == 0);

    auto& position = world.emplace<Position>(entity, Position{2.0F, 3.0F});
    world.emplace<Velocity>(entity, Velocity{4.0F, 5.0F});
    CHECK(position.x == 2.0F);
    CHECK(world.has<Position>(entity));
    CHECK(world.has<Velocity>(entity));
    CHECK(world.component_count<Position>() == 1);
    CHECK(world.get<Velocity>(entity).y == 5.0F);

    const bool removed_position = world.remove<Position>(entity);
    CHECK(removed_position);
    CHECK(!world.has<Position>(entity));
    CHECK(world.has<Velocity>(entity));

    const bool destroyed = world.destroy(entity);
    CHECK(destroyed);
    CHECK(!world.alive(entity));
    CHECK(!world.has<Velocity>(entity));
    CHECK(world.component_count<Velocity>() == 0);
    CHECK(world.entity_count() == 0);

    const auto reused = world.create();
    CHECK(reused.index == entity.index);
    CHECK(reused.generation != entity.generation);
    CHECK(world.alive(reused));
    CHECK(!world.has<Velocity>(reused));

    bool rejected_stale = false;
    try {
        (void)world.emplace<Position>(entity, Position{0.0F, 0.0F});
    } catch (const std::invalid_argument&) {
        rejected_stale = true;
    }
    CHECK(rejected_stale);

    world.emplace<Position>(reused, Position{8.0F, 9.0F});
    CHECK(world.get<Position>(reused).y == 9.0F);
    CHECK(!world.destroy(entity));

    return 0;
}
