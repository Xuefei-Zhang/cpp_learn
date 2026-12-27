# C++ Engineering Mastery Lab

This repository is a 12-week C++20 practice lab focused on modern engineering habits: ownership, value semantics, RAII, testing, benchmarking, and explainable tradeoffs. The codebase grows week by week into a small task runtime and resource-aware execution toolkit instead of a pile of disconnected demos.

## Week-by-week structure

- Weeks 1-3: bootstrap, value semantics, RAII, and lifetime-aware container work
- Weeks 4-6: templates, constraints, callable abstractions, and range-oriented design
- Weeks 7-9: allocation strategy, concurrency, sanitizers, and exception-safety hardening
- Weeks 10-12: task runtime assembly, resource-aware integration, and final productization

## Current implementation

- [Week 1](missions/week-01-project-bootstrap-and-value-semantics/README.md) introduces `cppml::span_like<T>`. It borrows contiguous storage. Its checked `operator[]` throws `std::out_of_range` on invalid indices, a deliberate teaching choice that differs from `std::span`.
- [Week 2](missions/week-02-raii-and-resource-management/README.md) adds `cppml::scope_guard` and `cppml::unique_resource`. Both transfer cleanup responsibility through move construction. Resource handles must support non-throwing moves. A move-only cleanup object that throws during transfer must leave the original callable.
- [中文指南](WIKI.md) includes a runnable example, the ownership and exception rules, offline builds, sanitizer checks, and troubleshooting.

## Build and test locally

Use CMake 3.20 or later and a C++20 compiler. The default configuration fetches Catch2 v3.5.4 and Google Benchmark v1.8.3 using Git.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure --no-tests=error
```

Append `-R week01` or `-R week02` to the CTest command to run one week. The `static_vector_bench` target currently runs a placeholder to check benchmark wiring. With Node.js installed, run `node --test docs/preview/*.test.mjs` to check the documentation preview separately.

## Repository focus areas

- `core/`: reusable hand-built C++ modules
- `runtime/`: runtime and systems-oriented support code added in later weeks
- `systems/`: integrated mini-systems built from earlier modules
- `tests/`: verification for each weekly slice
- `benchmarks/`: simple measurements to keep performance claims honest
- `notes/`, `docs/`, `missions/`: learning artifacts, vocabulary checkpoints, and scoped weekly goals
