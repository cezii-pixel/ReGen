# ReGen Roadmap

This roadmap is a sequence of engineering gates, not a promise of feature completeness by a fixed date.

## Stage 0: Repository and build foundation
- [x] Establish repository and license file
- [x] Add standalone C++20 core smoke test
- [ ] Pin Godot upstream tag and commit
- [ ] Import upstream source and establish upstream-sync workflow
- [ ] Build upstream baseline on desktop and Android CI

## Stage 1: Core runtime
- [ ] Engine lifecycle and module registry
- [x] Job scheduler prototype (fixed worker pool, futures, idle barrier, draining shutdown, exception propagation; Ubuntu and Windows CI passed)
- [x] Resource manager prototype (typed thread-safe cache, shared ownership, lazy factory loading, explicit eviction; Ubuntu and Windows CI passed)
- [x] Basic resource cache diagnostics (hit, miss, entry counters)
- [x] Estimated CPU/GPU cache byte budgets, high-water usage stats, and external shared-reference diagnostics (not hardware telemetry or proof of leaks)
- [x] Entity handle and lifecycle prototype with stale-handle test
- [x] Dense component pool prototype with generation-aware lookup
- [x] Registry-level component ownership and automatic component cleanup tests
- [ ] Serialization
- [x] Deterministic sequential ECS system scheduler with phases, priorities, dependency ordering, cycle detection, and mutation guards (parallel World mutation remains out of scope)

## Stage 2: Rendering
- [ ] Baseline PBR material workflow
- [ ] Lighting, shadows, LOD, culling, and instancing
- [ ] Scalable post-processing
- [ ] GPU/CPU profiling and image regression tests

## Stage 3: Simulation and animation
- [ ] Physics integration and regression suite
- [ ] Skeletal animation, blending, and IK extensions
- [ ] Cloth/ragdoll experiments behind feature flags

## Stage 4: World systems
- [ ] Terrain and streaming
- [ ] Vegetation and biome tooling
- [ ] Water, weather, and atmosphere
- [ ] Memory and thermal budgets for mobile

## Stage 5: AI, audio, and networking
- [ ] Navigation and behavior tools
- [ ] Spatial audio and environmental effects
- [ ] Replication, RPC, and network test harness

## Stage 6: Editor and release engineering
- [ ] ReGen project/editor workflows
- [ ] Asset import and validation pipeline
- [ ] Reproducible builds, packaging, documentation, and release QA

A stage is complete only when its acceptance tests, documentation, and platform results are available.
