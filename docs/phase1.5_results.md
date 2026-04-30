# MemoriaDB Phase 1.5 Results

## Overview

Phase 1.5 extends MemoriaDB from an in-memory system to a durable, append-only file-backed storage engine.

The goal of this phase was:

- Introduce persistent storage
- Ensure restart safety
- Maintain query performance
- Establish baseline performance characteristics for disk-backed operation

This document presents benchmark results comparing:

- Phase 1 (InMemory)
- Phase 1.5 (FileBacked)

---

## Test Configuration

- Machine: MacBook Pro (8 cores)
- Build: Release
- Dataset sizes:
  - 1K records
  - 10K records
- Embedding dimensions:
  - 128
  - 512

---

## Benchmarks Included

### 1. Vector Scan Benchmark (Baseline)

Measures raw vector similarity computation.

| Records | Dimension | Time     |
|---------|-----------|----------|
| 10K     | 128       | ~0.98 ms |
| 10K     | 512       | ~4.7 ms  |

---

### 2. Query Engine Benchmark (InMemory - Phase 1)

Measures search performance after data is loaded in memory.

| Records | Dimension | Time     |
|---------|-----------|----------|
| 10K     | 128       | ~4.9 ms  |
| 10K     | 512       | ~13.2 ms |

---

### 3. File-Backed Query Benchmark (Phase 1.5)

Measures search after restart (disk → rebuild → query).

| Records | Dimension | Time     |
|---------|-----------|----------|
| 10K     | 128       | ~4.9 ms  |
| 10K     | 512       | ~15.9 ms |

---

### Key Observation

Query performance is **nearly identical** to in-memory after reload.

This validates the design:

disk → rebuild → in-memory index → query

---

## 4. File-Backed Write Benchmark

Measures cost of persisting records to disk.

### With flush_on_append = true

| Dimension | Time per record |
|-----------|-----------------|
| 128       | ~9.7 µs         |
| 512       | ~26.7 µs        |

---

### Key Observation

- Write performance is significantly impacted by per-record flush
- Each append introduces syscall overhead

---

## 5. End-to-End Benchmark (Write → Query)

This benchmark represents real user flow:

insert → store → query → result

---

### InMemory (Phase 1)

| Records | Dimension | Time   |
|---------|-----------|--------|
| 10K     | 128       | ~14 ms |
| 10K     | 512       | ~25 ms |

---

### FileBacked (flush_on_append = true)

| Records | Dimension | Time    |
|---------|-----------|---------|
| 10K     | 128       | ~121 ms |
| 10K     | 512       | ~206 ms |

---

### FileBacked (flush_on_append = false)

| Records | Dimension | Time    |
|---------|-----------|---------|
| 10K     | 128       | ~67 ms  |
| 10K     | 512       | ~158 ms |

---

### FileBacked + Restart

| Records | Dimension | Time    |
|---------|-----------|---------|
| 10K     | 128       | ~117 ms |
| 10K     | 512       | ~276 ms |

---

## Summary Table

| Mode                     | 10K / 128 | Relative |
|--------------------------|-----------|----------|
| InMemory                 | ~14 ms    | 1x       |
| FileBacked (flush=true)  | ~121 ms   | ~8.5x    |
| FileBacked (flush=false) | ~67 ms    | ~4.7x    |
| FileBacked Restart       | ~117 ms   | ~8x      |

---

## Key Findings

### 1. Query Performance is Stable

- Query latency remains close to in-memory after reload
- Disk does not directly impact query execution
- Query path is not the bottleneck

---

### 2. Write Path is the Bottleneck

- File-backed performance is dominated by write cost
- flush_on_append introduces syscall per record
- This significantly reduces throughput

---

### 3. Buffered Writes Improve Performance

- Disabling flush improves performance ~2x
- Write batching is required for further improvement

---

### 4. Restart Cost is Expected

- Restart requires full scan + index rebuild
- Cost grows linearly with dataset size
- This is expected for append-only systems

---

## Design Validation

Phase 1.5 validates the architectural approach:

- Separation of content and embeddings
- Append-only storage model
- In-memory query execution after rebuild

The system behaves as intended.

---

## Limitations

- Write path not optimized
- No batching or coalescing
- No compaction
- No checkpointing
- Full rebuild required on restart

---

## Conclusion

Phase 1.5 successfully transforms MemoriaDB into a durable system.

The system now:

- Persists data reliably
- Recovers state after restart
- Maintains query performance
- Provides measurable performance characteristics

---

## Next Steps (Phase 2)

Focus areas:

- Buffered append writer
- Write batching
- Reduced syscall overhead
- Cache-aware execution
- SIMD vector optimization
- Partial index rebuild / checkpointing

---

## Final Takeaway

Phase 1.5 completes the transition from:

in-memory prototype → persistent storage engine

and establishes the foundation for performance optimization in Phase 2.