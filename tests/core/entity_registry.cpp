#include "regen/core/entity_registry.hpp"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (false)

int main() {
    regen::EntityRegistry registry;

    const auto first = registry.create();
    CHECK(first.valid());
    CHECK(registry.is_alive(first));
    CHECK(registry.alive_count() == 1);

    const bool destroyed = registry.destroy(first);
    CHECK(destroyed);
    CHECK(!registry.is_alive(first));
    const bool destroyed_again = registry.destroy(first);
    CHECK(!destroyed_again);
    CHECK(registry.alive_count() == 0);

    const auto reused = registry.create();
    CHECK(reused.index == first.index);
    CHECK(reused.generation != first.generation);
    CHECK(registry.is_alive(reused));
    CHECK(!registry.is_alive(first));
    CHECK(registry.alive_count() == 1);

    const regen::Entity invalid{};
    CHECK(!registry.is_alive(invalid));
    const bool destroyed_invalid = registry.destroy(invalid);
    CHECK(!destroyed_invalid);

    return 0;
}
