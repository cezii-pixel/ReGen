#include "regen/core/component_pool.hpp"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (false)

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
    CHECK(position.x == 1.0F);
    positions.emplace(second, Position{3.0F, 4.0F});

    CHECK(positions.size() == 2);
    CHECK(positions.has(first));
    CHECK(!positions.has(stale));
    CHECK(positions.get(second).y == 4.0F);

    const bool removed = positions.remove(first);
    CHECK(removed);
    CHECK(!positions.has(first));
    CHECK(positions.has(second));
    CHECK(positions.size() == 1);
    CHECK(positions.get(second).x == 3.0F);
    const bool removed_again = positions.remove(first);
    CHECK(!removed_again);

    // A new generation may reuse the index after the old component is removed.
    positions.emplace(stale, Position{8.0F, 9.0F});
    CHECK(positions.has(stale));
    CHECK(positions.get(stale).y == 9.0F);

    return 0;
}
