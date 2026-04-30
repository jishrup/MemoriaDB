# MemoriaDB Segment File Format

## Overview

This document defines the Phase 1.5 on-disk segment format for MemoriaDB.

Phase 1 established:

- Stable logical architecture
- Append-only logical storage model
- In-memory append-only reference implementation
- Working retrieval and benchmarking pipeline

Phase 1.5 introduces:

- Durable append-only file storage
- Segment-based disk layout
- Restart-safe persistence
- Startup rebuild of in-memory indexes

This document locks the initial persistent storage format before implementation.

The design goals are:

- Simple
- Durable
- Append-only
- Easy to debug
- Easy to extend
- Compatible with future compaction and hardware-aware optimization

Phase 1.5 intentionally excludes:

- Compaction
- Compression
- SIMD layout optimization
- Background merge scheduling
- Distributed storage

---

## Design Goals

The segment format must support:

- ContentRecord persistence
- EmbeddingRecord persistence
- Relationship persistence

While maintaining:

- Append-only writes
- Sequential disk access
- Restart safety
- Future compaction compatibility

---

## Design Principles

### Append-Only

All writes append new records.  
No in-place updates.

### Logical vs Physical Separation

Logical contracts remain unchanged:

- ContentRecord
- EmbeddingRecord
- Relationship

### Startup Rebuild

Indexes are rebuilt on startup by scanning segment files.

### Simple Lifecycle

Active → Sealed → Loaded on restart

No compaction in Phase 1.5.

### Tenant-Level Partitioning

Phase 1.5 uses tenant-level physical partitioning.

Each tenant has its own segment directory.

This avoids scanning unrelated tenant data and keeps persistent isolation correct from the beginning.

---

## File Types

Content Segment:
content_segment_<id>.mem

Embedding Segment:
embedding_segment_<id>.mem

Relationship Segment:
relationship_segment_<id>.mem

Manifest:
manifest.mem

---

## Directory Layout

Example layout:

    data/
      tenant_<tenant_id>/
        manifest.mem
        content_segment_000001.mem
        content_segment_000002.mem
        embedding_segment_000001.mem
        embedding_segment_000002.mem
        relationship_segment_000001.mem

This layout is locked for Phase 1.5.

Tenant is the physical storage boundary.

App / agent / user / session remain logical filters within tenant.

---

## Segment Lifecycle

Active Segment → Append records  
Full → Mark sealed  
Startup → Scan segments → Rebuild indexes

Segments rotate based on configured size threshold.

---

## File Structure

Each segment file has the structure:

    [FileHeader]
    [RecordEntry 1]
    [RecordEntry 2]
    ...

---

## File Header

Fields:

- magic_number
- format_version
- segment_type
- segment_id
- created_at
- header_size
- reserved

Example magic:

MEMDBSEG

---

## Record Entry

Each record entry contains:

    [RecordHeader]
    [RecordPayload]

### RecordHeader Fields

- record_type
- record_version
- payload_size
- record_crc
- reserved

---

## Content Payload

Serialized fields:

- content_id
- tenant_id
- app_id
- agent_id
- user_id
- session_id
- external_object_id
- modality
- raw_text
- blob_ref
- metadata
- provenance
- created_at
- updated_at
- valid_from
- valid_to
- version_number
- supersedes_content_id
- importance fields
- access fields

---

## Embedding Payload

Serialized fields:

- embedding_id
- content_id
- embedding_space_id
- embedding_model
- dimension
- distance_metric
- modality_projection
- source_field
- vector
- created_at

Vector format:

    dimension
    float[dimension]

---

## Relationship Payload

Serialized fields:

- source_content_id
- target_content_id
- relationship_type
- created_at

---

## Serialization Rules

Strings:

    uint32 length
    bytes

Optional Fields:

    uint8 present_flag
    [value if present]

Maps:

    uint32 count
    (key, value) pairs

These rules are intentionally simple and stable for Phase 1.5.

---

## Manifest Format

The manifest stores:

- format_version
- segment lists
- active segment ids

Each segment entry stores:

- segment_id
- file_name
- sealed_flag
- created_at

Each tenant directory owns its own manifest.

---

## Rotation Policy

Segments rotate when:

current_size + next_record_size > max_segment_size_bytes

This is a size-based policy.

There is no fixed “entries per file” rule.

This is intentional because record sizes vary.

Recommended Phase 1.5 default:

- max_segment_size_bytes = 64 MB

---

## Write Behavior

Phase 1.5 uses buffered append writes.

Write flow:

- validate record
- serialize record
- append to write buffer
- flush based on config
- optionally fsync based on config
- update in-memory indexes
- return success

Recommended Phase 1.5 default:

- write_buffer_size_bytes = 64 KB

This is the locked write behavior.

---

## Read Behavior

Phase 1.5 uses OS page cache for file-backed reads.

Read flow:

- identify candidate data using in-memory indexes
- read required bytes through normal file IO
- rely on OS page cache for caching

No custom buffer manager is introduced in Phase 1.5.

This is the locked read behavior.

---

## Durability

Minimum:

- append write
- flush buffer

Optional:

- fsync

Durability behavior is controlled through config:

- flush_on_append
- fsync_on_append

Recommended defaults:

- flush_on_append = true
- fsync_on_append = false

---

## Performance Note

While flush_on_append improves durability guarantees, it introduces high write latency due to syscall per record.

Observed behavior:

- flush_on_append = true → significantly slower writes
- flush_on_append = false → improved throughput (~2x)

This tradeoff is intentional and exposed through configuration.

Phase 1.5 prioritizes correctness and durability over throughput.

Phase 2 will introduce:

- write batching
- reduced syscall frequency
- improved buffered append behavior

---

## Corruption Handling

On corruption:

- stop reading at the invalid record
- ignore trailing data

This provides simple and practical append-only recovery behavior for Phase 1.5.

---

## Startup Rebuild

On startup, the system rebuilds in-memory indexes by scanning segment files.

Content:

- content_id map
- latest external mapping

Embedding:

- embedding_id map
- content → embeddings

Relationship:

- source map
- target map

Startup rebuild is a core part of the Phase 1.5 design.

---

## Versioning

Updates create new records.  
Old records remain until Phase 2 compaction.

Versioned updates are append-only.

No in-place overwrite is allowed.

---

## Compaction (Later)

Not in Phase 1.5.

Phase 2 introduces:

- segment merge
- stale data removal
- retention and pruning policies

---

## Hardware Awareness

Phase 1.5 is not optimized.

Later phases improve:

- cache layout
- SIMD
- NUMA
- GPU

This format is deliberately simple so it can evolve cleanly.

---

## Implementation Order

1. file format utilities
2. content store
3. embedding store
4. relationship store
5. manifest
6. startup rebuild
7. tests
8. benchmarks

---

## Summary

Phase 1.5 introduces:

- durable append-only storage
- segment-based design
- tenant-level physical isolation
- config-driven write buffering
- OS page-cache-based reads
- restart safety
- index rebuild

This transforms MemoriaDB from:

in-memory system → real database

while keeping architecture stable and ready for Phase 2 optimization.