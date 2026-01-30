# C++ Systems Programming Fundamentals

This directory contains research and implementations focused on modern C++ (C++17/20) features, with a primary emphasis on memory safety, concurrency, and resource management.

## 🛠 Key Technical Focus

### 1. Asynchronous Programming (`future.cpp`)
- **Objective**: Mastering thread synchronization and safe data retrieval from asynchronous tasks.
- **Implementation**: Utilized `std::future` and `std::promise` to manage object lifetimes and prevent deadlocks in multi-threaded environments.

### 2. Resource Management & Memory Safety (`rule.cpp`, `weak.cpp`, `realmove.cpp`)
- **Rule of 5**: Implementation of the destructor, copy/move constructors, and copy/move assignment operators to ensure leak-free resource handling.
- **Smart Pointers**: Researching circular reference resolution using `std::weak_ptr` and ensuring deterministic destruction.
- **Move Semantics**: Leveraging `std::move` to optimize performance by eliminating unnecessary deep copies.

### 3. Memory Optimization (`yesreserve.cpp`)
- Analyzing the impact of `std::vector::reserve()` on memory fragmentation and heap allocation frequency.

---
## 🚀 Roadmap
These low-level fundamentals serve as the backbone for my more complex projects in the `Network` (protocol implementation) and `LockFree` (non-blocking algorithms) directories.