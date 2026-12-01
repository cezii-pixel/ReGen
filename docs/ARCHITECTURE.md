# ReGen Architecture

## Foundation decision

ReGen follows a fork-and-extend strategy using Godot as the upstream engine foundation. ReGen-owned systems are developed as explicit modules and integrated in small, reviewable steps. Existing upstream implementations remain in place until a replacement has feature parity appropriate to its target and passes regression and performance tests.

## Layer model

1. **Upstream engine layer**: scene/object model, resource loading, platform abstraction, rendering device, editor baseline, export pipeline.
2. **ReGen core**: engine lifecycle, ECS experiments, job scheduling, memory/resource instrumentation, diagnostics.
3. **Runtime systems**: renderer extensions, physics, animation, world simulation, AI, audio, networking, VFX, scripting.
4. **Tools and editor**: import pipeline, material/world/animation tools, profiler, project management.
5. **Platform layer**: Windows, Linux, Android, iOS, subject to upstream and toolchain support.

## Current standalone ECS prototype

`regen/core` currently provides a generation-checked `EntityRegistry`, a dense `ComponentPool<T>`, and a `World` facade that owns component pools and removes an entity's components before invalidating its handle. Component pools use swap-and-pop removal and require component types to be nothrow move-assignable. `JobScheduler` provides a fixed worker pool, future-based task submission, an idle barrier, exception propagation through futures, and a draining shutdown. The ECS prototype is not yet a query/view or serialization layer, and is not a replacement for Godot's SceneTree. `SystemScheduler` adds deterministic main-thread phases, stable priority ordering, same-phase dependencies, and cycle detection. It deliberately does not execute systems in parallel because `World` is not thread-safe. `ResourceManager` is a thread-safe typed cache with shared ownership, lazy factory loading, explicit eviction, and handles that remain valid after eviction. It exposes hit, miss, entry, estimated cached CPU/GPU byte, high-water, and budget-rejection counters. Optional per-resource estimates are checked against configurable cache budgets. External shared-pointer references can be listed for diagnostics; these are not proof of leaks, and the byte estimates are not hardware GPU telemetry.

## Module boundaries

- Core must not depend on rendering, audio, or gameplay modules.
- Runtime modules communicate through documented interfaces and explicit ownership rules.
- Platform-specific code stays behind platform abstractions.
- Experimental systems remain opt-in until their compatibility and performance are measured.

## Rendering tiers

- **Mobile baseline**: forward rendering, baked lighting options, conservative shadowing, LOD, instancing, texture compression, dynamic resolution.
- **Enhanced mobile**: selective real-time shadows, screen-space effects, and scalable post-processing.
- **Desktop advanced**: higher-cost GI, volumetrics, advanced reflections, and hardware ray tracing only where supported.

These are targets, not implemented feature claims. Nanite/Lumen-class functionality is not claimed.

## Upstream integration gates

Before importing or updating Godot:
- pin an exact tag and commit SHA;
- record license and third-party notices;
- build the unmodified upstream baseline on supported CI runners;
- apply ReGen patches in isolated commits;
- run upstream and ReGen regression suites;
- document merge conflicts and compatibility decisions.
