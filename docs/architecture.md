# MemoriaDB Architecture

## Overview

MemoriaDB is a **hardware-aware, multimodal AI memory database** designed for:

- Fast semantic retrieval  
- Hybrid search queries  
- Long-term AI memory  
- Multimodal storage  
- Hardware-aware execution  

The initial version targets a **single-node, high-performance system** written in C++, with extensibility for future hardware-aware optimization.

---

## Core Design Principles

### Goals

- Multimodal memory storage  
- Hybrid retrieval (vector + metadata + graph + temporal)  
- Hardware-aware execution  
- High-performance C++ core  
- Modular architecture  
- Scalable system design  

### Non-Goals (Early Phases)

- Distributed execution  
- GPU-only architecture  
- NUMA-specific implementation  
- Production persistence initially  

---

## High-Level Architecture

### System Flow

User / AI Agent  
↓  
Query Parser  
↓  
Query Planner  
↓  
Execution Engine  
↓  
Indexes  
↓  
Storage  

---

## Memory Model

MemoriaDB stores information as **Memory Records**.

### Memory Record Structure

Each memory record contains:

- Record ID  
- Modality  
- Content / Blob Reference  
- Embeddings  
- Metadata  
- Timestamp  
- Relationships  
- Provenance  

### Example Memory Record

MemoryRecord  
├── ID  
├── Modality  
├── Content  
├── Embeddings  
├── Metadata  
├── Timestamp  
├── Relationships  
└── Provenance  

---

## Query Execution Model

All queries follow a unified execution pipeline:

Query  
↓  
Candidate Generation  
↓  
Filtering  
↓  
Expansion  
↓  
Ranking  
↓  
Top-K Results  

---

## Query Types

### Semantic Query

Example:

Find notes about vector databases

Execution:

Query Text  
↓  
Embedding  
↓  
Vector Search  
↓  
Results  

---

### Metadata Query

Example:

Find notes from project MemoriaDB

Execution:

Metadata Filter  
↓  
Results  

---

### Temporal Query

Example:

Find notes from yesterday

Execution:

Time Filter  
↓  
Results  

---

### Graph Query

Example:

Find notes related to this document

Execution:

Seed Record  
↓  
Graph Expansion  
↓  
Results  

---

### Hybrid Query

Example:

Find recent notes about vector databases

Execution:

Vector Search  
↓  
Metadata Filter  
↓  
Time Filter  
↓  
Results  

---

### Multimodal Query

Example:

Find documents related to this image

Execution:

Image Embedding  
↓  
Vector Search  
↓  
Results  

---

## Storage Components

### Vector Storage

Stores:

- Embeddings  
- Vector index  
- Vector IDs  

Used for:

- Semantic search  
- Similarity search  

---

### Metadata Storage

Stores:

- Tags  
- Source  
- Type  
- Custom attributes  

Used for:

- Filtering  
- Lookup  

---

### Temporal Storage

Stores:

- Created time  
- Updated time  
- Observed time  

Used for:

- Time-based queries  
- Recency ranking  

---

### Graph Storage

Stores:

- Relationships  
- Links between records  

Used for:

- Context expansion  
- Relationship queries  

---

### Blob Storage

Stores:

- Documents  
- Images  
- Audio  
- Video  

Used for:

- Large data storage  

---

## Execution Engine

Execution Engine Responsibilities:

- Query planning  
- Operator execution  
- Result merging  
- Ranking  

### Execution Operators

- VectorSearch  
- MetadataFilter  
- TimeFilter  
- GraphExpand  
- Ranking  
- MergeTopK  

---

## Hardware-Aware Design

### Phase 1

- Multithreading  
- Cache-friendly layout  

---

### Phase 2

- SIMD optimization  
- Batch processing  
- Improved scheduling  

---

### Phase 3

- NUMA-aware execution  
- GPU acceleration  
- Machine-specific tuning  

---

## Architecture Layers

API Layer  
↓  
Query Layer  
↓  
Planner Layer  
↓  
Execution Engine  
↓  
Index Layer  
↓  
Storage Layer  
↓  
Hardware Layer  

---

## Phase 1 Scope

- Single-node architecture  
- Multithreaded execution  
- Modular design  
- Hybrid query support  

---

## Future Scope

- GPU acceleration  
- NUMA-aware execution  
- Distributed architecture  
- Adaptive query optimization  

---

## Summary

MemoriaDB is a:

- Hardware-aware  
- Multimodal  
- High-performance  
- AI-native memory database  

It combines multiple storage and indexing strategies under a unified query execution engine.