# MemoriaDB Storage Model

## Overview

MemoriaDB uses an append-only storage architecture designed for:

- Fast writes
- Versioning support
- High throughput ingestion
- Hardware-aware layout
- Efficient vector retrieval

Phase 1 introduced an in-memory append-only reference implementation.

Phase 1.5 introduces durable append-only file storage using a segment-based layout with tenant-level physical partitioning.

Phase 2 introduces compaction, segment merging, and cache-aware layout optimizations.

Phase 3 introduces advanced lifecycle management and hardware-aware storage execution.

The storage system is designed to evolve across phases while keeping logical contracts stable.

---

## Storage Design Principles

MemoriaDB storage follows these principles:

- Append-only writes
- Immutable segments
- Sequential disk access
- Logical and physical separation
- Tenant-level physical isolation
- Config-driven storage behavior
- Hardware-aware storage evolution

---

## Storage Components

MemoriaDB storage consists of:

- Content Store
- Embedding Store
- Metadata Store
- Relationship Store
- Index Store

---

## Storage Isolation Model

### Physical Isolation

Phase 1.5 locks tenant-level physical isolation.

Data is physically partitioned by tenant.

Example directory layout:

    data/
      tenant_<tenant_id>/
        content_segment_000001.mem
        embedding_segment_000001.mem
        relationship_segment_000001.mem

This ensures that one tenant’s persistent data does not share segment files with another tenant.

### Logical Isolation

Within each tenant partition, the following remain logical isolation dimensions:

- app_id
- agent_id
- user_id
- session_id

This means:

- tenant isolation is physical
- app / agent / user / session isolation remains logical within tenant

This is the locked Phase 1.5 design.

---

## Storage Configuration

Storage behavior is configurable from the beginning.

A file-backed store is expected to use a configuration object similar to:

    FileStoreConfig
    {
        max_segment_size_bytes
        write_buffer_size_bytes
        flush_on_append
        fsync_on_append
    }

Recommended Phase 1.5 defaults:

- max_segment_size_bytes = 64 MB
- write_buffer_size_bytes = 64 KB
- flush_on_append = true
- fsync_on_append = false

This allows the storage system to be tuned without changing architecture or interfaces.

---

## Content Store

The content store holds ContentRecord data.

### Stored Data

- ContentRecord
- Text content
- Metadata
- Version information
- Provenance
- Blob references

### Storage Structure

A content segment contains serialized ContentRecord entries.

Conceptually:

    ContentSegment
    {
        segment_id
        records[]
        created_at
    }

Content segments are append-only.

New content is appended to the active segment.

When a segment reaches the configured size threshold:

- the segment becomes immutable
- a new active segment is created

---

## Embedding Store

Embedding store holds vector embeddings.

### Stored Data

- EmbeddingRecord
- Vectors
- Embedding metadata
- Content references

### Storage Structure

Conceptually:

    EmbeddingSegment
    {
        segment_id
        vectors[]
        metadata[]
    }

Embedding segments are append-only.

New embeddings are appended sequentially.

---

## Metadata Store

Metadata store holds structured attributes.

Examples:

- Tags
- Source
- Type
- Custom attributes

Metadata may be stored:

- Inline with content
- Through separate metadata indexing in later phases

Phase 1 and Phase 1.5 keep metadata handling simple and functional.

---

## Relationship Store

Stores relationships between content.

Conceptually:

    RelationshipSegment
    {
        relationships[]
    }

Relationships are append-only.

---

## Index Store

Indexes accelerate retrieval.

Phase 1 and Phase 1.5 primarily rely on rebuilt in-memory indexes.

Examples:

- content_id lookup
- embedding_id lookup
- content-to-embeddings map
- latest external object mapping
- relationship source map
- relationship target map

Later indexes may include:

- graph index
- hybrid index
- ANN/vector index
- advanced metadata index

---

## Append-Only Architecture

Append-only storage provides:

- Fast writes
- Sequential disk access
- Versioning support
- Crash safety
- Simple concurrency model
- Future compaction compatibility

MemoriaDB does not overwrite stored records in place.

New versions are appended as new records.

---

## Segment Model

MemoriaDB uses segment-based storage.

Segment lifecycle:

- Active Segment
- Full Segment
- Immutable Segment
- Compaction in later phases

Phase 1.5 includes:

- Active writable segment
- Immutable sealed segments
- Startup scan and rebuild

Phase 1.5 does not include compaction.

---

## Segment Types

- Content Segment
- Embedding Segment
- Metadata representation inline for now
- Relationship Segment

---

## Phase 1 Storage Design

### Phase 1 Goals

- Append-only in-memory storage
- Logical segment abstraction
- Exact vector scan
- Flat vector search
- Basic metadata filtering

### Phase 1 Storage Structure

Phase 1 is not durable storage.

It provides:

- append-only in-memory content storage
- append-only in-memory embedding storage
- append-only in-memory relationship storage
- exact retrieval baseline

---

## Phase 1.5 Storage Design

### Phase 1.5 Goals

- Durable append-only file storage
- Tenant-level physical partitioning
- Buffered append writes
- Startup rebuild of in-memory indexes
- Restart-safe persistence

### Phase 1.5 Storage Structure

For each tenant:

- active content segment
- active embedding segment
- active relationship segment
- immutable older segments

Segments rotate based on size threshold, not entry count.

---

## Write Model

- Validate request
- Serialize record
- Append to in-memory write buffer
- Flush based on config
- Update in-memory indexes
- Return success

Phase 1.5 uses buffered append writes.

### Observed Behavior (Benchmarks)

- flush_on_append = true introduces syscall per record
- This significantly reduces write throughput
- End-to-end latency increases ~8–10x vs in-memory
- Buffered append (flush disabled) improves performance ~2x

### Key Insight

Write path dominates performance in Phase 1.5.

Query path remains efficient due to in-memory index rebuild.

### Design Intent

Phase 1.5 prioritizes:

- correctness
- durability
- simplicity

over write throughput.

Write batching and optimization are deferred to Phase 2.

---

## Read Model

Read flow:

- Query enters system
- In-memory indexes identify candidates
- Required data is resolved from memory or file-backed state
- File reads rely on OS page cache
- Results are returned

Phase 1.5 does not introduce a custom buffer pool or page replacement policy.

Read buffering is delegated to the operating system page cache.

This is the locked Phase 1.5 policy.

---

## Buffering Policy

### Write Buffering

Phase 1.5 uses buffered append writes.

This means:

- individual records are serialized
- bytes are appended to a write buffer
- the buffer is flushed according to configuration

This reduces small syscall-heavy write behavior.

### Read Buffering

Phase 1.5 relies on OS page cache for file-backed reads.

No custom buffer replacement policy is introduced yet.

This keeps the persistent baseline simple and avoids premature buffer-manager complexity.

Future phases may introduce a dedicated buffer manager if needed.

---

## Compaction Model

Phase 1:

- No compaction required

Phase 1.5:

- No compaction yet
- Old versions remain on disk
- Sealed segments accumulate

Phase 2:

- Basic compaction
- Segment merging
- Stale version removal
- Retention and pruning policies

Phase 3:

- Advanced compaction
- Lifecycle-aware cleanup
- Hardware-aware scheduling

---

## Storage Versioning

Append-only storage naturally supports versioning.

New version = new record

Old version retained

Updates create new records rather than overwriting previous ones.

### Transaction Compatibility

MemoriaDB’s append-only storage model is compatible with transactional versioning.

Phase 1.5 supports versioned updates through append-only writes.

Full transactional semantics such as MVCC and snapshot isolation are not implemented in Phase 1.5, but the design remains compatible with future extensions.

Future phases may introduce:

- Version visibility rules
- Transaction timestamps
- Isolation guarantees
- Concurrent write handling

---

## Storage Lifecycle

Active Segment  
→ Immutable Segment  
→ Compaction  
→ Archive

Only the first two stages are active in Phase 1.5.

---

## Hardware-Aware Storage

Phase 1:

- Basic locality awareness
- In-memory baseline

Phase 1.5:

- Sequential append writes
- Buffered write path
- OS page cache read path
- Config-driven segment sizing

Phase 2:

- Cache-friendly layout
- SIMD-friendly vector layout
- Better scan locality

Phase 3:

- NUMA-aware placement
- Machine-specific tuning
- GPU-aware storage optimizations

---

## Storage Summary

MemoriaDB storage is:

- Append-only
- Segment-based
- Tenant-isolated
- Config-driven
- Version-friendly
- Hardware-aware
- Multimodal-ready

Storage evolves across phases while logical contracts remain stable.