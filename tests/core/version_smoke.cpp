#include "regen/core/version.hpp"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (false)

int main() {
    constexpr auto v = regen::version();
    static_assert(v.major == 0);
    static_assert(v.minor == 1);
    static_assert(v.patch == 0);
    CHECK(regen::version_string() == "0.1.0");
    return 0;
}
