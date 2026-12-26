# Agent Rules Index

## Documentation Map

- **CONTEXT.md** - Domain concepts, module inventory, communication patterns
- **docs/CODING_STYLE.md** - All coding rules, naming conventions, style guide, build checks
- **docs/DEVELOPMENT-LIFECYCLE.md** - Read first when the user asks about next steps or development progress
- **docs/ARCHITECTURE.md** - Pure system map: tasks, data flow, module structure, communication patterns

## Core Rules

- **Hobby-grade project** - Be gentle with advice. Be honest if the code smells.
- **Update docs on code change** - Check any `.md` file when the code changes. ARCHITECTURE.md and CONTEXT.md must stay in sync with the code.
- **No doxing** - Never document device passwords.

## Quick Reference

All detailed coding rules are in [`docs/CODING_STYLE.md`](docs/CODING_STYLE.md). Key reminders:

- Run `clang-format -i` on new or modified source files after editing.
- Run `prettier --write` on new or modified markdown files after editing.
- Run `pio run` after code modifications before marking work complete.
- Detect and match the existing file coding style. The style comes from `.clang-format` and `.clang-tidy`.
- No God-files. Refactor at about 500 lines.
- No changelogs, phase markers, or technical decisions in source comments. Changelogs and technical decisions belong in git commit messages.
- Modern C++. Use `#pragma once`, `nullptr`, and `constexpr`.
- LLVM naming. Use `CamelCase` classes, `camelBack` methods and members, and `UPPER_CASE` constants.
- Run `tools/bump-version.sh` on a code change commit. It updates the YYYY.MM prefix in `version.ini` and resets Micro to 1. The human alone bumps Micro.
