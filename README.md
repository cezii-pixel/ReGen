# ReGen Engine

ReGen is a cross-platform engine project targeting desktop and mobile. The selected strategy is a **Godot-based fork with independently developed ReGen systems**, integrated incrementally rather than replacing mature upstream systems prematurely.

> **Status: bootstrap stage.** This commit establishes the repository structure and a small, buildable C++ core. It is not yet a complete engine, editor, renderer, or Godot fork.

## Targets

- Desktop: Windows and Linux
- Mobile: Android and iOS
- Languages: C++ for engine code; Rust may be introduced for isolated modules where it provides a measurable benefit.
- Build system: CMake for ReGen-owned standalone modules; Godot's upstream build system remains authoritative for the engine fork.

## Repository map

- `regen/core`: ReGen-owned core primitives, including version metadata, generation-safe entity handles, dense component storage, and the integrated `World` ECS facade
- `docs`: architecture, roadmap, and contribution policy
- `tests`: automated tests
- `upstream`: upstream pinning and patch metadata (source import is pending)

## Build the current core

Requires CMake 3.20+ and a C++20 compiler.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build --output-on-failure
```

The current tests validate version metadata, generation-safe entity lifecycle, dense component storage, World-level component cleanup, fixed-pool job scheduling, deterministic ECS system scheduling, and typed resource caching. `JobScheduler` provides futures, an idle barrier, exception propagation, and draining shutdown. `ResourceManager` supports configurable estimated CPU/GPU cache budgets, cache byte/high-water statistics, and diagnostics for outstanding shared-pointer owners. Memory values are caller-supplied estimates, not hardware GPU telemetry; outstanding references are not proof of leaks. Full serialization and ECS system scheduling are not implemented yet.

## Upstream policy

Godot is the selected foundation candidate. Before importing it, the project must pin an exact upstream release/commit, preserve its MIT license and third-party notices, establish an upstream-sync branch, and document every ReGen patch. No upstream source is claimed to be present yet.

See [Architecture](docs/ARCHITECTURE.md), [Roadmap](docs/ROADMAP.md), and [Third-party notices](THIRD_PARTY_NOTICES.md).
