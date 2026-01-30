#include <atomic>
#include <condition_variable>
#include <functional>
#include <future>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>
#include <iostream>

class ThreadPool {
public:
    explicit ThreadPool(size_t n) {
        workers.reserve(n);
        for (size_t i = 0; i < n; ++i) {
            workers.emplace_back([this](std::stop_token st) { worker_loop(st); });
        }
    }

    ~ThreadPool() { shutdown(); }

    void shutdown() noexcept {
        bool expected = false;
        if (!stopping.compare_exchange_strong(expected, true)) return;
        cv.notify_all();
        workers.clear();
    }

    template<class F, class... Args>
    auto submit(F&& f, Args&&... args)
        -> std::future<std::invoke_result_t<F, Args...>>
    {
        using R = std::invoke_result_t<F, Args...>;

        if (stopping.load(std::memory_order_acquire)) {
            throw std::runtime_error("stopping");
        }

        auto task = std::make_shared<std::packaged_task<R()>>(
            [func = std::forward<F>(f),
             ... as = std::forward<Args>(args)]() mutable -> R {
                return std::invoke(std::move(func), std::move(as)...);
            }
        );

        auto fut = task->get_future();

        {
            std::lock_guard<std::mutex> lock(mtx);
            if (stopping.load(std::memory_order_relaxed)) {
                throw std::runtime_error("stopping");
            }
            tasks.emplace([task]{ (*task)(); });
        }

        cv.notify_one();
        return fut;
    }

private:
    void worker_loop(std::stop_token st) {
        while (true) {
            std::function<void()> job;

            {
                std::unique_lock<std::mutex> lock(mtx);
                cv.wait(lock, [&] {
                    return !tasks.empty()
                        || stopping.load(std::memory_order_relaxed)
                        || st.stop_requested();
                });

                if ((st.stop_requested() || stopping.load(std::memory_order_relaxed)) && tasks.empty()) {
                    break;
                }

                job = std::move(tasks.front());
                tasks.pop();
            }

            job();
        }
    }

private:
    std::vector<std::jthread> workers;
    std::queue<std::function<void()>> tasks;
    std::mutex mtx;
    std::condition_variable cv;
    std::atomic<bool> stopping{false};
};

int main() {
    ThreadPool pool(4);

    auto a = pool.submit([](int x) { return x + 1; }, 41);
    std::cout << a.get() << "\n"; // 42

    struct S { int mul(int x) { return x * 3; } } s;
    auto b = pool.submit(&S::mul, &s, 14);
    std::cout << b.get() << "\n"; // 42
}
