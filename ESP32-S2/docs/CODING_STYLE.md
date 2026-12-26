# Coding Style Guide

This document defines the coding style for the FDS185 firmware. It complements the automated tools. It does not duplicate them.

- **`.clang-format`** - Handles code formatting. LLVM-based with a 4-space indent and `InsertBraces: true`.
- **`.clang-tidy`** - Handles naming conventions via `readability-identifier-naming`.

## Naming Conventions

| Construct               | Style        | Example                              |
| ----------------------- | ------------ | ------------------------------------ |
| Classes, Structs, Enums | `CamelCase`  | `ConfigStore`, `MatrixDisplay`       |
| Methods, Functions      | `camelBack`  | `begin()`, `getHostname()`           |
| Member Variables        | `camelBack`  | `hostname`, `wifiCount`              |
| Parameters              | `camelBack`  | `const char *name`                   |
| Local Variables         | `camelBack`  | `bool isReady`                       |
| Constants               | `UPPER_CASE` | `MAX_WIFI_NETWORKS`, `BTN_CONFIG`    |
| Namespaces              | `snake_case` | `config`, `hardware`                 |
| File Names              | `CamelCase`  | `ConfigStore.h`, `MatrixDisplay.cpp` |

Member variables have no trailing underscore and no `m_` prefix.

## File Headers

Every C++ file starts with a Doxygen-style header that states the file responsibility and carries `@copyright` and `SPDX-License-Identifier`. Generated headers are excluded.

## Modern C++ Conventions

- Use `#pragma once` for include guards.
- Prefer `nullptr` over `NULL`.
- Use `const` and `constexpr` where applicable.
- Prefer `std::array` over raw arrays when possible.
- Use range-based for loops where clarity improves.
- Prefer typed `constexpr` constants over preprocessor macros. Pin numbers and build-time defines remain macros.
- Use `std::unique_ptr` for owned heap objects. Do not call `new` or `delete` directly.
- Use `std::string` instead of Arduino `String` in services.
- Use ArduinoJson for JSON. Do not hand-roll a parser.
- Use ESP-IDF logging with a file-local `TAG` for service diagnostics. Keep `Serial.printf` for CLI command output only.
- Write the web UI in ES6+ with `const`, `let`, arrow functions and `async`/`await`.

## Code Organization

Public headers live in `include/`, grouped by category. Implementation lives in `src/`, mirroring the same categories. Includes use the category-relative path, for example `#include "services/ConfigStore.h"`.

- **Composition root**: `GameOfLifeApplication` owns the global service instances. Services receive dependencies through constructors.
- **Deep modules**: The `ConfigStore` library and its adapter own all configuration knowledge.
- **No God-files**: Refactor at about 500 lines.
- **No dead code**: Prefer deletion over addition.

## Comments and Documentation

- Write in the timeless present tense.
- No historic references such as "initial", "previously", "now" or "Phase X".
- No changelogs or technical decisions in source comments. Those belong in git commit messages.
- No hard line-wrapping in markdown. Put all sentences of one paragraph on one line.

## Build Checks

Run these before marking work complete:

1. `clang-format -i` on new or modified source files.
2. `pio run -e native -t exec` for host-side tests.
3. `pio run -e lolin_s2_mini-serial` for the firmware build.
4. `pio check -e lolin_s2_mini-serial` for clang-tidy.
5. `tools/bump-version.sh` on a code change commit.
