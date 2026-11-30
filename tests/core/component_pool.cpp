#include "regen/core/component_pool.hpp"

#include <cassert>

struct Position final {
    float x;
    float y;
};

int main() {
    regen::ComponentPool<Position> positions;
    const regen::Entity first{2, 1};
    const regen::Entity second{5, 1};
    const regen::Entity stale{2, 2};

    auto& position = positions.emplace(first, Position{1.0F, 2.0F});
    assert(position.x == 1.0F);
    positions.emplace(second, Position{3.0F, 4.0F});

    assert(positions.size() == 2);
    assert(positions.has(first));
    assert(!positions.has(stale));
    assert(positions.get(second).y == 4.0F);

    assert(positions.remove(first));
    assert(!positions.has(first));
    assert(positions.has(second));
    assert(positions.size() == 1);
    assert(positions.get(second).x == 3.0F);
    assert(!positions.remove(first));

    return 0;
}
