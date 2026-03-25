# MemoriaDB Roadmap

## Overview

This roadmap defines the initial development path for MemoriaDB.

The goal is to move from project bootstrap to a functional architectural foundation before deep subsystem implementation.

---

## Milestone 0 — Project Bootstrap

### Goals

- create repository
- establish directory structure
- set up CMake build
- verify successful compilation
- add initial architecture documents
- create core bootstrap files

### Status

In progress

### Deliverables

- working repository structure
- buildable C++ project
- initial docs in `docs/`
- minimal core module

---

## Milestone 1 — Core Contracts

### Goals

Define the foundational types and contracts used across the system.

### Planned Items

- `RecordId`
- `Timestamp`
- `StatusCode`
- `Status`
- `Modality`
- `MemoryRecord`
- `QueryRequest`
- `QueryResult`
- `QueryResponse`

### Outcome

A stable core interface that later subsystems can depend on.

---

## Milestone 2 — Query Model

### Goals

Define the types of queries MemoriaDB supports and how those queries are represented.

### Planned Items

- semantic query representation
- metadata filters
- temporal filters
- relation constraints
- query modes
- top-k request model

### Outcome

A clear logical query representation that can drive planner and executor development.

---

## Milestone 3 — Storage Abstractions

### Goals

Define clean interfaces for the major storage and index subsystems.

### Planned Items

- record store abstraction
- vector index abstraction
- metadata index abstraction
- temporal index abstraction
- graph store abstraction
- blob store abstraction

### Outcome

Stable subsystem boundaries without committing too early to specific implementations.

---

## Milestone 4 — Execution Engine Skeleton

### Goals

Build the high-level execution model for handling queries.

### Planned Items

- planner skeleton
- execution pipeline skeleton
- operator abstraction
- result merge flow
- ranking hook points

### Outcome

A framework for routing queries to the right subsystems.

---

## Milestone 5 — Baseline Vector Search

### Goals

Implement the first semantic retrieval path.

### Planned Items

- embedding storage
- simple vector scan or baseline vector index
- top-k retrieval
- semantic query execution flow

### Outcome

The system can answer basic semantic retrieval queries end-to-end.

---

## Milestone 6 — Hybrid Retrieval

### Goals

Expand beyond semantic search into richer query execution.

### Planned Items

- metadata filtering
- temporal filtering
- graph expansion
- hybrid ranking flow

### Outcome

The system can answer vector + filter + relation queries.

---

## Milestone 7 — Phase 1 Hardware Awareness

### Goals

Add baseline hardware-aware behavior suitable for the first phase.

### Planned Items

- multithreading
- cache-friendly layouts
- basic batching
- low-overhead execution improvements

### Outcome

A stronger single-node baseline with meaningful performance improvements.

---

## Milestone 8 — Phase 2 Optimization

### Goals

Add portable hardware-aware performance optimization.

### Planned Items

- SIMD kernels
- improved batching
- prefetch-aware execution
- improved scheduler behavior
- better memory layout tuning

### Outcome

A significantly faster CPU implementation without changing the logical system.

---

## Milestone 9 — Phase 3 Acceleration

### Goals

Add machine-specific optimization paths.

### Planned Items

- NUMA-aware execution
- thread pinning
- GPU-assisted vector processing
- machine-tuned execution parameters

### Outcome

The system can better exploit advanced hardware environments.

---

## Long-Term Goals

Potential long-term goals include:

- advanced persistence engine
- adaptive query optimizer
- cost-based planning
- distributed architecture
- multimodal production pipelines
- more advanced compression and caching

---

## Immediate Next Focus

The immediate focus should be:

1. finish bootstrap cleanly
2. add architecture docs
3. define core contracts
4. define query model
5. only then move toward storage abstractions

This keeps the project architecture-first rather than implementation-chaotic.