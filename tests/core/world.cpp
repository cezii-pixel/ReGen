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
    const auto peer = world.create();

    CHECK(world.alive(entity));
    CHECK(world.alive(peer));
    CHECK(world.entity_count() == 2);
    CHECK(world.component_count<Position>() == 0);

    world.emplace<Position>(entity, Position{2.0F, 3.0F});
    world.emplace<Velocity>(entity, Velocity{4.0F, 5.0F});
    world.emplace<Position>(peer, Position{7.0F, 8.0F});

    CHECK(world.has<Position>(entity));
    CHECK(world.has<Velocity>(entity));
    CHECK(world.has<Position>(peer));
    CHECK(world.component_count<Position>() == 2);
    CHECK(world.get<Velocity>(entity).y == 5.0F);

    // Removing the first dense element moves the peer into its slot.
    const bool removed_position = world.remove<Position>(entity);
    CHECK(removed_position);
    CHECK(!world.has<Position>(entity));
    CHECK(world.has<Position>(peer));
    CHECK(world.get<Position>(peer).x == 7.0F);
    CHECK(world.component_count<Position>() == 1);

    const bool destroyed = world.destroy(entity);
    CHECK(destroyed);
    CHECK(!world.alive(entity));
    CHECK(!world.has<Velocity>(entity));
    CHECK(world.component_count<Velocity>() == 0);
    CHECK(world.entity_count() == 1);
    CHECK(world.alive(peer));
    CHECK(world.get<Position>(peer).y == 8.0F);

    const auto reused = world.create();
    CHECK(reused.index == entity.index);
    CHECK(reused.generation != entity.generation);
    CHECK(world.alive(reused));
    CHECK(!world.has<Velocity>(reused));
    CHECK(!world.has<Position>(reused));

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
