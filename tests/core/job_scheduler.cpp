#include "regen/core/job_scheduler.hpp"

#include <atomic>
#include <stdexcept>
#include <vector>

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (false)

int main() {
    regen::JobScheduler scheduler(3);
    CHECK(scheduler.worker_count() == 3);

    auto sum = scheduler.submit([](int a, int b) { return a + b; }, 19, 23);
    CHECK(sum.get() == 42);

    std::atomic<int> completed{0};
    std::vector<std::future<void>> jobs;
    jobs.reserve(128);
    for (int i = 0; i < 128; ++i) {
        jobs.push_back(scheduler.submit([&completed] {
            completed.fetch_add(1, std::memory_order_relaxed);
        }));
    }
    for (auto& job : jobs) {
        job.get();
    }
    scheduler.wait_idle();
    CHECK(completed.load(std::memory_order_relaxed) == 128);

    auto failure = scheduler.submit([]() -> int {
        throw std::runtime_error("expected task failure");
    });
    bool exception_forwarded = false;
    try {
        (void)failure.get();
    } catch (const std::runtime_error&) {
        exception_forwarded = true;
    }
    CHECK(exception_forwarded);

    scheduler.shutdown();
    scheduler.shutdown();

    bool rejected_after_shutdown = false;
    try {
        (void)scheduler.submit([] {});
    } catch (const std::runtime_error&) {
        rejected_after_shutdown = true;
    }
    CHECK(rejected_after_shutdown);

    regen::JobScheduler fallback(0);
    CHECK(fallback.worker_count() == 1);
    CHECK(fallback.submit([] { return 7; }).get() == 7);
    return 0;
}
