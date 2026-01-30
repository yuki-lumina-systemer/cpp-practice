#include <condition_variable>
#include <functional>
#include <future>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

class ThreadPool {
public:
    explicit ThreadPool(size_t n) {
        workers.reserve(n);
        for (size_t i = 0; i < n; ++i) {
            workers.emplace_back([this](std::stop_token st) { worker_loop(st); });
        }
    }

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    ~ThreadPool() {
        shutdown();
    }

    void shutdown() noexcept {
        bool expected = false;
        if (!stopping.compare_exchange_strong(expected, true)) {
            return; // 既に shutdown 済み
        }
        cv.notify_all(); // wait中のworkerを起こす（stop確認させる）
        // jthread がデストラクタで request_stop + join してくれる
        // ただし workers をクリアすることで確実にjoin完了させる
        workers.clear();
    }

    template<class F>
    auto submit(F&& f) -> std::future<decltype(f())> {
        using R = decltype(f());

        if (stopping.load(std::memory_order_acquire)) {
            throw std::runtime_error("ThreadPool is stopping");
        }

        auto task = std::make_shared<std::packaged_task<R()>>(std::forward<F>(f));
        std::future<R> fut = task->get_future();

        {
            std::lock_guard<std::mutex> lock(mtx);
            if (stopping.load(std::memory_order_relaxed)) {
                throw std::runtime_error("ThreadPool is stopping");
            }
            tasks.emplace([task] { (*task)(); });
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
                cv.wait(lock, st, [&] {
                    return !tasks.empty() || stopping.load(std::memory_order_relaxed);
                });

                if (st.stop_requested()) break;
                if (stopping.load(std::memory_order_relaxed) && tasks.empty()) break;

                job = std::move(tasks.front());
                tasks.pop();
            }

            job(); // 例外は packaged_task が future に運ぶ
        }
    }

private:
    std::vector<std::jthread> workers;
    std::queue<std::function<void()>> tasks;
    std::mutex mtx;
    std::condition_variable_any cv;

    std::atomic<bool> stopping{false};
};

#include <iostream>

int main() {
    ThreadPool pool(4);

    auto ok = pool.submit([] { return 42; });
    std::cout << "ok=" << ok.get() << "\n";

    auto ng = pool.submit([]() -> int {
        throw std::runtime_error("boom");
    });

    try {
        std::cout << ng.get() << "\n";
    } catch (const std::exception& e) {
        std::cout << "caught: " << e.what() << "\n";
    }

    pool.shutdown();

    try {
        auto late = pool.submit([] { return 1; });
        std::cout << late.get() << "\n";
    } catch (const std::exception& e) {
        std::cout << "submit after shutdown: " << e.what() << "\n";
    }
}
