# MemoriaDB
MemoriaDB is a hardware-aware, multimodal AI memory database designed for fast semantic retrieval, hybrid queries, and long-term contextual memory for AI systems.

---

## Goals
- Multimodal memory storage
- Hardware-aware retrieval
- Hybrid search (vector + metadata + relationships)
- Long-term AI memory
- High-performance C++ core

---

## Architecture Overview
MemoriaDB is built around the following core components:

- Memory Record Model (Content + Embeddings + Relationships)
- Query Engine (validation + filtering + retrieval)
- Execution Pipeline (vector scan + hybrid filtering)
- Storage Layer (append-only design)
- Future Hardware-aware Indexes

---

## Development Phases

### Phase 1 — Core System (Completed)
- General-purpose architecture
- In-memory append-only storage (reference implementation)
- Content-backed embedding retrieval
- Exact vector search (baseline)
- Metadata, modality, and time filtering
- Query execution engine
- Unit tests and benchmarks

---

### Phase 1.5 — Durable Storage (Completed)
- Append-only file storage
- Segment-based disk layout
- Startup rebuild of in-memory indexes
- Restart-safe persistence
- Tenant-level physical partitioning
- Buffered append write path

---

### Phase 2 — Performance & Storage Optimization
- SIMD vector computation
- Cache-aware data layout
- Basic compaction and segment merge
- Version pruning and retention policies
- Improved filtering and execution pipeline
- Write batching and reduced syscall overhead

---

### Phase 3 — Hardware-aware Acceleration
- NUMA-aware execution
- GPU acceleration
- Advanced scheduling
- Machine-specific tuning
- Distributed execution (future)

---

## Project Structure
src/
  api/          - Public read/write APIs
  core/         - Record models, types, status, and validation
  storage/      - In-memory and file-backed storage implementations
  query/        - Query contracts and execution
  index/        - Future indexing structures
  execution/    - Future execution engine separation
  utils/        - Utilities

tests/          - Unit and integration tests
benchmarks/     - Performance benchmarks
docs/           - Architecture and design documents

---

## Build Instructions

MemoriaDB uses a single build directory.

### Build Core
cmake -S . -B build
cmake --build build -j

### Build with Tests

cmake -S . -B build \
  -DMEMORIADB_BUILD_TESTS=ON

cmake --build build -j

ctest --test-dir build --output-on-failure

### Build with Benchmarks

cmake -S . -B build \
  -DCMAKE_BUILD_TYPE=Release \
  -DMEMORIADB_BUILD_BENCHMARKS=ON

cmake --build build -j

### Build with Tests and Benchmarks

cmake -S . -B build \
  -DCMAKE_BUILD_TYPE=Release \
  -DMEMORIADB_BUILD_TESTS=ON \
  -DMEMORIADB_BUILD_BENCHMARKS=ON

cmake --build build -j

ctest --test-dir build --output-on-failure

### Run Vector Scan Benchmark

./build/benchmarks/vector_scan_benchmark

### Run Query Engine Benchmark

./build/benchmarks/query_engine_benchmark

---

## Running Benchmarks
./build/benchmarks/vector_scan_benchmark
./build/benchmarks/query_engine_benchmark
./build/benchmarks/file_backed_query_engine_benchmark
./build/benchmarks/file_backed_write_benchmark
./build/benchmarks/storage_mode_end_to_end_benchmark

---

## Phase 1 Query Benchmark (In-Memory)

This benchmark measures pure query performance after data is already loaded in memory.

| Records | Dimension | Time     |
|---------|-----------|----------|
| 10K     | 128       | ~4.9 ms  |
| 10K     | 512       | ~13.2 ms |

### Baseline (Vector Scan Only)

| Records | Dimension | Time     |
|---------|-----------|----------|
| 10K     | 128       | ~0.98 ms |
| 10K     | 512       | ~4.7 ms  |

### Key Insight

- Query engine adds ~3–5x overhead over raw vector scan
- This includes filtering, scoring, and result construction
- This is the true baseline for query performance

---

## Phase 1.5 End-to-End Benchmark (Write → Query)

### End-to-End Write to Query
| Mode                              | 10K / 128 | 10K / 512 |
|-----------------------------------|-----------|-----------|
| InMemory                          | ~14 ms    | ~25 ms    |
| FileBacked, flush_on_append=true  | ~121 ms   | ~206 ms   |
| FileBacked, flush_on_append=false | ~67 ms    | ~158 ms   |
| FileBacked + Restart              | ~117 ms   | ~276 ms   |

---

## Key Observations
- Query latency is close to in-memory after reload.
- Disk does not directly affect query performance after indexes are rebuilt.
- Write path dominates file-backed end-to-end latency.
- `flush_on_append=true` causes heavy slowdown due to per-record flush behavior.
- Buffered append improves performance significantly.

---

## Current Status
- Phase 1 complete
- Phase 1.5 complete
- Tests passing
- Benchmarks validated
- Phase 2 ready for performance optimization

---

## Vision

MemoriaDB aims to become a next-generation AI-native memory database for:
- AI Agents
- RAG systems
- AI Assistants
- Long-term contextual memory
- Multimodal retrieval systems

---

## Tech Stack
- C++
- CMake
- GoogleTest
- Google Benchmark

---

## License
Private for now. Planned to open source later.