# MemoriaDB Storage Model

## Overview

MemoriaDB uses an append only storage architecture designed for:

- Fast writes
- Versioning support
- High throughput ingestion
- Hardware aware layout
- Efficient vector retrieval

Phase 1 introduces an in memory append only reference implementation.

Phase 1.5 introduces durable append only file storage using segment based layout.

Phase 2 introduces compaction, segment merging, and cache aware layout optimizations.

Phase 3 introduces advanced lifecycle management and hardware aware storage execution.

The storage system is designed to evolve across phases while keeping logical contracts stable.

---

# Storage Design Principles

MemoriaDB storage follows these principles:

Append only writes  
Immutable segments  
Sequential disk access  
Cache friendly layout  
Separation of logical and physical layout  
Hardware aware storage evolution  

---

# Storage Components

MemoriaDB storage consists of:

- Content Store
- Embedding Store
- Metadata Store
- Relationship Store
- Index Store

---

# Content Store

The content store holds ContentRecord data.

## Stored Data

- ContentRecord
- Text content
- Metadata
- Version information
- Provenance
- Blob references

## Storage Structure

```
ContentSegment
{
    segment_id
    records[]
    created_at
}
```

Content segments are append only.

New content is appended to active segment.

When segment reaches threshold:

- Segment becomes immutable
- New segment is created

---

# Embedding Store

Embedding store holds vector embeddings.

## Stored Data

- EmbeddingRecord
- Vectors
- Embedding metadata
- Content references

## Storage Structure

```
EmbeddingSegment
{
    segment_id
    vectors[]
    metadata[]
}
```

Embedding segments are append only.

New embeddings appended sequentially.

---

# Metadata Store

Metadata store holds structured attributes.

Examples:

- Tags
- Source
- Type
- Custom attributes

Metadata may be stored:

- Inline
- Separate metadata index

---

# Relationship Store

Stores relationships between content.

## Structure

```
RelationshipSegment
{
    relationships[]
}
```

Relationships are append only.

---

# Index Store

Indexes accelerate retrieval.

Phase 1 indexes:

- Vector index
- Metadata index
- Temporal index

Later indexes:

- Graph index
- Hybrid index

---

# Append Only Architecture

Append only storage provides:

Fast writes  
Sequential disk access  
Versioning support  
Crash safety  
Simple concurrency  

---

# Segment Model

MemoriaDB uses segment based storage.

Segment lifecycle:

Active Segment  
↓  
Full  
↓  
Immutable Segment  
↓  
Compaction  

---

# Segment Types

Content Segment  
Embedding Segment  
Metadata Segment  
Relationship Segment  

---

# Phase 1 Storage Design

## Phase 1 Goals

- Append only in-memory storage
- Logical segment abstraction
- Exact vector scan
- Flat vector search
- Basic metadata filtering

## Phase 1 Storage Structure

Active content segment  
Active embedding segment  
Immutable segments  

---

# Phase 2 Storage Optimization

Phase 2 introduces:

- Cache aware layout
- SIMD friendly vector layout
- Compaction
- Segment merging

## Phase 2 Improvements

- Reduced memory overhead
- Faster scan
- Better locality

---

# Phase 3 Storage Optimization

Phase 3 introduces:

- NUMA aware layout
- Machine specific tuning
- GPU aware vector storage

---

# Memory Layout

Vector layout:

```
[vector1]
[vector2]
[vector3]
...
```

Phase 2 layout:

Cache aligned vectors

SIMD friendly layout

---

# Storage Write Path

Write Flow

Write request  
↓  
Append to active segment  
↓  
Update indexes  
↓  
Return success  

---

# Storage Read Path

Read Flow

Query  
↓  
Find candidate segments  
↓  
Scan vectors  
↓  
Return candidates  

---

# Compaction Model

Phase 1

No compaction required

Phase 2

Basic compaction

Phase 3

Advanced compaction

---

# Storage Isolation

Storage supports:

Tenant isolation  
Agent isolation  
User isolation  

Isolation fields stored per record.

---

# Storage Versioning

Append only naturally supports versioning.

New version = new record.

Old version retained.

## Transaction Compatibility

MemoriaDB’s append-only storage model is compatible with transactional versioning.

Phase 1.5 supports versioned updates through append-only writes.

Full transactional semantics such as MVCC and snapshot isolation are not implemented in Phase 1.5 but are supported by design.

Future phases may introduce:

- Version visibility rules
- Transaction timestamps
- Isolation guarantees
- Concurrent write handling

---

# Storage Lifecycle

Active Segment  
↓  
Immutable Segment  
↓  
Compaction  
↓  
Archive  

---

# Hardware Aware Storage

Phase 1

Sequential writes  
Basic locality  

Phase 2

Cache friendly layout  
SIMD layout  

Phase 3

NUMA placement  
Machine tuning  

---

# Storage Summary

MemoriaDB storage is:

Append only  
Segment based  
Hardware aware  
Version friendly  
Multimodal ready  

Storage evolves across phases while logical contracts remain stable.