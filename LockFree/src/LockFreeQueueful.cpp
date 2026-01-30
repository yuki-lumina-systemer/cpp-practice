#include <atomic>
#include <vector>
#include <iostream>
#include <cstddef>  

template<typename T>
class LockFreeQueue {
private:
    struct Node {
        T value;
        std::atomic<Node*> next;

        Node() : next(nullptr) {}
        Node(const T& v)
            : value(v)
            , next(nullptr) {}
    };
    struct TaggedPtr {
        Node* ptr;
        std::size_t tag;
    };
    std::atomic<TaggedPtr> head;
    std::atomic<TaggedPtr> tail;
    static thread_local std::atomic<void*> hazard;
    static thread_local std::vector<void*> retire_list;
    static constexpr std::size_t RETIRE_THRESHOLD = 64;

    static bool is_hazard_for_anyone(void* p) {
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

public:
    LockFreeQueue() {
        Node* dummy = new Node();

        TaggedPtr init;
        init.ptr = dummy;
        init.tag = 0;

        head.store(init, std::memory_order_release);
        tail.store(init, std::memory_order_release);
    }

    ~LockFreeQueue() {
        T tmp;
        while (dequeue(tmp)) {
        }
        TaggedPtr h = head.load(std::memory_order_acquire);
        delete h.ptr;

        scan_retire_list();
    }

    LockFreeQueue(const LockFreeQueue&) = delete;
    LockFreeQueue& operator=(const LockFreeQueue&) = delete;

    void enqueue(const T& v) {
        Node* node = new Node(v);

        while (true) {
            TaggedPtr last = tail.load(std::memory_order_acquire);
            Node* lastPtr = last.ptr;

            Node* nextPtr = lastPtr->next.load(std::memory_order_acquire);

            if (nextPtr == nullptr) {
                Node* expected = nullptr;
                if (lastPtr->next.compare_exchange_weak(
                        expected, node,
                        std::memory_order_release,
                        std::memory_order_relaxed)) {
                    TaggedPtr newTail;
                    newTail.ptr = node;
                    newTail.tag = last.tag + 1;

                    tail.compare_exchange_weak(
                        last, newTail,
                        std::memory_order_release,
                        std::memory_order_relaxed);
                    return;
                }
            } else {
                TaggedPtr newTail;
                newTail.ptr = nextPtr;
                newTail.tag = last.tag + 1;

                tail.compare_exchange_weak(
                    last, newTail,
                    std::memory_order_release,
                    std::memory_order_relaxed);
            }
        }
    }

    bool dequeue(T& out) {
        while (true) {
            TaggedPtr first = head.load(std::memory_order_acquire);
            Node* firstPtr = first.ptr;

            if (firstPtr == nullptr) {
                return false;
            }
            hazard.store(firstPtr, std::memory_order_release);
            TaggedPtr check = head.load(std::memory_order_acquire);
            if (check.ptr != firstPtr || check.tag != first.tag) {
                hazard.store(nullptr, std::memory_order_release);
                continue;
            }

            Node* nextPtr = firstPtr->next.load(std::memory_order_acquire);

            if (nextPtr == nullptr) {
                hazard.store(nullptr, std::memory_order_release);
                return false;
            }

            TaggedPtr newHead;
            newHead.ptr = nextPtr;
            newHead.tag = first.tag + 1;

            if (head.compare_exchange_weak(
                    first, newHead,
                    std::memory_order_release,
                    std::memory_order_relaxed)) {

                out = nextPtr->value;

                hazard.store(nullptr, std::memory_order_release);
                retire_node(firstPtr);
                return true;
            }

            hazard.store(nullptr, std::memory_order_release);
        }
    }
};
template<typename T>
thread_local std::atomic<void*> LockFreeQueue<T>::hazard{ nullptr };

template<typename T>
thread_local std::vector<void*> LockFreeQueue<T>::retire_list;

int main() {
    LockFreeQueue<int> q;
    q.enqueue(10);
    q.enqueue(20);
    q.enqueue(30);

    int x;
    if (q.dequeue(x)) {
        std::cout << "pop: " << x << "\n";
    }
    if (q.dequeue(x)) {
        std::cout << "pop: " << x << "\n";
    }
    if (q.dequeue(x)) {
        std::cout << "pop: " << x << "\n";
    }
    if (!q.dequeue(x)) {
        std::cout << "empty\n";
    }
}
