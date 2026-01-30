# Lock-Free Experiments (C++ / Rust)

This directory contains my experiments and learning notes on lock-free
data structures and concurrent programming.

The goal is not to provide a production-ready library,
but to understand *why* lock-free algorithms are designed the way they are.

## Topics Covered

- Atomic operations (CAS)
- Memory ordering (Acquire / Release / AcqRel)
- ABA problem and tagged pointers
- Epoch-Based Reclamation (EBR)
- Comparison with lock-based designs

## Design Focus

I focus on understanding:

- What data is being **published** to other threads
- What data is only being **read**
- Where memory ordering is actually required
- How lifetime safety is enforced without locks

Rather than hiding complexity, this code makes the trade-offs explicit.

## Notes

- Code is intentionally minimal and sometimes incomplete.
- Safety invariants and reasoning are documented in comments.
- Some implementations are learning-oriented and not optimized.

## Status

- Basic lock-free stack (Treiber Stack)
- Epoch-based memory reclamation experiments
- Tagged pointer usage for ABA prevention