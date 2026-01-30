#include <iostream>
#include <atomic>
#include <thread>
#include <vector>
#include <sstream>
#include <mutex>

std::mutex log_m;
void log(const std::string& s) {
    std::lock_guard<std::mutex> lock(log_m);
    std::cout << s;
}

struct Node {
    int value;
    Node* next;
    Node(int v) : value(v), next(nullptr) {}
};

std::atomic<Node*> head(nullptr);

void push(int v) {
    Node* newNode = new Node(v);
    newNode->next = head.load();
    head.store(newNode);
}

// ==========================
// ★ スローモーション pop ★
// ==========================
Node* pop_slow(int tid) {
    while (true) {
        Node* oldHead = head.load();

        std::stringstream ss;
        ss << "[T" << tid << "] load oldHead = " << oldHead;
        if (!oldHead) {
            ss << " → EMPTY\n";
            log(ss.str());
            return nullptr;
        }
        ss << " (value=" << oldHead->value << ")\n";
        log(ss.str());

        Node* next = oldHead->next;

        ss.str("");
        ss << "[T" << tid << "] try CAS: expected=" << oldHead
           << " new=" << next << "\n";
        log(ss.str());

        if (head.compare_exchange_weak(oldHead, next)) {
            // 成功
            ss.str("");
            ss << "[T" << tid << "] SUCCESS pop(" << oldHead->value
               << ") head->" << next << "\n\n";
            log(ss.str());
            return oldHead;
        } else {
            // 失敗（expected が上書きされた）
            ss.str("");
            ss << "[T" << tid << "] FAIL CAS: expected was updated to "
               << oldHead << "\n\n";
            log(ss.str());
        }
    }
}

int main() {
    // まず簡単に積む
    push(10);
    push(20);
    push(30);  // top = 30

    std::vector<std::thread> threads;

    // pop を3スレッド同時にやる
    for (int i = 0; i < 3; i++) {
        threads.emplace_back(pop_slow, i);
    }
    for (auto& t : threads) t.join();

    std::cout << "\n=== Final head ===\n";
    Node* cur = head.load();
    while (cur) {
        std::cout << cur->value << " ";
        cur = cur->next;
    }
    std::cout << "\n";
}
