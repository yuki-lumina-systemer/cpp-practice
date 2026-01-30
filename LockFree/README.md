# Lock-Free Algorithms & Concurrency Research

This directory contains research on non-blocking data structures and low-level synchronization primitives.

## 🛠 Technical Challenges

### 1. Resolving the ABA Problem (`taggedptr.cpp`)
- **Challenge**: Addressing the issue where a memory location is changed from A to B and back to A, causing false successes in CAS (Compare-And-Swap) operations.
- **Solution**: Implemented a **Tagged Pointer** (double-word CAS approach) to ensure versioning and prevent ABA-related data corruption.

### 2. High-Performance Synchronization (`spinlock.cpp`)
- Implementation of a lightweight spinlock using atomic operations to minimize context-switch overhead in low-latency scenarios.

### 3. Non-Blocking Queue Research (`LockFreeQueueful.cpp`)
- Exploring thread-safe, lock-free queue designs to achieve high throughput in multi-producer, multi-consumer environments.

---
## 🔬 Learning Focus
- Deep dive into **C++ Memory Model** (acquire/release semantics).
- Understanding hardware-level atomic instructions and cache coherency.