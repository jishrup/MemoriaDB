#pragma once

#include "api/id_generator.hpp"
#include "core/content_record.hpp"
#include "core/embedding_record.hpp"
#include "core/relationship.hpp"
#include "core/status.hpp"
#include "storage/common/content_store.hpp"
#include "storage/common/embedding_store.hpp"
#include "storage/common/relationship_store.hpp"

namespace memoriadb
{
namespace api
{

/**
 * @brief Public write API for MemoriaDB memory records.
 *
 * MemoryWriter owns no storage. It writes through storage interfaces supplied by
 * the system assembly layer.
 *
 * This keeps the write path backend-agnostic:
 * - in-memory stores for Phase 1
 * - file-backed stores for Phase 1.5
 *
 * MemoryWriter is the write-side counterpart to QueryEngine.
 */
class MemoryWriter
{
public:
    /**
     * @brief Constructs a MemoryWriter over externally owned storage interfaces.
     *
     * The writer does not own the stores or id generator. The caller must ensure
     * they outlive this MemoryWriter instance.
     *
     * @param content_store Content storage interface.
     * @param embedding_store Embedding storage interface.
     * @param relationship_store Relationship storage interface.
     * @param id_generator Identifier generator used when record ids are unset.
     */
    MemoryWriter(storage::ContentStore& content_store,
                 storage::EmbeddingStore& embedding_store,
                 storage::RelationshipStore& relationship_store,
                 AtomicIdGenerator& id_generator);

    /**
     * @brief Appends a content record.
     *
     * If content_id is zero, MemoryWriter assigns a new content id before writing.
     *
     * @param record Content record to append.
     * @return core::Status Write status.
     */
    core::Status AppendContentRecord(core::ContentRecord& record);

    /**
     * @brief Appends an embedding record.
     *
     * If embedding_id is zero, MemoryWriter assigns a new embedding id before writing.
     *
     * @param record Embedding record to append.
     * @return core::Status Write status.
     */
    core::Status AppendEmbeddingRecord(core::EmbeddingRecord& record);

    /**
     * @brief Appends a relationship record.
     *
     * Relationships are persisted through the relationship store. Query-time graph
     * expansion is not part of the current Phase 1.5 query path.
     *
     * @param relationship Relationship to append.
     * @return core::Status Write status.
     */
    core::Status AppendRelationship(const core::Relationship& relationship);

    /**
    * @brief Flushes all storage backends used by this writer.
    *
    * This is the public batch boundary for write-heavy workloads.
    * Callers can append many records and flush once.
    *
    * @return core::Status Flush status.
    */
    core::Status Flush();

private:
    storage::ContentStore& content_store_;             // Content storage dependency.
    storage::EmbeddingStore& embedding_store_;         // Embedding storage dependency.
    storage::RelationshipStore& relationship_store_;   // Relationship storage dependency.
    AtomicIdGenerator& id_generator_;                  // Identifier generator for missing ids.
};

}  // namespace api
}  // namespace memoriadb