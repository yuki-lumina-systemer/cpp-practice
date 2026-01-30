// lockfree_packed_hp_demo.cpp
#include <atomic>
#include <cstdint>
#include <vector>
#include <thread>
#include <iostream>
#include <optional>
#include <cassert>

// ===========================
// Packed Tagged Pointer (64bit)
// [ tag:16 | ptr:48 ]
// ===========================
static constexpr uint64_t PTR_MASK = 0x0000FFFFFFFFFFFFULL;

template <class Node>
inline uint64_t pack(Node* p, uint16_t tag) {
    uint64_t ptr48 = (uint64_t(p) & PTR_MASK);
    uint64_t tag16 = (uint64_t(tag) << 48);
    return tag16 | ptr48;
}

template <class Node>
inline Node* unpack_ptr(uint64_t v) {
    return reinterpret_cast<Node*>(v & PTR_MASK);
}

inline uint16_t unpack_tag(uint64_t v) {
    return uint16_t(v >> 48);
}

// ===========================
// Simple Hazard Pointer (EDUCATIONAL)
// - 1 hazard pointer per thread
// - retire list per thread
// - scan checks ONLY this thread's hazard
//   => Not production-safe for real multithread reclamation
// ===========================
template <class Node>
struct SimpleHP {
    static thread_local std::atomic<void*> hazard;
    static thread_local std::vector<void*> retire_list;
    static constexpr std::size_t RETIRE_THRESHOLD = 64;

    static bool is_hazard_for_anyone(void* p) {
        // 学習用：本物は「全スレッドの hazard table」を走査する必要がある
        return hazard.load(std::memory_order_acquire) == p;
    }

    static void scan_retire_list() {
        std::vector<void*> alive;
        alive.reserve(retire_list.size());
        for (void* p : retire_list) {
            if (is_hazard_for_anyone(p)) {
                alive.push_back(p);
            } else {
                delete static_cast<Node*>(p);
            }
        }
        retire_list.swap(alive);
    }

    static void retire_node(Node* node) {
        retire_list.push_back(node);
        if (retire_list.size() >= RETIRE_THRESHOLD) {
            scan_retire_list();
        }
    }

    static void set(Node* p) {
        hazard.store(p, std::memory_order_release);
    }
    static void clear() {
        hazard.store(nullptr, std::memory_order_release);
    }
};

template <class Node>
thread_local std::atomic<void*> SimpleHP<Node>::hazard{nullptr};

template <class Node>
thread_local std::vector<void*> SimpleHP<Node>::retire_list;

// ===========================
// LockFreeStack (Treiber) packed + SimpleHP
// ===========================
template <typename T>
class LockFreeStack {
private:
    struct Node {
        T value;
        std::atomic<Node*> next;
        explicit Node(const T& v) : value(v), next(nullptr) {}
    };

    std::atomic<uint64_t> head; // packed (ptr+tag)

public:
    LockFreeStack() : head(pack<Node>(nullptr, 0)) {}

    ~LockFreeStack() {
        // Drain
        T tmp;
        while (pop(tmp)) {}
        // best-effort reclaim leftovers
        SimpleHP<Node>::scan_retire_list();
    }

    LockFreeStack(const LockFreeStack&) = delete;
    LockFreeStack& operator=(const LockFreeStack&) = delete;

    void push(const T& v) {
        Node* node = new Node(v);

        while (true) {
            uint64_t oldPacked = head.load(std::memory_order_acquire);
            Node* oldPtr = unpack_ptr<Node>(oldPacked);
            uint16_t oldTag = unpack_tag(oldPacked);

            node->next.store(oldPtr, std::memory_order_relaxed);
            uint64_t desired = pack<Node>(node, uint16_t(oldTag + 1));

            if (head.compare_exchange_weak(
                    oldPacked, desired,
                    std::memory_order_release,
                    std::memory_order_relaxed)) {
                return;
            }
        }
    }

    bool pop(T& out) {
        while (true) {
            uint64_t oldPacked = head.load(std::memory_order_acquire);
            Node* first = unpack_ptr<Node>(oldPacked);
            uint16_t tag = unpack_tag(oldPacked);

            if (!first) return false;

            // HP set
            SimpleHP<Node>::set(first);

            // re-check head not changed after HP set
            uint64_t check = head.load(std::memory_order_acquire);
            if (check != oldPacked) {
                SimpleHP<Node>::clear();
                continue;
            }

            Node* next = first->next.load(std::memory_order_acquire);
            uint64_t desired = pack<Node>(next, uint16_t(tag + 1));

            if (head.compare_exchange_weak(
                    oldPacked, desired,
                    std::memory_order_release,
                    std::memory_order_relaxed)) {

                out = first->value;
                SimpleHP<Node>::clear();
                SimpleHP<Node>::retire_node(first);
                return true;
            }

            SimpleHP<Node>::clear();
        }
    }
};

// ===========================
// LockFreeQueue (Michael-Scott) packed + SimpleHP
// dummy node: head always points to dummy/prev node
// real data is at head->next
// ===========================
template <typename T>
class LockFreeQueue {
private:
    struct Node {
        T value;
        std::atomic<Node*> next;

        Node() : value{}, next(nullptr) {}            // dummy
        explicit Node(const T& v) : value(v), next(nullptr) {}
    };

    std::atomic<uint64_t> head; // packed
    std::atomic<uint64_t> tail; // packed

public:
    LockFreeQueue() {
        Node* dummy = new Node();
        head.store(pack<Node>(dummy, 0), std::memory_order_release);
        tail.store(pack<Node>(dummy, 0), std::memory_order_release);
    }

    ~LockFreeQueue() {
        T tmp;
        while (dequeue(tmp)) {}
        // delete remaining dummy
        uint64_t h = head.load(std::memory_order_acquire);
        Node* dummy = unpack_ptr<Node>(h);
        delete dummy;

        SimpleHP<Node>::scan_retire_list();
    }

    LockFreeQueue(const LockFreeQueue&) = delete;
    LockFreeQueue& operator=(const LockFreeQueue&) = delete;

    void enqueue(const T& v) {
        Node* node = new Node(v);

        while (true) {
            uint64_t lastPacked = tail.load(std::memory_order_acquire);
            Node* last = unpack_ptr<Node>(lastPacked);
            uint16_t lastTag = unpack_tag(lastPacked);

            Node* next = last->next.load(std::memory_order_acquire);

            if (next == nullptr) {
                // try link node at last->next
                Node* expected = nullptr;
                if (last->next.compare_exchange_weak(
                        expected, node,
                        std::memory_order_release,
                        std::memory_order_relaxed)) {

                    // try swing tail to node (helping; may fail is OK)
                    uint64_t desiredTail = pack<Node>(node, uint16_t(lastTag + 1));
                    tail.compare_exchange_weak(
                        lastPacked, desiredTail,
                        std::memory_order_release,
                        std::memory_order_relaxed);
                    return;
                }
            } else {
                // tail is behind -> help advance
                uint64_t desiredTail = pack<Node>(next, uint16_t(lastTag + 1));
                tail.compare_exchange_weak(
                    lastPacked, desiredTail,
                    std::memory_order_release,
                    std::memory_order_relaxed);
            }
        }
    }

    bool dequeue(T& out) {
        while (true) {
            uint64_t firstPacked = head.load(std::memory_order_acquire);
            Node* first = unpack_ptr<Node>(firstPacked);
            uint16_t tag = unpack_tag(firstPacked);

            // HP set on the node we are about to read/delete
            SimpleHP<Node>::set(first);

            // re-check head after HP set
            uint64_t check = head.load(std::memory_order_acquire);
            if (check != firstPacked) {
                SimpleHP<Node>::clear();
                continue;
            }

            Node* next = first->next.load(std::memory_order_acquire);
            if (next == nullptr) {
                // empty
                SimpleHP<Node>::clear();
                return false;
            }

            uint64_t desired = pack<Node>(next, uint16_t(tag + 1));

            if (head.compare_exchange_weak(
                    firstPacked, desired,
                    std::memory_order_release,
                    std::memory_order_relaxed)) {

                // real value is in next (because first is dummy/prev)
                out = next->value;

                SimpleHP<Node>::clear();
                SimpleHP<Node>::retire_node(first);
                return true;
            }

            SimpleHP<Node>::clear();
        }
    }
};

// ===========================
// Simple test
// ===========================
int main() {
    {
        LockFreeStack<int> st;
        st.push(1);
        st.push(2);
        int x;
        bool ok = st.pop(x);
        std::cout << "stack pop ok=" << ok << " x=" << x << "\n";
    }

    {
        LockFreeQueue<int> q;
        q.enqueue(10);
        q.enqueue(20);

        int x;
        bool ok1 = q.dequeue(x);
        std::cout << "queue dq1 ok=" << ok1 << " x=" << x << "\n";

        bool ok2 = q.dequeue(x);
        std::cout << "queue dq2 ok=" << ok2 << " x=" << x << "\n";

        bool ok3 = q.dequeue(x);
        std::cout << "queue dq3 ok=" << ok3 << "\n";
    }

    // 軽い並列テスト（学習用）
    {
        LockFreeQueue<int> q;
        constexpr int N = 10000;

        std::thread p1([&]{
            for (int i = 0; i < N; i++) q.enqueue(i);
        });

        std::thread c1([&]{
            int cnt = 0, v;
            while (cnt < N) {
                if (q.dequeue(v)) cnt++;
            }
            std::cout << "consumer got " << cnt << "\n";
        });

        p1.join();
        c1.join();
    }

    return 0;
}
