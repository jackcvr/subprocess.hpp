# AGENTS.md — C++20 Header-Only Project Guidelines

## 1. Core Principles
- **Modern & Simple First:** Prefer modern C++20 standard library features, RAII, smart pointers, and clean abstractions over legacy C-style idioms or over-engineered patterns.
- **Containerized Workflow:** Never rely on host-installed compilers or libraries. Every project must build and run inside Docker using `debian:stable-slim` and `compose.yml`.
- **Replace Template Scaffolding:** Treat any starter `app` / `greeter` files as template placeholders. When creating a new project or library, replace the template completely—rename `project(...)`, `include/<project>/`, namespaces, CMake targets, `Dockerfile`, and `compose.yml`, and delete `greeter` files rather than adding the new code alongside them.
- **No Vendored Dependencies:** Never copy third-party source or header files into the repository. Manage external dependencies as Git submodules under `external/` (initialized via `git submodule update --init --recursive`) and reference them from `CMakeLists.txt`.

---

## 2. C++ Language & Style Rules
- **Standard:** C++20 (`CMAKE_CXX_STANDARD 20`, `CMAKE_CXX_EXTENSIONS OFF`).
- **Header-Only Architecture (`.hpp`):**
  - Place all library declarations and full implementations in `.hpp` header-only files under `include/<project>/`.
  - Always use `#pragma once` at the top of every `.hpp` file instead of `#ifndef` macro guards.
  - Mark non-template free functions and namespace-scope variables in `.hpp` files as `inline` or `constexpr` to avoid One Definition Rule (ODR) linker errors when included in both `main.cpp` and test files.
  - Restrict `.cpp` files strictly to `src/main.cpp` (application entry point) and `tests/*_test.cpp` (GoogleTest suites).
- **Style & Formatting:** Follow the **Google C++ Style Guide** and format all code with `clang-format` using the repository's `.clang-format` file.

---

## 3. Testing Standards (GoogleTest)
- Place unit tests in `tests/<component>_test.cpp` using `#include <gtest/gtest.h>`.
- Structure every test clearly using **Arrange, Act, Assert** (`TEST(SuiteName, BehaviorDescription)`).
- Cover happy paths, edge cases, and expected exceptions (`EXPECT_THROW(..., std::exception)`).
- Never consider a task complete until `git add -N . && pre-commit run -a` passes without errors and `docker compose run --rm --build test` compiles cleanly without warnings and passes all tests.
