#include <iostream>
#include <future>
#include <chrono>
#include <vector>

int main() {
    std::vector<std::future<int>> futures;
    std::vector<int> box;

    for(int i = 0; i < 10; ++i) {
        futures.push_back(
            std::async(std::launch::async, [i] {
                return i * i;
            })
        );
    }
    for(auto& fut: futures) {
        auto status = fut.wait_for(std::chrono::milliseconds(10));
        if(status == std::future_status::ready) {
            auto f = fut.get();
            std::cout << f << "\n";
            box.push_back(f);
        } else {
            std::cout << "Still processing\n";
        }
    }
    std::cout << "\nResult: "; 
    for(auto v: box) {
        std::cout << v << " ";
    }
}
