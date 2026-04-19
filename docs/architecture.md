# MemoriaDB Architecture

## Overview

MemoriaDB is a hardware aware multimodal AI memory database designed for:

- Fast semantic retrieval
- Hybrid search queries
- Long term AI memory
- Multimodal storage
- Hardware aware execution
- Agent and model memory support

MemoriaDB is not a language model.  
MemoriaDB is a memory and retrieval engine designed for AI systems, agents, and models.

The initial version targets a single node high performance system written in C++ with extensibility for future hardware aware optimization.

MemoriaDB is designed to achieve a clean general purpose memory system in Phase 1, durable append-only persistence in Phase 1.5, portable performance optimization in Phase 2, and advanced machine aware acceleration by Phase 3.

---

## Core Design Principles

### Goals

- Multimodal memory storage
- Hybrid retrieval across vector, metadata, graph, and temporal dimensions
- Hardware aware execution
- High performance C++ core
- Modular architecture
- Scalable system design
- Append only storage
- Version aware memory model
- Multi tenant architecture
- Clean separation of logical and physical design
- Extensibility toward internal embedding generation by Phase 3

### Non Goals in Early Phases

- Distributed execution in Phase 1
- GPU only architecture
- NUMA specific implementation in Phase 1
- Internal embedding generation in Phase 1
- Production grade blob storage in Phase 1

### By Phase 3 We Intend To Achieve

- Full single node multimodal AI memory database
- Append only storage engine with compaction and lifecycle management
- Strong hybrid retrieval over vectors, metadata, time, and relationships
- SIMD optimized CPU execution
- NUMA aware execution paths
- GPU accelerated vector operations
- Optional integrated embedding generation pipeline
- Production ready hardware aware single node architecture

---

## High Level Architecture

### System Flow

User or AI Agent  
↓  
Write API or Query API  
↓  
Validation and Compatibility Checks  
↓  
Query Planner  
↓  
Execution Engine  
↓  
Indexes  
↓  
Storage  
↓  
Results

### Phase 1

- Core read and write APIs
- External embedding input
- Basic planner and executor path
- Exact retrieval over stored embeddings

### Phase 1.5

- Durable append only file storage
- Segment based persistence
- Startup rebuild of in-memory indexes
- Tenant-level physical storage partitioning

### Phase 2

- Better planning heuristics
- Faster filtering and ranking paths
- Batched execution
- Embedding adapter integration for external providers

### Phase 3

- NUMA aware execution routing
- GPU assisted vector computation
- Optional internal embedding pipeline
- Machine tuned execution parameters

---

## Core Memory Model

MemoriaDB separates logical content from embeddings.

This results in two core entities:

- ContentRecord
- EmbeddingRecord

This separation allows:

- Multiple embeddings per content
- Re embedding later without changing logical identity
- Versioning support
- Multimodal memory support
- Model compatibility enforcement
- Better storage layout design
- Cleaner retrieval result resolution

### Phase 1

- Define stable logical record model
- Store content and embeddings separately
- Link embeddings to content through content_id

### Phase 2

- Optimize physical layout while preserving logical model
- Support additional embedding views per content more efficiently

### Phase 3

- Mature logical model with efficient multi representation storage
- Internal embedding pipeline can write into the same stable model

---

## ContentRecord

ContentRecord represents the logical memory object.

Examples:

- Text memory
- Document chunk
- Image
- Audio
- Video
- Video segment
- Multimodal memory
- Agent memory
- Structured memory

### ContentRecord Structure

    ContentRecord
    {
        content_id

        tenant_id
        app_id
        agent_id
        user_id
        session_id

        external_object_id

        modality

        raw_text
        blob_ref

        metadata
        provenance

        created_at
        updated_at

        valid_from
        valid_to

        version_number
        supersedes_content_id

        importance_score
        importance_source
        pinned

        access_count
        last_accessed_at
    }

### Field Notes

- content_id is the internal identifier of the content object
- tenant_id, app_id, agent_id, user_id, and session_id define isolation boundaries
- external_object_id supports client side stable identity and upsert semantics
- modality identifies the type of logical content
- raw_text stores text or chunk content directly
- blob_ref stores references to large binary content such as image, audio, or video
- metadata stores filterable structured attributes
- provenance stores source and lineage information
- version_number and supersedes_content_id support append only versioning
- importance and access fields support salience and usage tracking

### Phase 1

- Basic ContentRecord structure
- Text and document chunk storage
- Blob references for large binary assets
- Metadata and provenance fields
- Version tracking fields
- Access tracking fields

### Phase 2

- Content compression
- Better memory layout
- Better content fetch path for top K result resolution

### Phase 3

- NUMA aware placement of hot and cold content structures
- Mature lifecycle management for versioned content
- High performance content resolution path at scale on a single node

---

## EmbeddingRecord

EmbeddingRecord stores vector embeddings associated with content.

A single content object may have:

- Text embedding
- Image embedding
- Multimodal embedding
- Multiple model embeddings
- Recomputed embeddings from newer models

### EmbeddingRecord Structure

    EmbeddingRecord
    {
        embedding_id

        content_id

        embedding_space_id
        embedding_model

        dimension
        distance_metric

        modality_projection
        source_field

        vector

        created_at
    }

### Field Notes

- embedding_id uniquely identifies the embedding entry
- content_id links the embedding to the logical content object
- embedding_space_id defines the compatibility domain
- embedding_model identifies the model or provider
- dimension defines vector size
- distance_metric defines the comparison metric
- modality_projection identifies the representation type such as text, image, transcript, or fused multimodal
- source_field identifies the source field used to generate the embedding
- vector stores the dense numerical embedding

### Phase 1

- Basic embedding storage
- Append only embedding records
- Exact flat vector scan
- Basic distance computation
- Compatibility validation

### Phase 2

- SIMD distance kernels
- Batched distance computation
- Cache aware vector layout
- Better grouping of compatible embedding spaces

### Phase 3

- GPU accelerated vector operations
- NUMA aware vector placement
- Machine specific vector execution tuning
- Internal embedding generation can write directly into EmbeddingRecord

---

## Why Separate Content and Embeddings

This separation is central to the architecture.

Benefits:

- Multiple embeddings can point to the same logical content
- Content identity remains stable when embeddings change
- Re embedding does not require changing the content model
- Retrieval can operate on vectors while returning actual content
- Different models and modalities can be stored cleanly
- Physical storage can evolve independently of logical structure

### Phase 1

- Establish this as the foundational contract

### Phase 2

- Exploit the separation for better layout and faster retrieval

### Phase 3

- Use the same stable contract for integrated embedding generation and advanced execution paths

---

## Versioning Model

MemoriaDB uses append only versioning.

Content updates create new versions.

Embeddings are recomputed for new versions when the semantic representation changes.

### Example

Version 1

    content_id = 100
    version = 1
    text = use flat scan

Version 2

    content_id = 101
    version = 2
    supersedes = 100
    text = use index

### Versioning Principles

- Versioning requires stable identity
- Identity comes from content_id, external_object_id, or explicit API semantics
- Versioning is not guessed from semantic similarity
- Embeddings belong to specific content versions
- Historical versions may be retained and compacted later

### Phase 1

- Append only version tracking
- Basic lineage fields
- New version on update semantics

### Phase 2

- Version pruning policies
- Compaction aware version retention
- Better version lookup structures

### Phase 3

- Full lifecycle management for current and historical versions
- Policy driven retention and version aging
- Scalable version management within the single node system

### Transaction Readiness

MemoriaDB uses append-only versioning as the foundation for future transactional behavior.

Phase 1 supports versioned updates through append-only records.

Future phases may introduce:

- Transaction timestamps
- Version visibility rules
- Snapshot isolation
- Concurrent update handling

This design ensures that MemoriaDB can evolve toward MVCC-style transactional systems without changing its core storage model.

---

## Embedding Space Model

Vectors are only comparable within compatible embedding spaces.

Compatibility requires:

- embedding_space_id
- dimension
- distance_metric
- embedding_model or explicit compatibility contract

Multimodal retrieval is valid only inside aligned embedding spaces.

### Principles

- Same user does not imply same embedding dimension
- Same modality does not imply compatibility
- Different models often produce incompatible spaces
- Different dimensions should not be compared directly
- Compatibility must be explicit, not assumed

### Phase 1

- Basic compatibility filtering
- Group embeddings by compatible search domain
- Prevent invalid comparisons

### Phase 2

- Better partitioning and grouping of embedding spaces
- Faster search over compatible groups
- Planner awareness of space level routing

### Phase 3

- Automatic routing across compatible search domains where explicitly allowed
- Mature multi space execution while preserving correctness guarantees

---

## Isolation Model

MemoriaDB supports multiple isolation levels.

Isolation levels:

- Tenant isolation
- Application isolation
- Agent isolation
- User isolation
- Session isolation
- Embedding space isolation

### Isolation Fields

    tenant_id
    app_id
    agent_id
    user_id
    session_id

### Isolation Principles

- Tenant isolation is the top level ownership boundary
- App isolation separates different applications within a tenant
- Agent isolation separates distinct agents or workflows
- User isolation prevents memory leakage between end users
- Session isolation limits task or conversation scope
- Embedding space isolation prevents invalid cross space search

### Phase 1

- Logical isolation fields
- Query filtering by isolation scope
- Clear ownership model in records

### Phase 1.5

- Tenant isolation becomes physical in storage layout
- app / agent / user / session remain logical inside tenant

### Phase 2

- Resource isolation and better execution fairness
- Better partitioning by isolation boundaries

### Phase 3

- Multi tenant scheduling
- Advanced isolation aware execution and lifecycle control
- Strong production style single node isolation behavior

---

## Relationship Model

MemoriaDB supports relationships between content.

Examples:

- Document to chunk
- Video to segment
- Summary to source
- Conversation chain
- Version lineage
- Derived from relationships
- Parent child content relationships

### Relationship Structure

    Relationship
    {
        source_content_id
        target_content_id
        relationship_type
        created_at
    }

### Relationship Principles

- Some relationships are provided by the client
- Some relationships are maintained by the system
- Structural relationships should be created automatically where possible
- Relationships are important for graph expansion and contextual retrieval

### Phase 1

- Basic relationship storage
- Structural relationships created by storage layout
- Simple relationship aware retrieval hooks

### Phase 2

- Relationship indexing
- Better graph expansion support
- Faster relationship constrained retrieval

### Phase 3

- Graph traversal optimization
- More advanced relationship aware planning and ranking
- Mature contextual expansion support

---

## Importance Model

MemoriaDB supports memory salience.

Fields:

    importance_score
    importance_source
    pinned
    access_count
    last_accessed_at

### Principles

- Phase 1 accepts client provided importance
- Phase 1 tracks access behavior
- Later phases may derive importance from usage and retrieval behavior
- Importance should influence ranking and retention in later phases

### Phase 1

- Client provided importance
- Access tracking
- Pinned memory support

### Phase 2

- Automatic importance scoring
- Better recency and access aware ranking
- Salience aware pruning hooks

### Phase 3

- Adaptive salience model
- Retention and ranking policies informed by usage and importance
- Mature memory prioritization behavior

---

## Provenance Model

MemoriaDB tracks memory origin.

Examples:

- User message
- Document upload
- Agent summary
- Tool output
- External API
- OCR text
- Transcript
- Derived memory artifact

### Phase 1

- Store provenance metadata
- Support source aware filtering

### Phase 2

- Better provenance indexing
- Provenance aware ranking and filtering

### Phase 3

- Strong lineage tracking across derived content and embeddings
- Mature audit and traceability support

---

## Supported Modalities

- Text
- Document
- Image
- Audio
- Video
- Video segment
- Multimodal
- Structured

### Modality Strategy

- Text and document chunks are stored directly in Phase 1
- Large binary assets are referenced through blob_ref in Phase 1
- Video should be handled through video objects, segment objects, transcripts, and derived embeddings rather than as one opaque item
- Multimodal memory becomes richer across later phases

### Phase 1

- Text
- Document chunks
- Image references
- Audio references
- Video references
- Video segment references where needed

### Phase 2

- Better multimodal embedding support
- Better transcript and derived artifact support
- Better modality aware retrieval behavior

### Phase 3

- Mature multimodal execution
- Strong cross modality retrieval in aligned spaces
- Production style multimodal memory support on a single node

---

## Embedding Generation

Embedding generation is external in Phase 1.

MemoriaDB will accept embeddings generated by:

- LLM providers
- External embedding services
- Agent frameworks
- Custom embedding pipelines

### Phase 1

- External embedding generation only
- Store and retrieve externally generated embeddings
- Keep the database boundary clean

### Phase 2

- Optional embedding provider integration
- Pluggable embedding adapters
- External embedding service integration through well defined interfaces

### Phase 3

- Optional internal embedding generation engine
- Hardware aware embedding computation paths
- GPU accelerated embedding generation where useful
- Custom embedding model support or tightly integrated provider support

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
Top K Results

### Phase 1

- Exact vector candidate generation
- Metadata filtering
- Temporal filtering
- Basic relationship expansion hooks
- Basic ranking

### Phase 2

- Better candidate pruning
- Batched execution
- Better ranking paths
- More efficient hybrid execution

### Phase 3

- Machine aware execution strategy
- NUMA aware scheduling
- GPU assisted candidate evaluation where useful
- Mature high throughput query execution

---

## Query Model

    QueryRequest
    {
        query_vector
        embedding_space_id
        dimension
        distance_metric
        modality_scope
        top_k
        filters
        time_range
        ranking_options
    }

### Query Principles

- Phase 1 query path accepts precomputed vectors
- Query compatibility is checked explicitly
- Filters may include metadata, time, and isolation dimensions
- Higher level raw query APIs may be added later without changing the core retrieval contract

### Phase 1

- Vector search
- Metadata filtering
- Temporal filtering
- Isolation aware query filtering

### Phase 2

- Hybrid ranking
- Optional higher level adapters for raw query to external embedding services

### Phase 3

- Adaptive planner
- Optional raw query to internal embedding path
- Mature query planning across hardware aware operators

---

## Query Result

    QueryResult
    {
        content_id
        score
        modality
        content_ref
        snippet
        metadata
        created_at
    }

### Result Principles

- Vectors are used for similarity comparison
- Results return actual content or content references
- Snippet provides useful preview for downstream systems
- Vectors may be returned optionally for debugging or advanced clients

### Phase 1

- Content backed results
- Snippet or reference based retrieval result format

### Phase 2

- Better result ranking and preview generation

### Phase 3

- Mature result packaging for high throughput AI retrieval systems

---

## Storage Architecture

### Storage Components

- Content Store
- Embedding Store
- Metadata Store
- Relationship Store

### Storage Principles

- Append only storage is the core physical write model
- Sequential writes are preferred
- Versioning and history naturally fit append only design
- Compaction and lifecycle management evolve in later phases
- Hot and cold data paths should be separable over time

### Phase 1

- Append only logical storage model
- In memory append only reference implementation
- No durable storage yet
- Baseline retrieval implementation

### Phase 1.5

- Durable append only file storage
- Segment based disk layout
- Startup reload path
- Content persistence
- Embedding persistence
- Relationship persistence
- Tenant-level physical partitioning
- Config-driven write buffering
- OS page-cache-based reads
- No compaction yet
- No custom buffer pool yet

### Phase 2

- Cache aware layout
- SIMD friendly vector layout
- Basic compaction and segment merge
- Old version retention and pruning policies
- Better hot and cold data separation

### Phase 3

- NUMA aware layout
- Machine tuned storage parameters
- Advanced compaction and lifecycle management
- Hardware aware storage scheduling

---

## Execution Engine

Execution Engine responsibilities:

- Query planning
- Operator execution
- Result merging
- Ranking

Execution operators:

- VectorSearch
- MetadataFilter
- TimeFilter
- GraphExpand
- Ranking
- MergeTopK

### Phase 1

- Baseline planner and execution pipeline
- Exact vector search operator
- Metadata and temporal filter operators
- Result merge and ranking hooks

### Phase 2

- Lower overhead operator execution
- Better batching
- Better planner heuristics
- More efficient hybrid operator composition

### Phase 3

- Hardware aware operator scheduling
- NUMA aware execution
- GPU assisted vector operator support
- Mature high performance execution engine

---

## Hardware Aware Design

### Phase 1

- Multithreading
- Cache friendly layout
- Append only write path
- Basic memory locality awareness

### Phase 2

- SIMD optimization
- Batch execution
- Better cache utilization
- Prefetch aware execution where useful
- Better CPU scheduling

### Phase 3

- GPU acceleration for vector and embedding operations where useful
- NUMA awareness
- Machine specific tuning
- Architecture specific execution paths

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

### Phase 1

- Stable top level module boundaries

### Phase 2

- Faster lower layer implementations

### Phase 3

- Hardware specialized lower layers with stable top level contracts

---

## Phase 1 Scope

- Single node architecture
- Append only storage engine
- ContentRecord and EmbeddingRecord
- External embeddings only
- Exact vector retrieval
- Metadata filtering
- Temporal filtering
- Isolation fields
- Basic relationship support
- Content backed results
- Multithreaded baseline execution

---

## Phase 1.5 Scope

- Durable append-only storage
- Segment files
- Tenant-partitioned storage layout
- Startup rebuild of indexes
- Config-driven buffering and durability
- Persistent single-node baseline

---

## Phase 2 Scope

- SIMD optimization
- Cache optimization
- Better scheduling
- Compaction and storage refinement
- Better hybrid retrieval execution
- Embedding provider integration
- Pluggable external embedding adapters

---

## Phase 3 Scope

- GPU acceleration
- NUMA aware execution
- Machine specific tuning
- Mature append only storage lifecycle
- Advanced hybrid retrieval performance
- Optional internal embedding engine
- Full achievement of the single node hardware aware MemoriaDB vision

---

## Summary

MemoriaDB is a:

- Hardware aware
- Multimodal
- High performance
- AI native memory database

MemoriaDB separates content and embeddings.

MemoriaDB uses append only storage.

MemoriaDB supports hybrid retrieval.

MemoriaDB is designed for AI agents and models.

MemoriaDB Phase 1 establishes the clean architecture and baseline engine.

MemoriaDB Phase 1.5 introduces durable tenant-isolated persistent storage.

MemoriaDB Phase 2 improves portable CPU performance and external embedding integration.

MemoriaDB Phase 3 achieves the advanced single node hardware aware system including optional internal embedding generation.