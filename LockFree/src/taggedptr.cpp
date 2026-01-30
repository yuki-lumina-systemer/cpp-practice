#include <iostream>
#include <atomic>
#include <thread>
#include <chrono>

struct TaggedPtr {
    int index;
    int version;
};

std::atomic<TaggedPtr> head;

void aba_thread() {
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    head.store({1, 2});
    std::cout << "[ABA] head -> B(index = 1, version = 2)\n";
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    head.store({0, 3});
    std::cout << "[ABA] head -> A'(index = 0, version = 3)\n";
}

void cas_thread() {
    TaggedPtr expected = head.load();
    std::cout << "[CAS] expected = {idx = " << expected.index << " , ver = " << expected.version << "}\n";
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    TaggedPtr desired = {1, expected.version + 1};
    bool ok = head.compare_exchange_weak(expected, desired);
    std::cout << "[CAS] CAS result = " << ok << "\n";
    std::cout << "[CAS] head = {idx = " << head.load().index << ", ver = " << head.load().version << "}\n";
}

int main() {
    head.store({0, 1});
    std::cout << "\n===ABA fix demo ===\n";
    std::thread t1(aba_thread);
    std::thread t2(cas_thread);
    t1.join();
    t2.join();
    return 0;
}
