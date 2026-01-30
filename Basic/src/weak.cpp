#include <iostream>
#include <memory>
class A;
class B {
public:
    std::weak_ptr<A> partner;  
};
class A {
public:
    std::shared_ptr<B> partner;
};
int main() {
    auto a = std::make_shared<A>();
    auto b = std::make_shared<B>();
    a->partner = b;
    b->partner = a;  
    if (auto sp = b->partner.lock()) {
        std::cout << "A still alive!\n";
    } else {
        std::cout << "A is gone\n";
    }
}
