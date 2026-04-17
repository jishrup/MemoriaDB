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

### Phase 1.5 — Durable Storage (Next)

- Append-only file storage  
- Segment-based disk layout  
- Manifest and segment lifecycle  
- Startup rebuild of in-memory indexes  
- Restart-safe persistence  

---

### Phase 2 — Performance & Storage Optimization

- SIMD vector computation  
- Cache-aware data layout  
- Basic compaction and segment merge  
- Version pruning and retention policies  
- Improved filtering and execution pipeline  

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
  core/        - Record models and validation  
  storage/     - In-memory and future file-based storage  
  query/       - Query contracts and execution  
  index/       - Future indexing structures  
  execution/   - Execution engine (future separation)  
  utils/       - Utilities  

tests/         - Unit tests (optional build)  
benchmarks/    - Performance benchmarks (optional build)  
docs/          - Architecture and design documents  

---

## Build Instructions

MemoriaDB uses CMake.

### 1. Build Core Library Only

cmake -S . -B build  
cmake --build build  

---

### 2. Build with Tests

cmake -S . -B build -DMEMORIADB_BUILD_TESTS=ON  
cmake --build build  
ctest --test-dir build  

---

### 3. Build with Benchmarks

cmake -S . -B build -DMEMORIADB_BUILD_BENCHMARKS=ON  
cmake --build build  

Run benchmarks:

./build/benchmarks/vector_scan_benchmark  
./build/benchmarks/query_engine_benchmark  

---

### 4. Build with Tests and Benchmarks

cmake -S . -B build -DMEMORIADB_BUILD_TESTS=ON -DMEMORIADB_BUILD_BENCHMARKS=ON  
cmake --build build  

---

### 5. Recommended Separate Build Directories

cmake -S . -B build  
cmake -S . -B build-tests -DMEMORIADB_BUILD_TESTS=ON  
cmake -S . -B build-bench -DMEMORIADB_BUILD_BENCHMARKS=ON  

---

## Current Status

- Phase 1 complete  
- Benchmarks and tests in place  
- Phase 1.5 (persistent storage) in progress  

---

## Vision

MemoriaDB aims to become a next-generation AI-native memory database capable of powering:

- AI Agents  
- Retrieval-Augmented Generation (RAG) systems  
- AI Assistants  
- Long-term contextual memory  
- Multimodal retrieval systems  

---

## Tech Stack

- C++ (core engine)  
- CMake build system  
- GoogleTest (testing)  
- Google Benchmark (performance)  

Future:

- SIMD optimizations  
- Multithreading  
- Hardware-aware indexing  
- ANN vector search  
- Graph-based retrieval  

---

## License

Currently private. Planned to open source in future.