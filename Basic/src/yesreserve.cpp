#include <iostream>
#include <vector>

class Box{
public:
    Box() {
        std::cout << "Ctor\n";
    }
    Box(const Box&) = delete;
    Box& operator=(const Box&) = delete;
    Box(Box&& other) noexcept {
        std::cout << "Move Ctor\n";
    }
    ~Box() {
        std::cout << "Dtor\n";
    }
};

int main() {
    std::vector<Box> v;
    v.reserve(100);
    std::cout << "\n1\n";
    v.push_back(Box());
    std::cout << "\n2\n";
    v.push_back(Box());
    std::cout << "\n3\n";
    v.push_back(Box());
    std::cout << "\n4\n";
    v.push_back(Box());
    std::cout << "Size = " << v.size() << " capacity = " << v.capacity() << "\n";
    v.shrink_to_fit();
    std::cout << "Size = " << v.size() << " capacity = " << v.capacity() << "\n";
    return 0;
}