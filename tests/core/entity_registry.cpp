#include "regen/core/entity_registry.hpp"

#include <cassert>

int main() {
    regen::EntityRegistry registry;

    const auto first = registry.create();
    assert(first.valid());
    assert(registry.is_alive(first));
    assert(registry.alive_count() == 1);

    assert(registry.destroy(first));
    assert(!registry.is_alive(first));
    assert(!registry.destroy(first));
    assert(registry.alive_count() == 0);

    const auto reused = registry.create();
    assert(reused.index == first.index);
    assert(reused.generation != first.generation);
    assert(registry.is_alive(reused));
    assert(!registry.is_alive(first));
    assert(registry.alive_count() == 1);

    const regen::Entity invalid{};
    assert(!registry.is_alive(invalid));
    assert(!registry.destroy(invalid));

    return 0;
}
