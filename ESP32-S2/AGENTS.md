# Agent Rules Index

## Documentation Map

- **CONTEXT.md** - Domain concepts, module inventory, communication patterns
- **docs/CODING_STYLE.md** - All coding rules, naming conventions, style guide, build checks
- **docs/DEVELOPMENT-LIFECYCLE.md** - Read first when the user asks about next steps or development progress
- **docs/ARCHITECTURE.md** - Pure system map: tasks, data flow, module structure, communication patterns

## Core Rules

- **Hobby-grade project** - Be gentle with advice. Be honest if the code smells.
- **Update docs on code change** - Check any `.md` file when the code changes. ARCHITECTURE.md and CONTEXT.md must stay in sync with the code.
- **Language** - Write everything in English. Reply in the user's language.
- **No doxing** - Never document absolute paths, real SSIDs, or device passwords.
- **Prove calculations** - Validate calculations with Python. Do not reason manually.
- **Ask questions** - Asking the user questions is allowed and encouraged. Present ALL questions with multiple answer options. Read the relevant documentation or code before you ask. State the recommended answer and explain why.
- **Answer questions, execute commands** - Answer a question and offer follow-up choices when the user asks one. Act only when the user gives an explicit instruction.
- **Concise completions** - State only the final result in `attempt_completion`. Do not re-explain steps or summarize previous outputs.
- **No fancy UTF-8 characters** - Use a simple ASCII character when one exists.

## Code Quality Rules

- ASD-STE100
- Readability over cleverness.
- Understand fully before simplifying.
- YAGNI. Do not speculate.
- Use native functionality.
- No dependencies for code that a few lines do.
- DRY.
- Boring over clever.
- One line if possible.
- No scaffolding for later.
- No dead code.
- Deletion over addition.
- Smallest diff.

## Quick Reference

All detailed coding rules are in [`docs/CODING_STYLE.md`](docs/CODING_STYLE.md). Key reminders:

- Run `clang-format -i` on new or modified source files after editing.
- Run `prettier --write` on new or modified markdown files after editing.
- Run `pio run` after code modifications before marking work complete.
- Detect and match the existing file coding style. The style comes from `.clang-format` and `.clang-tidy`.
- No God-files. Refactor at about 500 lines.
- No historic references in comments or documentation. Write in the timeless present tense.
- No changelogs, phase markers, or technical decisions in source comments. Changelogs and technical decisions belong in git commit messages.
- Modern C++. Use `#pragma once`, `nullptr`, and `constexpr`.
- LLVM naming. Use `CamelCase` classes, `camelBack` methods and members, and `UPPER_CASE` constants.
- Run `tools/bump-version.sh` on a code change commit. It updates the YYYY.MM prefix in `version.ini` and resets Micro to 1. The human alone bumps Micro.
