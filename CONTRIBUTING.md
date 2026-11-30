# Contributing

## Development rules

- Keep changes focused and reviewable.
- Do not describe planned systems as implemented.
- Add tests for behavior changes and regression fixes.
- Preserve upstream license headers and third-party notices.
- Avoid platform-specific assumptions in shared core code.
- Record architecture changes as short decision documents in `docs/decisions/`.

## Current standalone core

Use CMake 3.20+ and a C++20 compiler:

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Pull requests

Include purpose, design notes, tests run, target platforms, and known limitations. Do not submit generated build artifacts.
