#include <iostream>
#include <atomic>
#include <thread>

class SpinLock {
private:    
    std::atomic<bool> locked{false};
public:
    void lock() {
        bool expected = false;
        while(!locked.compare_exchange_weak(
            expected, true,
            std::memory_order_acquire))
        {
            expected = false;
        }
    }
    void unlock() {
        locked.store(false, std::memory_order_release);
    }
};

int counter = 0;
SpinLock lock;

void add() {
    for(int i = 0; i < 100000; i++) {
        lock.lock();
        counter++;
        lock.unlock();
    }
}

int main() {
    std::thread t1(add);
    std::thread t2(add);
    t1.join();
    t2.join();
    std::cout << "counter = " << counter << "\n";
    return 0;
}
