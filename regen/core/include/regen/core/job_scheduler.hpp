#pragma once

#include <condition_variable>
#include <cstddef>
#include <functional>
#include <future>
#include <mutex>
#include <memory>
#include <queue>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace regen {

// Small task scheduler for engine-owned background work.
// Tasks are drained before workers exit during shutdown.
class JobScheduler final {
public:
    explicit JobScheduler(std::size_t worker_count = std::thread::hardware_concurrency())
        : worker_count_(worker_count == 0 ? 1 : worker_count) {
        workers_.reserve(worker_count_);
        try {
            for (std::size_t i = 0; i < worker_count_; ++i) {
                workers_.emplace_back([this] { worker_loop(); });
            }
        } catch (...) {
            {
                std::lock_guard lock(mutex_);
                stopping_ = true;
            }
            work_available_.notify_all();
            for (auto& worker : workers_) {
                if (worker.joinable()) {
                    worker.join();
                }
            }
            throw;
        }
    }

    JobScheduler(const JobScheduler&) = delete;
    JobScheduler& operator=(const JobScheduler&) = delete;
    JobScheduler(JobScheduler&&) = delete;
    JobScheduler& operator=(JobScheduler&&) = delete;

    ~JobScheduler() {
        shutdown();
    }

    template <typename Function, typename... Args>
    auto submit(Function&& function, Args&&... args)
        -> std::future<std::invoke_result_t<Function, Args...>> {
        using Result = std::invoke_result_t<Function, Args...>;
        auto task = std::make_shared<std::packaged_task<Result()>>(
            [fn = std::forward<Function>(function),
             ... captured = std::forward<Args>(args)]() mutable -> Result {
                return std::invoke(std::move(fn), std::move(captured)...);
            });

        auto result = task->get_future();
        {
            std::lock_guard lock(mutex_);
            if (stopping_) {
                throw std::runtime_error("Cannot submit a job after scheduler shutdown");
            }
            jobs_.emplace([task] { (*task)(); });
        }
        work_available_.notify_one();
        return result;
    }

    // Blocks until all queued and currently running jobs have completed.
    void wait_idle() {
        std::unique_lock lock(mutex_);
        idle_.wait(lock, [this] { return jobs_.empty() && active_jobs_ == 0; });
    }

    // Idempotent. Pending jobs are completed before worker threads exit.
    void shutdown() noexcept {
        {
            std::lock_guard lock(mutex_);
            if (stopping_) {
                // Another call may still need to join the worker threads.
            } else {
                stopping_ = true;
            }
        }
        work_available_.notify_all();

        for (auto& worker : workers_) {
            if (worker.joinable()) {
                worker.join();
            }
        }
        workers_.clear();
    }

    [[nodiscard]] std::size_t worker_count() const noexcept {
        return worker_count_;
    }

private:
    void worker_loop() {
        for (;;) {
            std::function<void()> job;
            {
                std::unique_lock lock(mutex_);
                work_available_.wait(lock, [this] {
                    return stopping_ || !jobs_.empty();
                });

                if (stopping_ && jobs_.empty()) {
                    return;
                }

                job = std::move(jobs_.front());
                jobs_.pop();
                ++active_jobs_;
            }

            job();

            {
                std::lock_guard lock(mutex_);
                --active_jobs_;
                if (jobs_.empty() && active_jobs_ == 0) {
                    idle_.notify_all();
                }
            }
        }
    }

    const std::size_t worker_count_{workers_.size()};
    std::vector<std::thread> workers_;
    std::queue<std::function<void()>> jobs_;
    mutable std::mutex mutex_;
    std::condition_variable work_available_;
    std::condition_variable idle_;
    std::size_t active_jobs_{0};
    bool stopping_{false};
};

} // namespace regen
