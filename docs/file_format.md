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
All writes append new records. No in-place updates.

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

---

## File Types

Content Segment: content_segment_<id>.mem

Embedding Segment: embedding_segment_<id>.mem

Relationship Segment: relationship_segment_<id>.mem

Manifest: manifest.mem

---

## Directory Layout

data/
  manifest.mem

  content_segment_000001.mem
  content_segment_000002.mem

  embedding_segment_000001.mem
  embedding_segment_000002.mem

  relationship_segment_000001.mem

---

## Segment Lifecycle

Active Segment → Append records  
Full → Mark sealed  
Startup → Scan segments → Rebuild indexes  

---

## File Structure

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

Example magic: MEMDBSEG

---

## Record Entry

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
- tenant_id, app_id, agent_id, user_id, session_id  
- external_object_id  
- modality  
- raw_text  
- blob_ref  
- metadata  
- provenance  
- created_at, updated_at  
- valid_from, valid_to  
- version_number  
- supersedes_content_id  
- importance fields  
- access fields  

---

## Embedding Payload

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

Vector Format:
dimension  
float[dimension]  

---

## Relationship Payload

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

---

## Manifest Format

Stores:

- format_version  
- segment lists  
- active segment ids  

Each segment entry:

- segment_id  
- file_name  
- sealed_flag  
- created_at  

---

## Write Path

Validate → Serialize → Append → Flush → Update index → Return  

---

## Read Path

Query → In-memory index → Resolve → Return  

Startup:
Read manifest → Open segments → Scan → Rebuild indexes  

---

## Startup Rebuild

Content:
- content_id map  
- latest external mapping  

Embedding:
- embedding_id map  
- content → embeddings  

Relationship:
- source map  
- target map  

---

## Durability

Minimum:
- append write  
- flush  

Optional:
- fsync  

---

## Segment Rollover

When full:
- seal segment  
- create new  
- update manifest  

---

## Corruption Handling

On corruption:
- stop reading  
- ignore trailing data  

---

## Versioning

Updates create new records.  
Old records remain until Phase 2 compaction.

---

## Compaction (Later)

Not in Phase 1.5.

Phase 2:
- segment merge  
- stale data removal  

---

## Hardware Awareness

Phase 1.5 is not optimized.

Later:
- cache layout  
- SIMD  
- NUMA  
- GPU  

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
- restart safety  
- index rebuild  

This transforms MemoriaDB from:

in-memory system → real database

while keeping architecture stable and ready for Phase 2 optimization.